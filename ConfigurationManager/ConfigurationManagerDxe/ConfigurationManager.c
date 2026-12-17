/** @file
  Configuration Manager Dxe

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <IndustryStandard/MemoryMappedConfigurationSpaceAccessTable.h>
#include <IndustryStandard/SerialPortConsoleRedirectionTable.h>
#include <Library/ArmLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AcpiTable.h>
#include <Protocol/ConfigurationManagerProtocol.h>

#include "ConfigurationManager.h"

// DSDT table data generated from the aml file
extern CHAR8  dsdt_aml_code[];

#define REFERENCE_TOKEN(Field)                         \
  (CM_OBJECT_TOKEN)((UINT8*)&TestCmRepositoryInfo +  \
    OFFSET_OF (EDKII_PLATFORM_REPOSITORY_INFO, Field))

#define PROXIMITY_DOMAIN_REFERENCE_TOKEN(Index) \
    REFERENCE_TOKEN(ProximityDomainInfos[Index])

#define CXL_HOST_BRIDGE_REFERENCE_TOKEN(Index) \
    REFERENCE_TOKEN(CxlHostBridgeInfo[Index])

/** The platform configuration repository information.
*/
STATIC
TEST_CM_PLATFORM_REPOSITORY_INFO  TestCmRepositoryInfo = {
  /// Configuration Manager information
  .CmInfo          = { CONFIGURATION_MANAGER_REVISION, CFG_MGR_OEM_ID },

  // ACPI Table List
  .CmAcpiTableList = {
    // FADT Table
    {
      EFI_ACPI_6_2_FIXED_ACPI_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_6_2_FIXED_ACPI_DESCRIPTION_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdFadt),
      NULL,
      CFG_MGR_TABLE_ID
    },

    // GTDT Table
    {
      EFI_ACPI_6_2_GENERIC_TIMER_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_6_2_GENERIC_TIMER_DESCRIPTION_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdGtdt),
      NULL,
      CFG_MGR_TABLE_ID
    },

    // MADT Table
    {
      EFI_ACPI_6_2_MULTIPLE_APIC_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_6_2_MULTIPLE_APIC_DESCRIPTION_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdMadt),
      NULL,
      CFG_MGR_TABLE_ID
    },
    // HMAT Table
    {
      EFI_ACPI_6_4_HETEROGENEOUS_MEMORY_ATTRIBUTE_TABLE_SIGNATURE,
      EFI_ACPI_6_4_HETEROGENEOUS_MEMORY_ATTRIBUTE_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdHmat),
      NULL,
    },
    // CEDT Table
    {
      EFI_ACPI_6_4_CXL_EARLY_DISCOVERY_TABLE_SIGNATURE,
      EFI_ACPI_6_4_CEDT_CXL_EARLY_DISCOVERY_TABLE_REVISION_01,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdCedt),
      NULL,
      CFG_MGR_TABLE_ID
    },
    // SSDT PCIe Table
    {
      EFI_ACPI_6_3_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_6_3_SECONDARY_SYSTEM_DESCRIPTION_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtPciExpress),
      NULL,
      CFG_MGR_TABLE_ID
    },
    // DSDT (OEM) Table
    {
      EFI_ACPI_6_2_DIFFERENTIATED_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      0,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdDsdt),
      (EFI_ACPI_DESCRIPTION_HEADER *)dsdt_aml_code
    }
  },

  // Boot architecture information
  .BootArchInfo    = { EFI_ACPI_6_2_ARM_PSCI_COMPLIANT },// BootArchFlags

  // Power management profile information
  .PmProfileInfo   = { EFI_ACPI_6_2_PM_PROFILE_ENTERPRISE_SERVER },// PowerManagement Profile
};

STATIC
EFI_STATUS
AddLatencyInfoEntry (
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo,
  UINTN                             InitiatorDomain,
  UINTN                             TargetDomain,
  UINT64                            Value
  )
{
  UINTN  Count;

  Count = PlatformRepo->MemoryLatenciesCount;
  ASSERT (Count < ARRAY_SIZE (PlatformRepo->MemoryLatencies));
  if (Count >= ARRAY_SIZE (PlatformRepo->MemoryLatencies)) {
    return EFI_OUT_OF_RESOURCES;
  }

  PlatformRepo->MemoryLatencies[Count].FirstDomainToken  = PROXIMITY_DOMAIN_REFERENCE_TOKEN (InitiatorDomain);
  PlatformRepo->MemoryLatencies[Count].SecondDomainToken = PROXIMITY_DOMAIN_REFERENCE_TOKEN (TargetDomain);
  PlatformRepo->MemoryLatencies[Count].Relation          = Value;

  PlatformRepo->MemoryLatenciesCount++;

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
AddBandwidthInfoEntry (
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo,
  UINTN                             InitiatorDomain,
  UINTN                             TargetDomain,
  UINT64                            Value
  )
{
  UINTN  Count;

  Count = PlatformRepo->MemoryBwsCount;
  ASSERT (Count < ARRAY_SIZE (PlatformRepo->MemoryBws));
  if (Count >= ARRAY_SIZE (PlatformRepo->MemoryBws)) {
    return EFI_OUT_OF_RESOURCES;
  }

  PlatformRepo->MemoryBws[Count].FirstDomainToken  = PROXIMITY_DOMAIN_REFERENCE_TOKEN (InitiatorDomain);
  PlatformRepo->MemoryBws[Count].SecondDomainToken = PROXIMITY_DOMAIN_REFERENCE_TOKEN (TargetDomain);
  PlatformRepo->MemoryBws[Count].Relation          = Value;

  PlatformRepo->MemoryBwsCount++;

  return EFI_SUCCESS;
}

STATIC
VOID
PopulateRepository (
  )
{
  UINTN                              Index;
  TEST_CM_PLATFORM_REPOSITORY_INFO   *PlatformRepo;
  CM_ARCH_COMMON_MEMORY_LAT_BW_INFO  *LatInfo;
  CM_ARCH_COMMON_MEMORY_LAT_BW_INFO  *BwInfo;

  PlatformRepo = &TestCmRepositoryInfo;

  for (Index = 0; Index < PLAT_PROXIMITY_DOMAINS; Index++) {
    PlatformRepo->ProximityDomainAttrs[Index].Flags                 = 0;
    PlatformRepo->ProximityDomainAttrs[Index].MemoryProximityDomain =
      REFERENCE_TOKEN (ProximityDomainInfos[Index]);
    PlatformRepo->ProximityDomainAttrs[Index].InitiatorProximityDomain = CM_NULL_TOKEN;
    // Use offset to identify cases where index erroneously used as an DomainId
    PlatformRepo->ProximityDomainInfos[Index].DomainId                 = 10 + Index;
  }

  // Setup main memory access latency info
  LatInfo                        = &PlatformRepo->MemoryLatBwInfos[MemoryLatBwAccessLatency];
  LatInfo->Flags                 = EFI_ACPI_6_4_HMAT_MEMORY_HIERARCHY_MEMORY;
  LatInfo->DataType              = EFI_ACPI_6_4_HMAT_SSLBI_DATA_TYPE_ACCESS_LATENCY;
  LatInfo->EntryBaseUnit         = 1000;
  LatInfo->RelativeDistanceArray = REFERENCE_TOKEN (MemoryLatencies);

  // Setup latencies data, just some bogus numbers
  AddLatencyInfoEntry (PlatformRepo, ProximityDomainNuma0, ProximityDomainNuma0, 10);
  AddLatencyInfoEntry (PlatformRepo, ProximityDomainNuma1, ProximityDomainNuma1, 10);
  AddLatencyInfoEntry (PlatformRepo, ProximityDomainNuma0, ProximityDomainNuma1, 100);
  AddLatencyInfoEntry (PlatformRepo, ProximityDomainNuma1, ProximityDomainNuma0, 100);
  AddLatencyInfoEntry (PlatformRepo, ProximityDomainNuma0, ProximityDomainCxl, 10000);
  AddLatencyInfoEntry (PlatformRepo, ProximityDomainNuma1, ProximityDomainCxl, 10000);

  // Setup main memory access bandwidth info
  BwInfo                        = &PlatformRepo->MemoryLatBwInfos[MemoryLatBwAccessBandwidth];
  BwInfo->Flags                 = EFI_ACPI_6_4_HMAT_MEMORY_HIERARCHY_MEMORY;
  BwInfo->DataType              = EFI_ACPI_6_4_HMAT_SSLBI_DATA_TYPE_ACCESS_BANDWIDTH;
  BwInfo->EntryBaseUnit         = 1000;
  BwInfo->RelativeDistanceArray = REFERENCE_TOKEN (MemoryBws);

  AddBandwidthInfoEntry (PlatformRepo, ProximityDomainNuma0, ProximityDomainNuma0, 60000);
  AddBandwidthInfoEntry (PlatformRepo, ProximityDomainNuma1, ProximityDomainNuma1, 60000);
  AddBandwidthInfoEntry (PlatformRepo, ProximityDomainNuma0, ProximityDomainNuma1, 500);
  AddBandwidthInfoEntry (PlatformRepo, ProximityDomainNuma1, ProximityDomainNuma0, 500);
  AddBandwidthInfoEntry (PlatformRepo, ProximityDomainNuma0, ProximityDomainCxl, 10);
  AddBandwidthInfoEntry (PlatformRepo, ProximityDomainNuma1, ProximityDomainCxl, 10);

  // Setup CXL host bridges (CEDT CHBS) and fixed memory window (CEDT CFMWS):
  //   CxlHostBridgeInfo[0] -> UID 0x10 (associated with PCI1)
  //   CxlHostBridgeInfo[1] -> UID 0x20 (associated with PCI3)
  PlatformRepo->CxlHostBridgeInfo[0].Token                 = CXL_HOST_BRIDGE_REFERENCE_TOKEN (0);
  PlatformRepo->CxlHostBridgeInfo[0].Uid                   = 0x10;
  PlatformRepo->CxlHostBridgeInfo[0].Version               = EFI_ACPI_6_4_CEDT_CXL_HOST_BRIDGE_STRUCTURE_CXL_VERSION_HB;
  PlatformRepo->CxlHostBridgeInfo[0].ComponentRegisterBase = 0x5000000000ULL;

  PlatformRepo->CxlHostBridgeInfo[1].Token                 = CXL_HOST_BRIDGE_REFERENCE_TOKEN (1);
  PlatformRepo->CxlHostBridgeInfo[1].Uid                   = 0x20;
  PlatformRepo->CxlHostBridgeInfo[1].Version               = EFI_ACPI_6_4_CEDT_CXL_HOST_BRIDGE_STRUCTURE_CXL_VERSION_HB;
  PlatformRepo->CxlHostBridgeInfo[1].ComponentRegisterBase = 0x5000010000ULL;

  PlatformRepo->CxlFixedMemoryWindowInfo[0].BaseHostPhysicalAddress         = 0x6000000000ULL;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].WindowSizeBytes                 = SIZE_1GB;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].NumberOfInterleaveWays          = 2;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].InterleaveArithmetic            =
    EFI_ACPI_6_4_CEDT_CXL_FIXED_MEMORY_WINDOW_STRUCTURE_INTERLEAVE_ARITHMETIC_STANDARD_MODULO;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].HostBridgeInterleaveGranularity = 256;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].WindowRestrictions              =
    EFI_ACPI_6_4_CEDT_CXL_FIXED_MEMORY_WINDOW_STRUCTURE_WINDOW_RESTRICTIONS_HOST_ONLY_COHERENT |
    EFI_ACPI_6_4_CEDT_CXL_FIXED_MEMORY_WINDOW_STRUCTURE_WINDOW_RESTRICTIONS_VOLATILE;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].QtgId                     = 0;
  PlatformRepo->CxlFixedMemoryWindowInfo[0].InterleaveTargetTokens[0] =
    CXL_HOST_BRIDGE_REFERENCE_TOKEN (0);
  PlatformRepo->CxlFixedMemoryWindowInfo[0].InterleaveTargetTokens[1] =
    CXL_HOST_BRIDGE_REFERENCE_TOKEN (1);

  // Setup PCIe/CXL root complexes:
  //   PCI0 (seg 0) -> Standard PCIe, ProximityDomainNuma0 (DomainId = 10)
  //   PCI1 (seg 1) -> CXL Host Bridge 0 (UID = 0x10), ProximityDomainCxl (DomainId = 12)
  //   PCI2 (seg 2) -> Standard PCIe, CM_NULL_TOKEN (no _PXM emitted)
  //   PCI3 (seg 3) -> CXL Host Bridge 1 (UID = 0x20), CM_NULL_TOKEN (no _PXM emitted)
  for (Index = 0; Index < PLAT_PCI_SEGMENTS; Index++) {
    PlatformRepo->PciAddressMapInfo[Index].SpaceCode   = 2; // PCI_SS_M32
    PlatformRepo->PciAddressMapInfo[Index].PciAddress  = 0x10000000ULL + (Index * 0x10000000ULL);
    PlatformRepo->PciAddressMapInfo[Index].CpuAddress  = 0x10000000ULL + (Index * 0x10000000ULL);
    PlatformRepo->PciAddressMapInfo[Index].AddressSize = 0x10000000ULL;

    PlatformRepo->PciAddressMapRef[Index].ReferenceToken =
      REFERENCE_TOKEN (PciAddressMapInfo[Index]);

    PlatformRepo->PciConfigInfo[Index].BaseAddress           = 0x4000000000ULL + (Index * 0x10000000ULL);
    PlatformRepo->PciConfigInfo[Index].PciSegmentGroupNumber = (UINT16)Index;
    PlatformRepo->PciConfigInfo[Index].StartBusNumber        = 0;
    PlatformRepo->PciConfigInfo[Index].EndBusNumber          = 0xFF;
    PlatformRepo->PciConfigInfo[Index].AddressMapToken       =
      REFERENCE_TOKEN (PciAddressMapRef[Index]);
    PlatformRepo->PciConfigInfo[Index].InterruptMapToken     = CM_NULL_TOKEN;
    PlatformRepo->PciConfigInfo[Index].RootPortInfoToken     = CM_NULL_TOKEN;
    PlatformRepo->PciConfigInfo[Index].ProximityDomainToken  = CM_NULL_TOKEN;
    PlatformRepo->PciConfigInfo[Index].CxlHostBridgeToken    = CM_NULL_TOKEN;
  }

  PlatformRepo->PciConfigInfo[0].ProximityDomainToken =
    PROXIMITY_DOMAIN_REFERENCE_TOKEN (ProximityDomainNuma0);

  PlatformRepo->PciConfigInfo[1].ProximityDomainToken =
    PROXIMITY_DOMAIN_REFERENCE_TOKEN (ProximityDomainCxl);
  PlatformRepo->PciConfigInfo[1].CxlHostBridgeToken =
    CXL_HOST_BRIDGE_REFERENCE_TOKEN (0);

  PlatformRepo->PciConfigInfo[2].ProximityDomainToken = CM_NULL_TOKEN;

  PlatformRepo->PciConfigInfo[3].ProximityDomainToken = CM_NULL_TOKEN;
  PlatformRepo->PciConfigInfo[3].CxlHostBridgeToken   =
    CXL_HOST_BRIDGE_REFERENCE_TOKEN (1);
}

STATIC
EFI_STATUS
EFIAPI
HandleCmObject (
  IN  CONST CM_OBJECT_ID                CmObjectId,
  IN        VOID                        *Object,
  IN  CONST UINTN                       ObjectSize,
  IN  CONST UINTN                       ObjectCount,
  IN  OUT   CM_OBJ_DESCRIPTOR   *CONST  CmObjectDesc
  )
{
  CmObjectDesc->ObjectId = CmObjectId;
  CmObjectDesc->Size     = ObjectSize;
  CmObjectDesc->Data     = (VOID *)Object;
  CmObjectDesc->Count    = ObjectCount;
  DEBUG ((
    DEBUG_INFO,
    "INFO: CmObjectId = %x, Ptr = 0x%p, Size = %d, Count = %d\n",
    CmObjectId,
    CmObjectDesc->Data,
    CmObjectDesc->Size,
    CmObjectDesc->Count
    ));
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
HandleCmObjectRefByToken (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN        VOID                                          *Object,
  IN  CONST UINTN                                         ObjectSize,
  IN  CONST UINTN                                         ObjectCount,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  CONST CM_OBJECT_HANDLER_PROC                        HandlerProc,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObjectDesc
  )
{
  EFI_STATUS  Status;

  CmObjectDesc->ObjectId = CmObjectId;
  if (Token == CM_NULL_TOKEN) {
    CmObjectDesc->Size  = ObjectSize;
    CmObjectDesc->Data  = (VOID *)Object;
    CmObjectDesc->Count = ObjectCount;
    Status              = EFI_SUCCESS;
  } else {
    Status = HandlerProc (This, CmObjectId, Token, CmObjectDesc);
  }

  DEBUG ((
    DEBUG_INFO,
    "INFO: Token = 0x%p, CmObjectId = %x, Ptr = 0x%p, Size = %d, Count = %d\n",
    (VOID *)Token,
    CmObjectId,
    CmObjectDesc->Data,
    CmObjectDesc->Size,
    CmObjectDesc->Count
    ));
  return Status;
}

EFI_STATUS
EFIAPI
GetProximityDomainInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;
  UINTN                             Index;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  for (Index = 0; Index < ARRAY_SIZE (PlatformRepo->ProximityDomainInfos); Index++) {
    if (Token != REFERENCE_TOKEN (ProximityDomainInfos[Index])) {
      continue;
    }

    CmObject->ObjectId = CmObjectId;
    CmObject->Size     = sizeof (PlatformRepo->ProximityDomainInfos[0]);
    CmObject->Data     = (VOID *)&PlatformRepo->ProximityDomainInfos[Index];
    CmObject->Count    = 1;
    return EFI_SUCCESS;
  }

  return EFI_NOT_FOUND;
}

EFI_STATUS
EFIAPI
GetProximityDomainRelationInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  if (Token == CM_NULL_TOKEN) {
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  CmObject->ObjectId = CmObjectId;

  if (Token == REFERENCE_TOKEN (MemoryLatencies)) {
    CmObject->Size  = sizeof (PlatformRepo->MemoryLatencies[0]) * PlatformRepo->MemoryLatenciesCount;
    CmObject->Data  = (VOID *)&PlatformRepo->MemoryLatencies;
    CmObject->Count = PlatformRepo->MemoryLatenciesCount;
    return EFI_SUCCESS;
  }

  if (Token == REFERENCE_TOKEN (MemoryBws)) {
    CmObject->Size  = sizeof (PlatformRepo->MemoryBws[0]) * PlatformRepo->MemoryBwsCount;
    CmObject->Data  = (VOID *)&PlatformRepo->MemoryBws;
    CmObject->Count = PlatformRepo->MemoryBwsCount;
    return EFI_SUCCESS;
  }

  return EFI_NOT_FOUND;
}

EFI_STATUS
EFIAPI
GetPciAddressMapRef (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;
  UINTN                             Index;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  for (Index = 0; Index < ARRAY_SIZE (PlatformRepo->PciAddressMapRef); Index++) {
    if (Token != REFERENCE_TOKEN (PciAddressMapRef[Index])) {
      continue;
    }

    CmObject->ObjectId = CmObjectId;
    CmObject->Size     = sizeof (PlatformRepo->PciAddressMapRef[0]);
    CmObject->Data     = (VOID *)&PlatformRepo->PciAddressMapRef[Index];
    CmObject->Count    = 1;
    return EFI_SUCCESS;
  }

  return EFI_NOT_FOUND;
}

EFI_STATUS
EFIAPI
GetPciAddressMapInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;
  UINTN                             Index;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  for (Index = 0; Index < ARRAY_SIZE (PlatformRepo->PciAddressMapInfo); Index++) {
    if (Token != REFERENCE_TOKEN (PciAddressMapInfo[Index])) {
      continue;
    }

    CmObject->ObjectId = CmObjectId;
    CmObject->Size     = sizeof (PlatformRepo->PciAddressMapInfo[0]);
    CmObject->Data     = (VOID *)&PlatformRepo->PciAddressMapInfo[Index];
    CmObject->Count    = 1;
    return EFI_SUCCESS;
  }

  return EFI_NOT_FOUND;
}

EFI_STATUS
EFIAPI
GetCxlHostBridgeInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;
  UINTN                             Index;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  for (Index = 0; Index < ARRAY_SIZE (PlatformRepo->CxlHostBridgeInfo); Index++) {
    if (Token != PlatformRepo->CxlHostBridgeInfo[Index].Token) {
      continue;
    }

    CmObject->ObjectId = CmObjectId;
    CmObject->Size     = sizeof (PlatformRepo->CxlHostBridgeInfo[0]);
    CmObject->Data     = (VOID *)&PlatformRepo->CxlHostBridgeInfo[Index];
    CmObject->Count    = 1;
    return EFI_SUCCESS;
  }

  return EFI_NOT_FOUND;
}

EFI_STATUS
EFIAPI
GetGicCInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  if (Token != (CM_OBJECT_TOKEN)&PlatformRepo->GicCInfo) {
    return EFI_NOT_FOUND;
  }

  CmObject->ObjectId = CmObjectId;
  CmObject->Size     = sizeof (PlatformRepo->GicCInfo);
  CmObject->Data     = (VOID *)&PlatformRepo->GicCInfo;
  CmObject->Count    = ARRAY_SIZE (PlatformRepo->GicCInfo);

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
GetStandardNameSpaceObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS                        Status;
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  Status = EFI_SUCCESS;
  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  switch (GET_CM_OBJECT_ID (CmObjectId)) {
    case EStdObjCfgMgrInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->CmInfo,
                 sizeof (PlatformRepo->CmInfo),
                 1,
                 CmObject
                 );
      break;
    case EStdObjAcpiTableList:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->CmAcpiTableList,
                 sizeof (PlatformRepo->CmAcpiTableList),
                 ARRAY_SIZE (PlatformRepo->CmAcpiTableList),
                 CmObject
                 );
      break;
    default:
    {
      Status = EFI_NOT_FOUND;
      DEBUG ((
        DEBUG_ERROR,
        "ERROR: Object 0x%x. Status = %r\n",
        CmObjectId,
        Status
        ));
      break;
    }
  }

  return Status;
}

EFI_STATUS
EFIAPI
GetArchCommonNameSpaceObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS                      Status;
  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  Status       = EFI_NOT_FOUND;
  PlatformRepo = This->PlatRepoInfo;

  switch (GET_CM_OBJECT_ID (CmObjectId)) {
    case EArchCommonObjPowerManagementProfileInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->PmProfileInfo,
                 sizeof (PlatformRepo->PmProfileInfo),
                 1,
                 CmObject
                 );
      break;
    case EArchCommonObjProximityDomainInfo:
      Status = HandleCmObjectRefByToken (
                 This,
                 CmObjectId,
                 PlatformRepo->ProximityDomainInfos,
                 sizeof (PlatformRepo->ProximityDomainInfos),
                 ARRAY_SIZE (PlatformRepo->ProximityDomainInfos),
                 Token,
                 GetProximityDomainInfo,
                 CmObject
                 );
      break;
    case EArchCommonObjMemoryProximityDomainAttrInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->ProximityDomainAttrs,
                 sizeof (PlatformRepo->ProximityDomainAttrs),
                 ARRAY_SIZE (PlatformRepo->ProximityDomainAttrs),
                 CmObject
                 );
      break;
    case EArchCommonObjMemoryLatBwInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->MemoryLatBwInfos,
                 sizeof (PlatformRepo->MemoryLatBwInfos),
                 ARRAY_SIZE (PlatformRepo->MemoryLatBwInfos),
                 CmObject
                 );
      break;
    case EArchCommonObjProximityDomainRelationInfo:
      Status = GetProximityDomainRelationInfo (
                 This,
                 CmObjectId,
                 Token,
                 CmObject
                 );
      break;
    case EArchCommonObjPciConfigSpaceInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 PlatformRepo->PciConfigInfo,
                 sizeof (PlatformRepo->PciConfigInfo),
                 ARRAY_SIZE (PlatformRepo->PciConfigInfo),
                 CmObject
                 );
      break;
    case EArchCommonObjCmRef:
      Status = GetPciAddressMapRef (
                 This,
                 CmObjectId,
                 Token,
                 CmObject
                 );
      break;
    case EArchCommonObjPciAddressMapInfo:
      Status = GetPciAddressMapInfo (
                 This,
                 CmObjectId,
                 Token,
                 CmObject
                 );
      break;
    case EArchCommonObjCxlHostBridgeInfo:
      Status = HandleCmObjectRefByToken (
                 This,
                 CmObjectId,
                 PlatformRepo->CxlHostBridgeInfo,
                 sizeof (PlatformRepo->CxlHostBridgeInfo),
                 ARRAY_SIZE (PlatformRepo->CxlHostBridgeInfo),
                 Token,
                 GetCxlHostBridgeInfo,
                 CmObject
                 );
      break;
    case EArchCommonObjCxlFixedMemoryWindowInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 PlatformRepo->CxlFixedMemoryWindowInfo,
                 sizeof (PlatformRepo->CxlFixedMemoryWindowInfo),
                 ARRAY_SIZE (PlatformRepo->CxlFixedMemoryWindowInfo),
                 CmObject
                 );
      break;

    default:
    {
      Status = EFI_NOT_FOUND;
      DEBUG ((
        DEBUG_INFO,
        "INFO: Object 0x%x. Status = %r\n",
        CmObjectId,
        Status
        ));
      break;
    }
  } // switch

  return Status;
}

EFI_STATUS
EFIAPI
GetArmNameSpaceObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS                        Status;
  TEST_CM_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  Status = EFI_SUCCESS;
  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  switch (GET_CM_OBJECT_ID (CmObjectId)) {
    case EArmObjBootArchInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->BootArchInfo,
                 sizeof (PlatformRepo->BootArchInfo),
                 1,
                 CmObject
                 );
      break;

    case EArmObjGenericTimerInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->GenericTimerInfo,
                 sizeof (PlatformRepo->GenericTimerInfo),
                 1,
                 CmObject
                 );
      break;

 #if 0
    case EArmObjPlatformGenericWatchdogInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->Watchdog,
                 sizeof (PlatformRepo->Watchdog),
                 PLAT_WATCHDOG_COUNT,
                 CmObject
                 );
      break;

    case EArmObjPlatformGTBlockInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->GTBlockInfo,
                 sizeof (PlatformRepo->GTBlockInfo),
                 ARRAY_SIZE (PlatformRepo->GTBlockInfo),
                 CmObject
                 );
      break;

    case EArmObjGTBlockTimerFrameInfo:
      Status = HandleCmObjectRefByToken (
                 This,
                 CmObjectId,
                 PlatformRepo->GTBlock0TimerInfo,
                 sizeof (PlatformRepo->GTBlock0TimerInfo),
                 ARRAY_SIZE (PlatformRepo->GTBlock0TimerInfo),
                 Token,
                 GetGTBlockTimerFrameInfo,
                 CmObject
                 );
      break;

 #endif
    case EArmObjGicCInfo:
      Status = HandleCmObjectRefByToken (
                 This,
                 CmObjectId,
                 PlatformRepo->GicCInfo,
                 sizeof (PlatformRepo->GicCInfo),
                 ARRAY_SIZE (PlatformRepo->GicCInfo),
                 Token,
                 GetGicCInfo,
                 CmObject
                 );
      break;

    case EArmObjGicDInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->GicDInfo,
                 sizeof (PlatformRepo->GicDInfo),
                 1,
                 CmObject
                 );
      break;

 #if 0
    case EArmObjGicRedistributorInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->GicRedistInfo,
                 sizeof (PlatformRepo->GicRedistInfo),
                 PLAT_GIC_REDISTRIBUTOR_COUNT,
                 CmObject
                 );
      break;
 #endif

    case EArmObjGicItsInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->GicItsInfo,
                 sizeof (PlatformRepo->GicItsInfo),
                 1,
                 CmObject
                 );
      break;

 #if 0
    case EArmObjSerialConsolePortInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->SpcrSerialPort,
                 sizeof (PlatformRepo->SpcrSerialPort),
                 1,
                 CmObject
                 );
      break;

    case EArmObjPciConfigSpaceInfo:
      Status = HandleCmObjectRefByToken (
                 This,
                 CmObjectId,
                 PlatformRepo->PciConfigInfo,
                 sizeof (PlatformRepo->PciConfigInfo),
                 ARRAY_SIZE (PlatformRepo->PciConfigInfo),
                 Token,
                 GetPciConfigInfo,
                 CmObject
                 );
 #endif
      break;

    default:
    {
      Status = EFI_NOT_FOUND;
      DEBUG ((
        DEBUG_INFO,
        "INFO: Object 0x%x. Status = %r\n",
        CmObjectId,
        Status
        ));
      break;
    }
  }// switch

  return Status;
}

EFI_STATUS
EFIAPI
TestCmGetObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS  Status;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  switch (GET_CM_NAMESPACE_ID (CmObjectId)) {
    case EObjNameSpaceStandard:
      Status = GetStandardNameSpaceObject (This, CmObjectId, Token, CmObject);
      break;
    case EObjNameSpaceArchCommon:
      Status = GetArchCommonNameSpaceObject (This, CmObjectId, Token, CmObject);
      break;
    case EObjNameSpaceArm:
      Status = GetArmNameSpaceObject (This, CmObjectId, Token, CmObject);
      break;
    case EObjNameSpaceOem:
      Status = EFI_NOT_FOUND;
      break;
    default:
    {
      Status = EFI_INVALID_PARAMETER;
      DEBUG ((
        DEBUG_ERROR,
        "ERROR: Unknown Namespace Object = 0x%x. Status = %r\n",
        CmObjectId,
        Status
        ));
      break;
    }
  }

  return Status;
}

EFI_STATUS
EFIAPI
TestCmSetObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN        CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  return EFI_UNSUPPORTED;
}

/** A structure describing the configuration manager protocol interface.
*/
STATIC
CONST
EDKII_CONFIGURATION_MANAGER_PROTOCOL  FslConfigManagerProtocol = {
  CREATE_REVISION (1, 0),
  TestCmGetObject,
  TestCmSetObject,
  &TestCmRepositoryInfo
};

/**
  Entrypoint of Configuration Manager Dxe.

  @param  ImageHandle
  @param  SystemTable

  @return EFI_SUCCESS
  @return EFI_LOAD_ERROR
  @return EFI_OUT_OF_RESOURCES

**/
EFI_STATUS
EFIAPI
ConfigurationManagerDxeInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  PopulateRepository ();

  Status = gBS->InstallProtocolInterface (
                  &ImageHandle,
                  &gEdkiiConfigurationManagerProtocolGuid,
                  EFI_NATIVE_INTERFACE,
                  (VOID *)&FslConfigManagerProtocol
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: Failed to get Install Configuration Manager Protocol." \
      " Status = %r\n",
      Status
      ));
    goto error_handler;
  }

error_handler:
  return Status;
}
