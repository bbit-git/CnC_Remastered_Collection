//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free 
// software: you can redistribute it and/or modify it under the terms of 
// the GNU General Public License as published by the Free Software Foundation, 
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed 
// in the hope that it will be useful, but with permitted additional restrictions 
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT 
// distributed with this program. You should have received a copy of the 
// GNU General Public License along with permitted additional restrictions 
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/* $Header: /CounterStrike/HEAP.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : HEAP.CPP                                                     *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : 02/18/95                                                     *
 *                                                                                             *
 *                  Last Update : May 6, 1996 [JLB]                                            *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   FixedHeapClass::Allocate -- Allocate a sub-block from the heap.                           *
 *   FixedHeapClass::Clear -- Clears (and frees) the heap manager memory.                      *
 *   FixedHeapClass::FixedHeapClass -- Normal constructor for heap management class.           *
 *   FixedHeapClass::Free -- Frees a sub-block in the heap.                                    *
 *   FixedHeapClass::Free_All -- Frees all objects in the fixed heap.                          *
 *   FixedHeapClass::ID -- Converts a pointer to a sub-block index number.                     *
 *   FixedHeapClass::Set_Heap -- Assigns a memory block for this heap manager.                 *
 *   FixedHeapClass::~FixedHeapClass -- Destructor for the heap manager class.                 *
 *   FixedIHeapClass::Allocate -- Allocate an object from the heap.                            *
 *   FixedIHeapClass::Clear -- Clears the fixed heap of all entries.                           *
 *   FixedIHeapClass::Free -- Frees an object in the heap.                                     *
 *   FixedIHeapClass::Free_All -- Frees all objects out of the indexed heap.                   *
 *   FixedIHeapClass::Logical_ID -- Fetches the logical ID number.                             *
 *   FixedIHeapClass::Set_Heap -- Set the heap to the buffer provided.                         *
 *   TFixedIHeapClass::Code_Pointers -- codes pointers for every object, to prepare for save   *
 *   TFixedIHeapClass::Decode_Pointers -- Decodes all object pointers, for after loading       *
 *   TFixedIHeapClass::Load -- Loads all active objects                                        *
 *   TFixedIHeapClass::Save -- Saves all active objects                                        *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */


#include "function.h"
#include "heap.h"
//#include	<mem.h>
#include	<stdio.h>
#include	<stdint.h>
#include	<stddef.h>
#include	<conio.h>
#include	<string.h>

namespace {

template<class T>
struct HeapPersistenceTraits
{
	static int Save(Pipe & file, T const * object)
	{
		/* LZO/Blowfish pipes return compressed/encrypted byte count,
		** not input byte count. Don't check against sizeof(T). */
		file.Put(object, sizeof(T));
		return(true);
	}

	static int Load(Straw & file, T * object)
	{
		int got = file.Get(object, sizeof(T));
		if (got != sizeof(T)) {
			DBG("HeapTraits::Load FAIL: got=%d expected=%zu", got, sizeof(T));
			return(false);
		}

		new(object) T(NoInitClass());
		return(true);
	}
};

#define HEAP_MEMBER_PERSISTENCE_TRAITS(_type) \
template<> \
struct HeapPersistenceTraits<_type> \
{ \
	static int Save(Pipe & file, _type const * object) \
	{ \
		return(object->Save(file)); \
	} \
 \
	static int Load(Straw & file, _type * object) \
	{ \
		new(object) _type(NoInitClass()); \
		return(object->Load(file)); \
	} \
}

#undef HEAP_MEMBER_PERSISTENCE_TRAITS

#pragma pack(push, 1)
struct LegacyTEventRecord {
	uint8_t Event;
	uint8_t Padding0[3];
	int32_t Team;
	int32_t Value;
};

struct LegacyTActionRecord {
	uint8_t Action;
	uint8_t Padding0[3];
	int32_t Team;
	int32_t Trigger;
	int32_t Value;
};

struct LegacyTriggerTypeRecord {
	uint32_t VTable;
	uint8_t RTTI;
	uint8_t Padding0[3];
	int32_t ID;
	char IniName[24];
	int32_t FullName;
	uint32_t IsActiveBits;
	uint8_t IsPersistant;
	uint8_t House;
	uint8_t Padding1[2];
	LegacyTEventRecord Event1;
	LegacyTEventRecord Event2;
	uint8_t EventControl;
	uint8_t Padding2[3];
	LegacyTActionRecord Action1;
	LegacyTActionRecord Action2;
	uint8_t ActionControl;
	uint8_t Padding3[3];
};

struct LegacyTriggerTimerRecord {
	uint32_t IsTrippedBits;
	uint8_t TimerPlaceholder;
	uint8_t Padding0[3];
	uint32_t Started;
	uint32_t DelayTime;
	uint8_t WasStarted;
	uint8_t Padding1[3];
};

struct LegacyTriggerRecord {
	uint8_t RTTI;
	uint8_t Padding0[3];
	int32_t ID;
	int32_t Class;
	LegacyTriggerTimerRecord Event1;
	LegacyTriggerTimerRecord Event2;
	uint32_t IsActiveBits;
	int32_t AttachCount;
	int16_t Cell;
	unsigned char SaveLoadPadding[32];
	uint8_t Padding1[2];
};
#pragma pack(pop)

static_assert(sizeof(LegacyTriggerTypeRecord) == 112, "TriggerTypeClass save image must stay 112 bytes.");
static_assert(sizeof(LegacyTriggerRecord) == 96, "TriggerClass save image must stay 96 bytes.");


static void Serialize_Legacy_Event_Record(LegacyTEventRecord * record, TEventClass const & event)
{
	memset(record, 0, sizeof(*record));
	record->Event = (uint8_t)event.Event;
	record->Team = event.Team.Raw();
	record->Value = event.Data.Value;
}


static void Deserialize_Legacy_Event_Record(TEventClass * event, LegacyTEventRecord const & record)
{
	event->Event = TEventType(record.Event);
	event->Team.Set_Raw(record.Team);
	event->Data.Value = record.Value;
}


static void Serialize_Legacy_Action_Record(LegacyTActionRecord * record, TActionClass const & action)
{
	memset(record, 0, sizeof(*record));
	record->Action = (uint8_t)action.Action;
	record->Team = action.Team.Raw();
	record->Trigger = action.Trigger.Raw();
	record->Value = action.Data.Value;
}


static void Deserialize_Legacy_Action_Record(TActionClass * action, LegacyTActionRecord const & record)
{
	action->Action = TActionType(record.Action);
	action->Team.Set_Raw(record.Team);
	action->Trigger.Set_Raw(record.Trigger);
	action->Data.Value = record.Value;
}


static void Serialize_Legacy_Trigger_Timer_Record(LegacyTriggerTimerRecord * record, TDEventClass const & td)
{
	memset(record, 0, sizeof(*record));
	record->IsTrippedBits = td.IsTripped ? 1U : 0U;
	record->Started = td.Timer.Is_Active() ? (uint32_t)Frame : 0xFFFFFFFFU;
	record->DelayTime = (uint32_t)td.Timer.Value();
	record->WasStarted = td.Timer.Was_Started() ? 1U : 0U;
}


template<>
struct HeapPersistenceTraits<TriggerTypeClass>
{
	static int Save(Pipe & file, TriggerTypeClass const * object)
	{
		LegacyTriggerTypeRecord record;

		memset(&record, 0, sizeof(record));
		record.RTTI = (uint8_t)object->RTTI;
		record.ID = object->ID;
		memcpy(record.IniName, object->IniName, sizeof(record.IniName));
		record.FullName = object->FullName;
		record.IsActiveBits = object->IsActive ? 1U : 0U;
		record.IsPersistant = (uint8_t)object->IsPersistant;
		record.House = (uint8_t)object->House;
		Serialize_Legacy_Event_Record(&record.Event1, object->Event1);
		Serialize_Legacy_Event_Record(&record.Event2, object->Event2);
		record.EventControl = (uint8_t)object->EventControl;
		Serialize_Legacy_Action_Record(&record.Action1, object->Action1);
		Serialize_Legacy_Action_Record(&record.Action2, object->Action2);
		record.ActionControl = (uint8_t)object->ActionControl;

		file.Put(&record, sizeof(record));
		return(true);
	}

	static int Load(Straw & file, TriggerTypeClass * object)
	{
		LegacyTriggerTypeRecord record;

		if (file.Get(&record, sizeof(record)) != sizeof(record)) {
			return(false);
		}

		new(object) TriggerTypeClass(NoInitClass());
		object->RTTI = RTTIType(record.RTTI);
		object->ID = record.ID;
		memcpy(object->IniName, record.IniName, sizeof(object->IniName));
		object->FullName = record.FullName;
		object->IsActive = (record.IsActiveBits & 1U) != 0;
		object->IsPersistant = TriggerTypeClass::PersistantType(record.IsPersistant);
		object->House = HousesType(record.House);
		Deserialize_Legacy_Event_Record(&object->Event1, record.Event1);
		Deserialize_Legacy_Event_Record(&object->Event2, record.Event2);
		object->EventControl = MultiStyleType(record.EventControl);
		Deserialize_Legacy_Action_Record(&object->Action1, record.Action1);
		Deserialize_Legacy_Action_Record(&object->Action2, record.Action2);
		object->ActionControl = MultiStyleType(record.ActionControl);

		return(true);
	}
};


template<>
struct HeapPersistenceTraits<TriggerClass>
{
	static int Save(Pipe & file, TriggerClass const * object)
	{
		LegacyTriggerRecord record;

		memset(&record, 0, sizeof(record));
		record.RTTI = (uint8_t)object->RTTI;
		record.ID = object->ID;
		record.Class = object->Class.Raw();
		Serialize_Legacy_Trigger_Timer_Record(&record.Event1, object->Event1);
		Serialize_Legacy_Trigger_Timer_Record(&record.Event2, object->Event2);
		record.IsActiveBits = object->IsActive ? 1U : 0U;
		record.AttachCount = object->AttachCount;
		record.Cell = object->Cell;
		memcpy(record.SaveLoadPadding, object->SaveLoadPadding, sizeof(record.SaveLoadPadding));

		file.Put(&record, sizeof(record));
		return(true);
	}

	static int Load(Straw & file, TriggerClass * object)
	{
		LegacyTriggerRecord record;

		if (file.Get(&record, sizeof(record)) != sizeof(record)) {
			return(false);
		}

		new(object) TriggerClass(NoInitClass());
		object->RTTI = RTTIType(record.RTTI);
		object->ID = record.ID;
		object->Class.Set_Raw(record.Class);
		object->Event1.IsTripped = (record.Event1.IsTrippedBits & 1U) != 0;
		object->Event2.IsTripped = (record.Event2.IsTrippedBits & 1U) != 0;
		Remember_Legacy_Trigger_Timer_State(object, 0, record.Event1.Started, record.Event1.DelayTime, record.Event1.WasStarted != 0);
		Remember_Legacy_Trigger_Timer_State(object, 1, record.Event2.Started, record.Event2.DelayTime, record.Event2.WasStarted != 0);
		object->IsActive = (record.IsActiveBits & 1U) != 0;
		object->AttachCount = record.AttachCount;
		object->Cell = record.Cell;
		memcpy(object->SaveLoadPadding, record.SaveLoadPadding, sizeof(object->SaveLoadPadding));

		return(true);
	}
};

}


template class TFixedIHeapClass<AircraftClass>;
template class TFixedIHeapClass<AircraftTypeClass>;
template class TFixedIHeapClass<AnimClass>;
template class TFixedIHeapClass<AnimTypeClass>;
template class TFixedIHeapClass<BuildingClass>;
template class TFixedIHeapClass<BuildingTypeClass>;
template class TFixedIHeapClass<BulletClass>;
template class TFixedIHeapClass<BulletTypeClass>;
template class TFixedIHeapClass<FactoryClass>;
template class TFixedIHeapClass<HouseClass>;
template class TFixedIHeapClass<HouseTypeClass>;
template class TFixedIHeapClass<InfantryClass>;
template class TFixedIHeapClass<InfantryTypeClass>;
template class TFixedIHeapClass<OverlayClass>;
template class TFixedIHeapClass<OverlayTypeClass>;
template class TFixedIHeapClass<SmudgeClass>;
template class TFixedIHeapClass<SmudgeTypeClass>;
template class TFixedIHeapClass<TeamClass>;
template class TFixedIHeapClass<TeamTypeClass>;
template class TFixedIHeapClass<TemplateClass>;
template class TFixedIHeapClass<TemplateTypeClass>;
template class TFixedIHeapClass<TerrainClass>;
template class TFixedIHeapClass<TerrainTypeClass>;
template class TFixedIHeapClass<TriggerClass>;
template class TFixedIHeapClass<TriggerTypeClass>;
template class TFixedIHeapClass<UnitClass>;
template class TFixedIHeapClass<UnitTypeClass>;
template class TFixedIHeapClass<VesselClass>;
template class TFixedIHeapClass<VesselTypeClass>;
template class TFixedIHeapClass<WarheadTypeClass>;
template class TFixedIHeapClass<WeaponTypeClass>;


/***********************************************************************************************
 * FixedHeapClass::FixedHeapClass -- Normal constructor for heap management class.             *
 *                                                                                             *
 *    This is the normal constructor used for the heap manager class. This initializes         *
 *    the class but doesn't yet assign actual heap memory to this manager. That is handled     *
 *    by the Set_Heap() function.                                                              *
 *                                                                                             *
 * INPUT:   size  -- The size of the individual sub-blocks in this heap. This value is         *
 *                   typically the size of some class or structure.                            *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   The heap must first be assigned a block of memory to manage before it can       *
 *             be used.                                                                        *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
FixedHeapClass::FixedHeapClass(int size) :
	IsAllocated(false),
	Size(size),
	TotalCount(0),
	ActiveCount(0),
	Buffer(0)
{
}


/***********************************************************************************************
 * FixedHeapClass::~FixedHeapClass -- Destructor for the heap manager class.                   *
 *                                                                                             *
 *    This is the default constructor for the heap manager class. It handles freeing the       *
 *    memory assigned to this heap.                                                            *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
FixedHeapClass::~FixedHeapClass(void)
{
	FixedHeapClass::Clear();
}


/***********************************************************************************************
 * FixedHeapClass::Set_Heap -- Assigns a memory block for this heap manager.                   *
 *                                                                                             *
 *    This routine is used to assign a memory heap to this object. A memory heap so assigned   *
 *    will start with all sub-blocks unallocated. After this routine is called, normal         *
 *    allocation and freeing may occur. This routine will allocate necessary memory if the     *
 *    buffer parameter is NULL.                                                                *
 *                                                                                             *
 * INPUT:   count    -- The number of objects that this heap should manage.                    *
 *                                                                                             *
 *          buffer   -- Pointer to pre-allocated buffer that this manager will use. If this    *
 *                      parameter is NULL, then memory will be automatically allocated.        *
 *                                                                                             *
 * OUTPUT:  bool; Was the heap successfully initialized?                                       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedHeapClass::Set_Heap(int count, void * buffer)
{
	/*
	**	Clear out the old heap data.
	*/
	Clear();

	/*
	**	If there is no size to the objects in the heap, then this block memory
	**	handler can NEVER function. Return with a failure condition.
	*/
	if (!Size) return(false);

	/*
	**	If there is no count specified, then this indicates that the heap should
	**	be disabled.
	*/
	if (!count) return(true);

	/*
	**	Initialize the free boolean vector and the buffer for the actual
	**	allocation objects.
	*/
	if (FreeFlag.Resize(count)) {
		if (!buffer) {
			buffer = new char[count * Size];
			if (!buffer) {
				FreeFlag.Clear();
				return(false);
			}
			IsAllocated = true;
		}
		Buffer = buffer;
		TotalCount = count;
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * FixedHeapClass::Allocate -- Allocate a sub-block from the heap.                             *
 *                                                                                             *
 *    Finds the first available sub-block in the heap and returns a pointer to it. The sub-    *
 *    block is marked as allocated by this routine. If there are no more sub-blocks            *
 *    available, then this routine will return NULL.                                           *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the newly allocated sub-block.                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void * FixedHeapClass::Allocate(void)
{
	if (ActiveCount < TotalCount) {
		int index = FreeFlag.First_False();

		if (index != -1) {
			ActiveCount++;
			FreeFlag[index] = true;
			return((*this)[index]);
		}
	}
	return(0);
}


/***********************************************************************************************
 * FixedHeapClass::Free -- Frees a sub-block in the heap.                                      *
 *                                                                                             *
 *    Use this routine to free a previously allocated sub-block in the heap.                   *
 *                                                                                             *
 * INPUT:   pointer  -- A pointer to the sub-block to free. This is the same pointer that      *
 *                      was returned from the Allocate() function.                             *
 *                                                                                             *
 * OUTPUT:  bool; Was the deallocation successful? Failure could indicate a pointer that       *
 *                doesn't refer to this heap or a null pointer.                                *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedHeapClass::Free(void * pointer)
{
	if (pointer && ActiveCount) {
		int index = ID(pointer);

		if (index < TotalCount) {
			if (FreeFlag[index]) {
				ActiveCount--;
				FreeFlag[index] = false;
				return(true);
			}
		}
	}
	return(false);
}


/***********************************************************************************************
 * FixedHeapClass::ID -- Converts a pointer to a sub-block index number.                       *
 *                                                                                             *
 *    Use this routine to convert a pointer (returned by Allocate) into the sub-block          *
 *    index number. This index number can be used as a form of identifier for the block.       *
 *                                                                                             *
 * INPUT:   pointer  -- A pointer to the sub-block to convert into an ID number.               *
 *                                                                                             *
 * OUTPUT:  Returns with the index (ID) number for the sub-block specified. This number will   *
 *          range between 0 and the sub-block max -1. If -1 is returned, then the pointer      *
 *          was invalid.                                                                       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedHeapClass::ID(void const * pointer) const
{
	if (pointer && Size) {
		return((int)(((char *)pointer - (char *)Buffer) / Size));
	}
	return(-1);
}


/***********************************************************************************************
 * FixedHeapClass::Clear -- Clears (and frees) the heap manager memory.                        *
 *                                                                                             *
 *    This routine is used to bring the heap manager back into a non-functioning state. All    *
 *    memory allocated by this manager is freed. Any previous pointers to allocated blocks     *
 *    from this heap are now invalid.                                                          *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void FixedHeapClass::Clear(void)
{
	/*
	**	Free the old buffer (if present).
	*/
	if (Buffer && IsAllocated) {
		delete[] (char*)Buffer;
	}
	Buffer = 0;
	IsAllocated = false;
	ActiveCount = 0;
	TotalCount = 0;
	FreeFlag.Clear();
}


/***********************************************************************************************
 * FixedHeapClass::Free_All -- Frees all objects in the fixed heap.                            *
 *                                                                                             *
 *    This routine will free all previously allocated objects out of the heap. Use this        *
 *    routine to ensure that the heap is empty.                                                *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Was the heap successfully cleared of all objects?                                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/22/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedHeapClass::Free_All(void)
{
	ActiveCount = 0;
	FreeFlag.Reset();
	return(true);
}


/////////////////////////////////////////////////////////////////////


/***********************************************************************************************
 * FixedIHeapClass::Free_All -- Frees all objects out of the indexed heap.                     *
 *                                                                                             *
 *    Use this routine to free all previously allocated objects in the heap. This routine will *
 *    also clear out the allocated object vector as well.                                      *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Was the heap successfully cleared of objects?                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/22/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedIHeapClass::Free_All(void)
{
	ActivePointers.Delete_All();
	return(FixedHeapClass::Free_All());
}


/***********************************************************************************************
 * FixedIHeapClass::Clear -- Clears the fixed heap of all entries.                             *
 *                                                                                             *
 *    This routine will clear the entire heap. All memory that was allocation, will be freed   *
 *    by this routine. After calling this routine, the heap must either be resized or          *
 *    a new heap memory block specifically attached, before it can be used again.              *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void FixedIHeapClass::Clear(void)
{
	FixedHeapClass::Clear();
	ActivePointers.Clear();
}


/***********************************************************************************************
 * FixedIHeapClass::Set_Heap -- Set the heap to the buffer provided.                           *
 *                                                                                             *
 *    This routine will set the heap to use the buffer specified. Use this routine when a      *
 *    pre-allocated buffer is to be used for the heap. A heap that is assigned in this         *
 *    manner cannot be resized.                                                                *
 *                                                                                             *
 * INPUT:   count -- The number of objects that the buffer pointer can be used to track.       *
 *                                                                                             *
 *          buffer   -- Pointer to the buffer to use when keeping track of the objects.        *
 *                                                                                             *
 * OUTPUT:  Was the heap assigned successfully?                                                *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedIHeapClass::Set_Heap(int count, void * buffer)
{
	Clear();
	if (FixedHeapClass::Set_Heap(count, buffer)) {
		ActivePointers.Resize(count);
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * FixedIHeapClass::Allocate -- Allocate an object from the heap.                              *
 *                                                                                             *
 *    This routine will allocate an object located in the heap. If no free object space        *
 *    could be found, then NULL is returned.                                                   *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the allocated object memory block.                       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void * FixedIHeapClass::Allocate(void)
{
	void * ptr = FixedHeapClass::Allocate();
	if (ptr)	{
		ActivePointers.Add(ptr);
		memset (ptr, 0, Size);
	}
	return(ptr);
}


/***********************************************************************************************
 * FixedIHeapClass::Free -- Frees an object in the heap.                                       *
 *                                                                                             *
 *    This routine is used to free an object in the heap. Freeing is accomplished by marking   *
 *    the object's memory as free to be reallocated. The object is also removed from the       *
 *    allocated object pointer vector.                                                         *
 *                                                                                             *
 * INPUT:   pointer  -- Pointer to the object that is to be removed from the heap.             *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/21/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedIHeapClass::Free(void * pointer)
{
	if (FixedHeapClass::Free(pointer)) {
		ActivePointers.Delete(pointer);
	}
	return(false);
}


/***********************************************************************************************
 * FixedIHeapClass::Logical_ID -- Fetches the logical ID number.                               *
 *                                                                                             *
 *    Ths logical ID number of a memory block is the index number of the block as if the       *
 *    heap consisted only of valid allocated blocks. This knowledge comes in handy when        *
 *    the real index number must be anticipated before a memory block packing process.         *
 *                                                                                             *
 * INPUT:   pointer  -- Pointer to an allocated block in the heap.                             *
 *                                                                                             *
 * OUTPUT:  Returns with the logical index number of this block. The number returned must not  *
 *          be used as a regular index into the heap until such time as the heap has been      *
 *          compacted (by some means or another) without modifying the block order.            *
 *                                                                                             *
 * WARNINGS:   Runs in linear time.                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/06/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
int FixedIHeapClass::Logical_ID(void const * pointer) const
{
	if (pointer != NULL) {
		for (int index = 0; index < Count(); index++) {
			if (Active_Ptr(index) == pointer) {
				return(index);
			}
		}
	}
	return(-1);
}


/***********************************************************************************************
 * TFixedIHeapClass::Save -- Saves all active objects                                          *
 *                                                                                             *
 * INPUT:   file      file to write to                                                         *
 *                                                                                             *
 * OUTPUT:  true = OK, false = error                                                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   03/15/1995 BRR : Created.                                                                 *
 *   03/12/1996 JLB : Uses in-place new operator for virtual table control.                    *
 *=============================================================================================*/
template<class T>
int TFixedIHeapClass<T>::Save(Pipe & file) const
{
	/*
	** Save the number of instances of this class
	*/
	file.Put(&ActiveCount, sizeof(ActiveCount));

	/*
	** Save each instance of this class
	*/
	for (int i = 0; i < ActiveCount; i++) {

		/*
		** Save the array index of the object, so it can be loaded back into the
		** same array location (so TARGET translations will work)
		*/
		int idx = ID(Ptr(i));
		file.Put(&idx, sizeof(idx));

		/*
		** Save the object itself
		*/
		if (!HeapPersistenceTraits<T>::Save(file, Ptr(i))) {
			return(false);
		}
	}

	return(true);
}


/***********************************************************************************************
 * TFixedIHeapClass::Load -- Loads all active objects                                          *
 *                                                                                             *
 * INPUT:   file      file to read from                                                        *
 *                                                                                             *
 * OUTPUT:  true = OK, false = error                                                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   03/15/1995 BRR : Created.                                                                 *
 *=============================================================================================*/
template<class T>
int TFixedIHeapClass<T>::Load(Straw & file)
{
	int i;			// loop counter
	int idx;			// object index
	T * ptr;			// object pointer
	int a_count;

	/*
	** Read the number of instances of this class
	*/
	if (file.Get(&a_count, sizeof(a_count)) != sizeof(a_count)) {
		DBG("Heap::Load FAIL: couldn't read count (sizeof_T=%zu)", sizeof(T));
		return(false);
	}

	/*
	** Error if more objects than we can hold
	*/
	if (a_count > TotalCount) {
		DBG("Heap::Load FAIL: a_count=%d > TotalCount=%d (sizeof_T=%zu)", a_count, TotalCount, sizeof(T));
		return(false);
	}
	DBG("Heap::Load: a_count=%d TotalCount=%d sizeof_T=%zu", a_count, TotalCount, sizeof(T));

	/*
	** Read each class instance
	*/
	for (i = 0; i < a_count; i++) {
		/*
		** Read the object's array index
		*/
		if (file.Get(&idx, sizeof(idx)) != sizeof(idx)) {
			DBG("Heap::Load FAIL: couldn't read idx at i=%d/%d (sizeof_T=%zu)", i, a_count, sizeof(T));
			return(false);
		}

		/*
		** Get a pointer to the object, activate that object
		*/
		ptr = (T *)(*this)[idx];
		FreeFlag[idx] = true;
		ActiveCount++;
		ActivePointers.Add(ptr);

		/*
		** Load the object
		*/
		if (!HeapPersistenceTraits<T>::Load(file, ptr)) {
			DBG("Heap::Load FAIL: object load failed at i=%d/%d idx=%d (sizeof_T=%zu)", i, a_count, idx, sizeof(T));
			return(false);
		}
//		if (!ptr->Load(file)) {
//			return(false);
//		}
	}

	return(true);
}


/***********************************************************************************************
 * TFixedIHeapClass::Code_Pointers -- codes pointers for every object, to prepare for save     *
 *                                                                                             *
 * INPUT:   file      file to read from                                                        *
 *                                                                                             *
 * OUTPUT:  true = OK, false = error                                                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   03/15/1995 BRR : Created.                                                                 *
 *=============================================================================================*/
template<class T>
void TFixedIHeapClass<T>::Code_Pointers(void)
{
	int i;

	for (i = 0; i < ActiveCount; i++) {
		Ptr(i)->Code_Pointers();
	}
}


/***********************************************************************************************
 * TFixedIHeapClass::Decode_Pointers -- Decodes all object pointers, for after loading         *
 *                                                                                             *
 * INPUT:   file      file to read from                                                        *
 *                                                                                             *
 * OUTPUT:  true = OK, false = error                                                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   03/15/1995 BRR : Created.                                                                 *
 *=============================================================================================*/
template<class T>
void TFixedIHeapClass<T>::Decode_Pointers(void)
{
	int i;

	for (i = 0; i < ActiveCount; i++) {
		Ptr(i)->Decode_Pointers();
	}
}
