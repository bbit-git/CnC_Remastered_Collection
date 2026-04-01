# RA Save/Load LP64 Bug Report

## Summary

Save/load is broken on LP64 (64-bit Linux/Android). Loading a save made by the same build results in an unresponsive game (can't select units, can't issue commands, can't build). Attempting to place a building that was queued before save causes a SIGSEGV crash.

## Crash Details

```
Signal: SIGSEGV at 0x627819a93bca (SEGV_MAPERR)
HouseClass::Place_Object()     house.cpp:3175   — tech->Unlimbo(Cell_Coord(cell))
EventClass::Execute()          event.cpp:1004
Queue_AI_Normal()              queue.cpp:433
Main_Loop()                    conquer.cpp:2309
```

`tech` pointer is garbage — the factory's `Object` member was not properly restored.

## Root Cause: Raw Binary Struct Serialization

The save system dumps C++ objects as raw binary blobs:

- **MouseClass** (18048 bytes): `file.Put(this, sizeof(*this))` / `file.Get(this, sizeof(*this))`
  Written/read as a single blob containing the entire map class hierarchy (GScreenClass → MapClass → DisplayClass → RadarClass → PowerClass → SidebarClass → TabClass → HelpClass → ScrollClass → MouseClass). Contains pointer members, `long` members, vtable pointer.

- **Heap objects** (Buildings, Units, Houses, Factories, etc.): each object written/read as `sizeof(T)` blob via `HeapPersistenceTraits<T>::Save/Load`.

- **Pointer encoding**: Before save, `Code_All_Pointers()` converts pointer members to TARGET IDs (uint32_t). After load, `Decode_All_Pointers()` converts them back. Encoding stores a 32-bit ID in an 8-byte pointer field.

## LP64 Issues Identified

### 1. MouseClass Blob Contains LP64-Sensitive Members

The class hierarchy contains members whose sizes differ on LP64:
- `short const * CursorSize` — pointer, 8 bytes on LP64
- `ObjectClass * PendingObjectPtr` — pointer
- `ObjectTypeClass const * PendingObject` — pointer
- Many other pointer members throughout the hierarchy
- `long` members (8 bytes on LP64 vs 4 on ILP32)

If ANY struct in the hierarchy changes size between builds (even adding a single member), old saves become garbled. The `SAVEGAME_VERSION` was bumped to `0x0100616F` to reject old saves.

### 2. Pointer Encoding Assumes Little-Endian

In `FactoryClass::Decode_Pointers()`:
```cpp
unsigned int house_ptr_val = *((unsigned int*)&House);
```
Reads only the low 4 bytes of the 8-byte pointer. Works on x86 (little-endian) but is fragile.

### 3. HEAP_MEMBER_PERSISTENCE_TRAITS is Undefined

At `heap.cpp:105`:
```cpp
#undef HEAP_MEMBER_PERSISTENCE_TRAITS
```
This means ALL heap objects use the default raw-blob serialization. Classes that have custom `Save()/Load()` methods (like TriggerTypeClass, TriggerClass) use specialized templates defined before the undef. Other classes with complex pointer members rely entirely on Code_Pointers/Decode_Pointers for correctness.

### 4. Factory Object Pointer Not Restored

Save log shows `Factories a_count=0` even though a building was queued. Either:
- The factory wasn't saved (Code_Pointers corrupted it before the heap save iterated)
- The factory was saved but the count was wrong
- The factory's completion state was lost

### 5. Game Unresponsiveness After Load

After loading, even if the save file is byte-compatible, the game is unresponsive:
- Units can be selected but not commanded
- Buildings can't be placed
- UI appears non-functional

This suggests critical state in the MouseClass blob (input handling, gadget chain, sidebar state) is not properly restored. The `new(this) MouseClass(NoInitClass())` placement-new reinitializes the vtable but preserves all data members — any stale pointer or `long` value causes silent corruption.

## Observed Struct Sizes (Current Build)

```
sizeof(MouseClass)    = 18048
sizeof(CellClass)     = 176
sizeof(HouseClass)    = 11720
sizeof(UnitClass)     = 960
sizeof(BuildingClass) = 728
sizeof(InfantryClass) = 896
sizeof(AircraftClass) = 896
sizeof(TeamClass)     = 192
sizeof(FactoryClass)  = 120
```

## Recommended Fix Approaches

### Short-term: Add Size Validation

Store struct sizes in the save header. On load, compare with current sizes and reject mismatched saves:
```cpp
// In Save_Game, after version:
uint32_t mouse_size = sizeof(MouseClass);
uint32_t cell_size = sizeof(CellClass);
fpipe.Put(&mouse_size, sizeof(mouse_size));
fpipe.Put(&cell_size, sizeof(cell_size));
```

### Medium-term: Fix Post-Load Reinitialization

After loading the MouseClass blob, explicitly reinitialize members that can't survive serialization:
- Rebuild the gadget chain (input handling)
- Clear stale pointer members that aren't encoded by Code_Pointers
- Reinitialize sidebar state

### Long-term: Field-by-Field Serialization

Replace raw blob serialization with explicit field writes:
```cpp
bool MouseClass::Save(Pipe & file) const {
    file.Put(&TacPixelX, sizeof(TacPixelX));
    file.Put(&TacPixelY, sizeof(TacPixelY));
    // ... each field explicitly
}
```
This decouples save format from struct layout and eliminates LP64 sensitivity.

## Files Involved

- `saveload.cpp` — Save_Game, Load_Game, Code_All_Pointers, Decode_All_Pointers
- `iomap.cpp` — MouseClass::Save/Load (raw blob)
- `ioobj.cpp` — Code_Pointers/Decode_Pointers for all object classes
- `heap.cpp` — TFixedIHeapClass::Save/Load, HeapPersistenceTraits
