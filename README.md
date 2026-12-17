# PSOC&trade; Edge MCU: Class-B safety test – TCPWM peripherals

This code example demonstrates the usage of the ModusToolbox&trade; Class-B Safety Test Library (`mtb-stl`) to test the TCPWM resource, which is configured as a timer or counter, PWM, and PWM output gate kill in PSOC&trade; Edge MCUs. The example verifies the proper operation and accuracy of these peripherals, adhering to the IEC 60730 standard.

This code example has a three project structure: CM33 secure, CM33 non-secure, and CM55 projects. All three projects are programmed to the external QSPI flash and executed in Execute in Place (XIP) mode. Extended boot launches the CM33 secure project from a fixed location in the external flash, which then configures the protection settings and launches the CM33 non-secure application. Additionally, CM33 non-secure application enables CM55 CPU and launches the CM55 application.
> **Note:** On the KIT_PSE84_HMI, all three projects are programmed to the external OSPI flash instead of QSPI.


[View this README on GitHub.](https://github.com/Infineon/mtb-example-psoc-edge-safety-tcpwm-test)

[Provide feedback on this code example.](https://yourvoice.infineon.com/jfe/form/SV_1NTns53sK2yiljn?Q_EED=eyJVbmlxdWUgRG9jIElkIjoiQ0UyNDM5NjQiLCJTcGVjIE51bWJlciI6IjAwMi00Mzk2NCIsIkRvYyBUaXRsZSI6IlBTT0MmdHJhZGU7IEVkZ2UgTUNVOiBDbGFzcy1CIHNhZmV0eSB0ZXN0IOKAkyBUQ1BXTSBwZXJpcGhlcmFscyIsInJpZCI6InJha2VzaHBhdHJ1ZHUuYmFua2FAaW5maW5lb24uY29tIiwiRG9jIHZlcnNpb24iOiIxLjAuMCIsIkRvYyBMYW5ndWFnZSI6IkVuZ2xpc2giLCJEb2MgRGl2aXNpb24iOiJNQ0QiLCJEb2MgQlUiOiJJQ1ciLCJEb2MgRmFtaWx5IjoiUFNPQyJ9)

See [Design and implementation](docs/design_and_implementation.md) for the test criteria and the resources used on each kit.


## Requirements

- [ModusToolbox&trade;](https://www.infineon.com/modustoolbox) v3.9 or later (tested with v3.9)
- Board support package (BSP) minimum required version: 1.4.0
- Programming language: C
- Associated parts: All [PSOC&trade; Edge MCU](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm) parts


## Supported toolchains (make variable 'TOOLCHAIN')

- GNU Arm&reg; Embedded Compiler v14.2.1 (`GCC_ARM`) – Default value of `TOOLCHAIN`
- Arm&reg; Compiler v6.22 (`ARM`)
- IAR C/C++ Compiler v9.70.4 (`IAR`)
- Arm&reg; Toolchain for Embedded v22.1 (`LLVM_ARM`)


## Supported kits (make variable 'TARGET')

- [PSOC&trade; Edge E84 Evaluation Kit](https://www.infineon.com/KIT_PSE84_EVAL) (`KIT_PSE84_EVAL_EPC2`) – Default value of `TARGET`
- [PSOC&trade; Edge E84 Evaluation Kit](https://www.infineon.com/KIT_PSE84_EVAL) (`KIT_PSE84_EVAL_EPC4`)
- [PSOC&trade; Edge E84 AI Kit](https://www.infineon.com/KIT_PSE84_AI) (`KIT_PSE84_AI`)
- [PSOC&trade; Edge E84 HMI Kit](https://www.infineon.com/KIT_PSE84_HMI) (`KIT_PSE84_HMI`)
- [PSOC&trade; Edge E846 Evaluation Kit](https://www.infineon.com/KIT_PSE846_EVAL) (`KIT_PSE846_EVAL_EPC2`)

## Hardware setup

This example uses the board's default configuration. See the kit user guide to ensure that the board is configured correctly.

Ensure the following jumper and pin configuration on the board.
- BOOT SW must be in the HIGH/ON position
- J20 and J21 must be in the tristate/not connected (NC) position (for the PSOC&trade; Edge E84 Evaluation Kit)
- All SW8 DIP switches in OFF position (for the PSOC&trade; Edge E846 Evaluation Kit)

> **Note:** The BOOT SW setup is not required on KIT_PSE84_AI.

The timer/counter and PWM tests require no external connection. For the gate-kill test, use the low-power comparator (LPCOMP) input listed for your kit. KIT_PSE846_EVAL_EPC2 uses a software kill and needs no connection.

**Table 1. Connection for the PWM gate kill test**

 BSP | LPCOMP +ve pin (CYBSP_LPCOMP_IN) | Connection
 --- | -------------- | ----------
 KIT_PSE84_EVAL_EPC2 | P10[7] | Connect to a 1.8 V source
 KIT_PSE84_EVAL_EPC4 | P10[7] | Connect to a 1.8 V source
 KIT_PSE84_AI | P10[7] | None – driven by the firmware
 KIT_PSE84_HMI | P10[5] | None – driven by the firmware
 KIT_PSE846_EVAL_EPC2 | Not used | None – software kill

> **Note:**
> - Do not apply more than 1.8 V to the CYBSP_LPCOMP_IN pin on the PSOC&trade; Edge E84 Evaluation Kit. Do not drive the PSOC&trade; Edge AI and HMI CYBSP_LPCOMP_IN pins externally
> - On KIT_PSE84_EVAL_EPC2 and KIT_PSE84_EVAL_EPC4, P10[7] (Arduino D9) is shared with the Ethernet PHY receive output ETH_RXD1, which can hold the pin above the LPCOMP reference. The gate kill test can therefore pass even without the 1.8 V connection. To see the fail case, connect P10[7] to GND
> - On KIT_PSE84_AI and KIT_PSE84_HMI, the CYBSP_LPCOMP_IN pin is shared with another board signal. During the gate kill test, the firmware briefly drives this pin high, which turns on USER_LED1 (P10[7]) on KIT_PSE84_AI and enables the CO2 sensor 5 V supply (CO2_5V_EN, P10[5]) on KIT_PSE84_HMI. The pin is driven low again after the test
> - On KIT_PSE846_EVAL_EPC2, the `PWM_GATEKILL_SOFTWARE_KILL` define selects a software kill. All port 10 pins that can reach the LPCOMP are connected to the receive outputs of the Ethernet PHY (P10[4] ETH_RXD3/BT_HOST_WAKE, P10[5] ETH_RX_CTL, P10[6] ETH_RXD0, P10[7] ETH_RXD1), and the PHY reset is only pulled up, so the PHY always drives these pins. The gate kill test therefore verifies the "Stop on Kill" behavior of the counter but not the hardware kill signal path. See [Design and implementation](docs/design_and_implementation.md#test-commands-and-pass-criteria)

## Software setup

See the [ModusToolbox&trade; tools package installation guide](https://www.infineon.com/ModusToolboxInstallguide) for information about installing and configuring the tools package.

Install a terminal emulator if you do not have one. Instructions in this document use [Tera Term](https://teratermproject.github.io/index-en.html).

This example requires no additional software or tools.


## Operation

See [Using the code example](docs/using_the_code_example.md) for instructions on creating a project, opening it in various supported IDEs, and performing tasks, such as building, programming, and debugging the application within the respective IDEs.

1. Connect the board to your PC using the provided USB cable through the KitProg3 USB connector

2. Open a terminal program and select the KitProg3 COM port. Set the serial port parameters to 8N1 and 115200 baud

3. Program the application. Confirm that the terminal displays `Class-B: TCPWM SAFETY TEST`, the selected core, and the command menu

   **Figure 1. Example terminal output at startup (CM55)**

   ![TCPWM safety test banner showing CM55, verified CPUID 0xD22, and the three test commands](images/terminal-tcpwm-test.png)

4. Send `1` for timer/counter, `2` for PWM, or `3` for PWM gate kill. No Enter key is needed. Before sending `3`, check the [hardware setup](#hardware-setup) for your kit

5. Read the result for that command, for example `[CM33] Success: PWM pass`. When CM55 runs the tests, results start with `[CM55]`. An `Error` line identifies the failed check

6. To switch cores, set `SAFETY_TEST_CORE` in [tcpwm_safety_test.h](shared/include/tcpwm_safety_test.h) to `SAFETY_TEST_CORE_CM55` for CM55 or `SAFETY_TEST_CORE_CM33` for CM33 non-secure (default). Rebuild and program the entire application, then confirm the selected core in the UART banner before rerunning a test


## Related resources

Resources  | Links
-----------|----------------------------------
Application notes  | [AN235935](https://www.infineon.com/AN235935) – Getting started with PSOC&trade; Edge E8 MCU on ModusToolbox&trade; software
Code examples  | [Using ModusToolbox&trade;](https://github.com/Infineon/Code-Examples-for-ModusToolbox-Software) on GitHub
Device documentation | [PSOC&trade; Edge MCU datasheets](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm#documents) <br> [PSOC&trade; Edge MCU reference manuals](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm#documents)
Development kits | Select your kits from the [Evaluation board finder](https://www.infineon.com/cms/en/design-support/finder-selection-tools/product-finder/evaluation-board)
Libraries  | [mtb-dsl-pse8xxgp](https://github.com/Infineon/mtb-dsl-pse8xxgp) – Device support library for PSE8XXGP <br> [mtb-dsl-pse8x6](https://github.com/Infineon/mtb-dsl-pse8x6) – Device support library for PSE8X6 <br> [mtb-stl](https://github.com/Infineon/mtb-stl) – Class-B Safety Test Library <br> [retarget-io](https://github.com/Infineon/retarget-io) – Utility library to retarget STDIO messages to a UART port
Tools  | [ModusToolbox&trade;](https://www.infineon.com/modustoolbox) – ModusToolbox&trade; software is a collection of easy-to-use libraries and tools enabling rapid development with Infineon MCUs for applications ranging from wireless and cloud-connected systems, edge AI/ML, embedded sense and control, to wired USB connectivity using PSOC&trade; Industrial/IoT MCUs, AIROC&trade; Wi-Fi and Bluetooth&reg; connectivity devices, XMC&trade; Industrial MCUs, and EZ-USB&trade;/EZ-PD&trade; wired connectivity controllers. ModusToolbox&trade; incorporates a comprehensive set of BSPs, HAL, libraries, configuration tools, and provides support for industry-standard IDEs to fast-track your embedded application development

<br>


## Other resources

Infineon provides a wealth of data at [www.infineon.com](https://www.infineon.com) to help you select the right device, and quickly and effectively integrate it into your design.


## Document history

Document title: *CE243964 – PSOC&trade; Edge MCU: Class-B safety test – TCPWM peripherals*

 Version | Description of change
 ------- | ---------------------
 1.0.0   | New code example
<br>


All referenced product or service names and trademarks are the property of their respective owners.

The Bluetooth&reg; word mark and logos are registered trademarks owned by Bluetooth SIG, Inc., and any use of such marks by Infineon is under license.

PSOC&trade;, formerly known as PSoC&trade;, is a trademark of Infineon Technologies. Any references to PSoC&trade; in this document or others shall be deemed to refer to PSOC&trade;.

---------------------------------------------------------

(c) 2026, Infineon Technologies AG, or an affiliate of Infineon Technologies AG. All rights reserved.
This software, associated documentation and materials ("Software") is owned by Infineon Technologies AG or one of its affiliates ("Infineon") and is protected by and subject to worldwide patent protection, worldwide copyright laws, and international treaty provisions. Therefore, you may use this Software only as provided in the license agreement accompanying the software package from which you obtained this Software. If no license agreement applies, then any use, reproduction, modification, translation, or compilation of this Software is prohibited without the express written permission of Infineon.
<br>
Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A SPECIFIC USE/PURPOSE OR MERCHANTABILITY. Infineon reserves the right to make changes to the Software without notice. You are responsible for properly designing, programming, and testing the functionality and safety of your intended application of the Software, as well as complying with any legal requirements related to its use. Infineon does not guarantee that the Software will be free from intrusion, data theft or loss, or other breaches (“Security Breaches”), and Infineon shall have no liability arising out of any Security Breaches. Unless otherwise explicitly approved by Infineon, the Software may not be used in any application where a failure of the Product or any consequences of the use thereof can reasonably be expected to result in personal injury.