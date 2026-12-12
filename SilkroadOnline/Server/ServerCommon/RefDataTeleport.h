#pragma once

#include "ServerCommon/ReferenceData.h"

// Regions, teleports and the tables around them (ServerCommon\ReferenceData.cpp and
// RefInstanceGenerator.cpp of the original): the builders of slots 2 (_RefRegionBindAssocServer),
// 3 (_RefRegion), 0x12 (_RefTeleport), 0x13 (_RefTeleLink) and 0x5F (_RefAlchemyMerit), their
// row readers and the checks and indexes the builders run after their table.

// ---------------------------------------------------------------------------------------------
// Table builders (entries of the slot switch of CReferenceData::BuildFromTable)

// ---------------------------------------------------------------------------------------------
// Steps of the builders

// ---------------------------------------------------------------------------------------------
// Row readers

// _RefEventZone row (224 bytes, RefTeleportLinkedEvent::Read 0x4932e0; the loader is
// RefData_AddRowRefEventZone 0x4d2380).
struct RefTeleportLinkedEvent
{
    DWORD               ID;                      // +0
    std::string         CodeName128;             // +4   lower-cased
    std::string         str20;                   // +20  "TELEPORT": Param[0] names a teleport
    DWORD               adwParam[5];             // +3C  [4]: ID of that teleport
    std::string         astrParam[5];            // +50
    DWORD_PTR           dwDC;                    // +DC  0
};

C_ASSERT(FIELD_OFFSET(RefTeleportLinkedEvent, adwParam) == 0x3C);
C_ASSERT(FIELD_OFFSET(RefTeleportLinkedEvent, str20) == 0x20);
C_ASSERT(sizeof(RefTeleportLinkedEvent) == 0xE0);

