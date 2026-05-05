/** @file
  Differentiated System Description Table Fields (DSDT)

  Copyright (c) 2014 - 2021, ARM Ltd. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <IndustryStandard/Acpi60.h>

#define EFI_ACPI_ARM_OEM_REVISION     0x20200810

DefinitionBlock("Dsdt.aml", "DSDT", 2, "OVT", "TEST", EFI_ACPI_ARM_OEM_REVISION) {
  Scope(_SB) {

    //
    // Declare an _OSC (Operating System Capabilities) method.
    //
    // Argments:
    //   Arg0  A Buffer containing a UUID
    //   Arg1  An Integer containing a Revision ID of the buffer format
    //   Arg2  An Integer containing a count of entries in Arg3
    //   Arg3  A Buffer containing a list of DWORD capabilities
    // Return Value:
    //   A Buffer containing a list of capabilities
    // See the APCI spec 6.4, Section 6.2.11,
    //

    Method (_OSC, 4, Serialized) {         // _OSC: Operating System Capabilities
      CreateDWordField (Arg3, 0x00, STS0)  // First DWORD is used to return Status/Errors
      CreateDWordField (Arg3, 0x04, CAP0)  // Capabilities being checked by the OS

      // Check if the OS is querying/negotiating or asserting ownership
      And(STS0, 0x1, Local0)

      And(STS0, 0xFFFFFFE0, STS0)   // Clear all the Status bits

      // Check that the OS is asking for the UUID_PLATFORM_CAPABILITIES
      If (LEqual(Arg0, ToUUID ("0811b06e-4a27-44f9-8d60-3cbbc22e7b48"))) {
        // It has to be Version 1, and it only supports only 2 DWORDS.
        If (LNotEqual(Arg1, One) || LNotEqual(Arg2, 0x2)) {
          Or(STS0, 0x0A, STS0)          // Unrecognized Revision, OSC failure
        } Else {
          //
          // Check the capability bits defined in the ACPI spec 6.2.11.2
          //
          // Unsupported capabilities:
          // - Processor Aggregator Device                    0x1
          // - _OST Processing                                0x2
          // - _PR3 support                                   0x4
          // - Insertion/Ejection support                     0x8
          // - Platform Coordinated Low Power Idle           0x80
          // - OS initiated Low Power Idle                  0x100
          // - Fast Thermal Sampling                        0x200
          // - 16 p-state                                   0x400
          // - Diverse CPPC Highest Optimization Support   0x1000
          // - Battery Charge Limiting Support            0x80000
          //                                            ----------
          //                                              0x8178f
          If (LNotEqual(And(CAP0, 0x8178f), 0x0)) {
            And(CAP0, Not(0xFFF8178F), CAP0)
            Or(STS0, 0x10, STS0)        // Capability cleared
            // If this was not just a query by the OS
            // set the error bit as well.
            If (LEqual(Local0, 0x0)) {
              Or(STS0, 0x2, STS0)        // _OSC failure
            }
          }

          // Supported capabilities:
          // - APEI                                          0x10
          // - CPPC                                          0x20
          // - CPPC v2                                       0x40
          // - Interrupt ResourceSource support            0x2000
          // - Multi PCC channel support for CPPC         0x10000
          //                                             ---------
          //                                              0x12070
          Or(CAP0, 0x12070, CAP0)

          // Ignored capabilities:
          // - OS supports Generic Event Device            0x800
          // - Flexible Address Space for CPPC Registers  0x4000
          // - OS supports GHES_ASSIST                    0x8000
          // - OS supports Generic Initiator             0x20000
          // - OS supports Native USB4                   0x40000
          // - OS supports PCI BAR Target GAS           0x100000
        }
      } Else {
        And(STS0, 0xFFFFFFE0, STS0)
        Or(STS0, 0x06, STS0)            // Unrecognized UUID, OSC Failure
      }
      Return (Arg3)
    }
  } // Scope (_SB)
}
