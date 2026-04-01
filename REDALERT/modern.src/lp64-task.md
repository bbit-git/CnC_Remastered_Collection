# LP64 Task List

## Goal

Make the codebase LP64-safe without changing legacy save, replay, lobby, or multiplayer binary formats.

## Rules

- Use `int32_t` and `uint32_t` for on-disk and on-wire data.
- Use `intptr_t` and `uintptr_t` only for in-memory pointer round-trips.
- Do not serialize native object layouts with `sizeof(T)` when `T` contains pointers, bitfields, `long`, or compiler-dependent padding.
- Add `static_assert` checks anywhere a fixed binary layout is required.

## Priority 1

### 1. Fix event wire format

Files:
- `event.h`
- `event.cpp`
- `queue.cpp`
- `session.h`
- `globals.cpp`

Problems:
- `EventClass` still uses native-width `unsigned long` in `Data.FrameInfo.CRC` and `Data.Variable.Size`.
- Event sizes are derived from native layout.
- Uncompressed event transport still copies raw `sizeof(EventClass)` blobs.
- Packet sizing depends on `sizeof(EventClass)`.

Tasks:
- Replace external-facing `unsigned long` fields in `EventClass` with fixed-width 32-bit types.
- Split in-memory representation from serialized representation if needed.
- Remove raw `memcpy(..., sizeof(EventClass))` send/receive paths.
- Make `MAX_IPX_PACKET_SIZE` and related queue sizing depend on explicit wire sizes, not host object size.
- Verify replay and network event parsing still matches legacy format.

### 2. Fix lobby and control packet formats

Files:
- `connect.h`
- `session.h`
- `netdlg.cpp`
- `conquer.cpp`
- `sendfile.cpp`

Problems:
- `CommHeaderType`, `SerialPacketType`, and `GlobalPacketType` contain `unsigned long`.
- Those packets are sent and received with raw `sizeof(...)`.

Tasks:
- Change packet fields such as packet IDs, CRCs, versions, response times, and chat IDs to `uint32_t`.
- Audit every `Send_Global_Message(..., sizeof(GlobalPacketType), ...)` call site.
- Add size assertions for packet headers and packet payload structs.
- Confirm mixed-width hosts would exchange identical packet bytes.

### 3. Fix save-game and persistent object formats

Files:
- `saveload.cpp`
- `heap.cpp`
- `trigtype.h`
- `taction.h`
- `tevent.h`
- related classes saved through `TFixedIHeapClass<T>::Save/Load`

Problems:
- Save header version uses `unsigned long`.
- Heap save/load still writes raw `sizeof(T)` object images.
- `TriggerTypeClass` persistence includes `TEventClass` and `TActionClass`, both of which use `long`.

Tasks:
- Convert save header version fields to `uint32_t`.
- Identify every saved class whose binary image changes on LP64.
- Replace raw heap-object persistence with explicit serialization for affected classes, or freeze those layouts with fixed-width fields.
- Add compatibility tests for loading old saves.

## Priority 2

### 4. Normalize CRC logic to 32-bit behavior

Files:
- `queue.cpp`
- `netdlg.cpp`
- `inicode.cpp`
- `scenario.cpp`
- `session.cpp`

Problems:
- `Add_CRC` uses `unsigned long` but still applies a 32-bit high-bit mask.
- On LP64 this changes rollover behavior and CRC results.

Tasks:
- Change `Add_CRC` and all CRC state variables used for binary/network compatibility to `uint32_t`.
- Ensure the operation wraps at 32 bits exactly.
- Verify `GameCRC`, `ScenarioCRC`, `Compute_Name_CRC`, and any save/version CRCs remain stable.

### 5. Fix stats packet field serialization

Files:
- `field.h`
- `field.cpp`
- `packet.h`
- `packet.cpp`
- `stats.cpp`

Problems:
- `FieldClass` stores `long` and `unsigned long` field payloads at host width.
- `Host_To_Net` and `Net_To_Host` still call `htonl` and `ntohl` on host-sized `unsigned long`.
- `FIELD_HEADER_SIZE` depends on native pointer size.

Tasks:
- Make numeric field payloads explicitly 32-bit.
- Replace `long` and `unsigned long` packet APIs with fixed-width overloads.
- Stop deriving binary header size from a class that contains pointers.
- Verify stats packets still match the legacy server contract.

## Priority 3

### 6. Eliminate remaining pointer truncation sites

Files:
- `dllinterface.cpp`
- `conquer.cpp`
- `ipxconn.cpp`
- `ipxmgr.cpp`
- `vector.cpp`
- any other pointer-to-`int` or pointer-to-`long` cast sites

Known examples:
- `reinterpret_cast<unsigned int>(PlacementType[i])`
- `vqa->VQAio = (unsigned long)file`
- old IPX real-mode pointer packing and callback storage
- pointer arithmetic via `unsigned long`

Tasks:
- Replace in-memory pointer round-trips with `uintptr_t` or `intptr_t`.
- Where the value is actually a stable object ID, stop storing it as a pointer-shaped integer.
- Re-audit every cast from pointer to `int`, `unsigned int`, `long`, or `unsigned long`.

### 7. Recheck native-layout assumptions in file parsers

Files:
- `mixfile.h`
- `mixfile.cpp`
- any legacy binary readers still using host integer widths

Tasks:
- Keep file-format structs explicitly packed and fixed-width.
- Replace remaining format fields that are still modeled as `long` in memory.
- Add comments stating the required on-disk width for each parsed structure.

## Validation

- Build on an LP64 target with warnings for narrowing and pointer truncation enabled.
- Add `static_assert(sizeof(...))` checks for all wire and file structs.
- Run save/load compatibility tests against existing save files.
- Run multiplayer packet encode/decode tests and replay/event stream tests.
- Compare CRC outputs before and after refactor for legacy scenarios.
- Grep for remaining pointer casts:
  - `reinterpret_cast<unsigned int>`
  - casts from pointer to `int`
  - casts from pointer to `long`
  - raw serialization using `sizeof(T)` on persistent/networked classes

## First Recommended Cut

1. Freeze event, lobby, and save header widths to explicit 32-bit types.
2. Fix CRC state to `uint32_t`.
3. Remove raw `sizeof(EventClass)` transport.
4. Replace raw persistence for trigger-related classes.
5. Finish the pointer-truncation sweep.
