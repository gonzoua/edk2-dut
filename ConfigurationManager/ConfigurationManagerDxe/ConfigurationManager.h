/** @file
  Configuration Manager headers

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef CONFIGURATION_MANAGER_H
#define CONFIGURATION_MANAGER_H

/** The configuration manager version
*/
#define CONFIGURATION_MANAGER_REVISION  CREATE_REVISION (0, 0)

/** The OEM ID
*/
#define CFG_MGR_OEM_ID  { 'T', 'E', 'S', 'T', 'C', 'M' }

#define CFG_MGR_TABLE_ID  SIGNATURE_64 ('T','E','S','T','C','M',' ',' ')

/**
  @retval EFI_SUCCESS           Success.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The required object information is not found.
**/
typedef EFI_STATUS (*CM_OBJECT_HANDLER_PROC) (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  );

/** The number of ACPI tables to install
*/
#define PLAT_ACPI_TABLE_COUNT  7

#define PLAT_PCI_SEGMENTS              4
#define PLAT_CXL_HOST_BRIDGES          2
#define PLAT_CXL_FIXED_MEMORY_WINDOWS  1

// Two NUMA domains with CPU/memory + CXL
typedef enum {
  ProximityDomainNuma0,
  ProximityDomainNuma1,
  ProximityDomainCxl,
  ProximityDomainMax
} PROXIMITY_DOMAIN_ID;
#define PLAT_PROXIMITY_DOMAINS  ProximityDomainMax

// Access latency and bandwidth for main memory
typedef enum {
  MemoryLatBwAccessLatency,
  MemoryLatBwAccessBandwidth,
  MemoryLatBwMax
} PROXIMITY_LAT_BW_INFO_ID;
#define PLAT_MEMORY_LAT_BW_INFOS  MemoryLatBwMax

/** A structure describing the platform configuration
    manager repository information
*/
typedef struct PlatformRepositoryInfo {
  /// Configuration Manager Information
  CM_STD_OBJ_CONFIGURATION_MANAGER_INFO               CmInfo;

  /// List of ACPI tables
  CM_STD_OBJ_ACPI_TABLE_INFO                          CmAcpiTableList[PLAT_ACPI_TABLE_COUNT];

  /// Boot architecture information
  CM_ARM_BOOT_ARCH_INFO                               BootArchInfo;

  /// Power management profile information
  CM_ARCH_COMMON_POWER_MANAGEMENT_PROFILE_INFO        PmProfileInfo;

  /// Generic timer information
  CM_ARM_GENERIC_TIMER_INFO                           GenericTimerInfo;

  /// Generic timer block information
  CM_ARM_GTBLOCK_INFO                                 GTBlockInfo[1];

  /// Generic timer frame information
  CM_ARM_GTBLOCK_TIMER_FRAME_INFO                     GTBlock0TimerInfo[1];

  /// Watchdog information
  CM_ARM_GENERIC_WATCHDOG_INFO                        Watchdog;

  /// GIC CPU interface information
  CM_ARM_GICC_INFO                                    GicCInfo[1];

  /// GIC distributor information
  CM_ARM_GICD_INFO                                    GicDInfo;

  /// GIC Redistributor information
  CM_ARM_GIC_REDIST_INFO                              GicRedistInfo;

  /// GIC ITS information
  CM_ARM_GIC_ITS_INFO                                 GicItsInfo;

  // Proximity Domains
  CM_ARCH_COMMON_PROXIMITY_DOMAIN_INFO                ProximityDomainInfos[PLAT_PROXIMITY_DOMAINS];
  CM_ARCH_COMMON_MEMORY_PROXIMITY_DOMAIN_ATTR_INFO    ProximityDomainAttrs[PLAT_PROXIMITY_DOMAINS];
  CM_ARCH_COMMON_MEMORY_LAT_BW_INFO                   MemoryLatBwInfos[PLAT_MEMORY_LAT_BW_INFOS];
  UINTN                                               MemoryLatenciesCount;
  CM_ARCH_COMMON_PROXIMITY_DOMAIN_RELATION_INFO       MemoryLatencies[PLAT_PROXIMITY_DOMAINS * PLAT_PROXIMITY_DOMAINS];
  UINTN                                               MemoryBwsCount;
  CM_ARCH_COMMON_PROXIMITY_DOMAIN_RELATION_INFO       MemoryBws[PLAT_PROXIMITY_DOMAINS * PLAT_PROXIMITY_DOMAINS];

  // PCIe Configuration Space and Address Maps
  CM_ARCH_COMMON_PCI_CONFIG_SPACE_INFO                PciConfigInfo[PLAT_PCI_SEGMENTS];
  CM_ARCH_COMMON_PCI_ADDRESS_MAP_INFO                 PciAddressMapInfo[PLAT_PCI_SEGMENTS];
  CM_ARCH_COMMON_OBJ_REF                              PciAddressMapRef[PLAT_PCI_SEGMENTS];

  // CXL Host Bridges and Fixed Memory Windows
  CM_ARCH_COMMON_CXL_HOST_BRIDGE_INFO                 CxlHostBridgeInfo[PLAT_CXL_HOST_BRIDGES];
  CM_ARCH_COMMON_CXL_FIXED_MEMORY_WINDOW_INFO         CxlFixedMemoryWindowInfo[PLAT_CXL_FIXED_MEMORY_WINDOWS];
} TEST_CM_PLATFORM_REPOSITORY_INFO;

#endif // CONFIGURATION_MANAGER_H
