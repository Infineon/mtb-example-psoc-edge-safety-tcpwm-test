[Click here](../README.md) to view the README.

## Design and implementation

All PSOC&trade; Edge E84 MCU applications have a dual-CPU three-project structure to develop code for the CM33 and CM55 cores. The CM33 core has two separate projects for the secure processing environment (SPE) and non-secure processing environment (NSPE). A project folder consists of various subfolders, each denoting a specific aspect of the project. Both cores use the same [test implementation](../shared/source/tcpwm_safety_test.c) and [core selection header](../shared/include/tcpwm_safety_test.h), and only one core owns the debug UART and runs the TCPWM self-tests. The three project folders are as follows:

**Table 1. Application projects**

Project | Description
--------|------------------------
*proj_cm33_s* | Project for CM33 secure processing environment (SPE)
*proj_cm33_ns* | Project for CM33 non-secure processing environment (NSPE)
*proj_cm55* | CM55 project

<br>

In this code example, at device reset, the secure boot process starts from the ROM boot with the secure enclave (SE) as the root of trust (RoT). From the secure enclave, the boot flow is transferred to the system CPU subsystem, where the secure CM33 application is executed. After completing the required secure configurations, the flow is transferred to the non-secure CM33 application. The *proj_cm33_s* project configures the system (clocks, pins, clock-to-peripheral connections, and trigger routing) from the *design.modus* file. In the *proj_cm33_ns* and *proj_cm55* projects, the BSP initialization function (`cybsp_init()`) only initializes the configurator data structures and the memory protection unit (MPU); it does not initialize the peripherals again. The CM33 non-secure application enables the CM55 core using the `Cy_SysEnableCM55()` function.

The self-tests run on one core, selected at build time with the `SAFETY_TEST_CORE` macro in *shared/include/tcpwm_safety_test.h* (`SAFETY_TEST_CORE_CM33` or `SAFETY_TEST_CORE_CM55`). Because both projects include this header, a single setting controls both images. The header derives `SAFETY_TEST_ON_THIS_CORE` from `SAFETY_TEST_CORE` and the `COMPONENT_CM33`/`COMPONENT_CM55` define of the project being built; each *main.c* uses it to decide whether its CPU runs the self-tests or enters DeepSleep mode.

**Table 2. Self-test core selection**

 `SAFETY_TEST_CORE` | CM33 non-secure CPU (*proj_cm33_ns*) | CM55 CPU (*proj_cm55*)
 ------------------ | ------------------------------------ | ----------------------
 `SAFETY_TEST_CORE_CM33` (default) | Enables CM55, initializes the debug UART, and runs the self-tests | Enters DeepSleep mode
 `SAFETY_TEST_CORE_CM55` | Enables CM55 and enters DeepSleep mode | Initializes the debug UART and runs the self-tests

<br>

The self-test application is implemented once in *shared/source/tcpwm_safety_test.c* and is added to both the *proj_cm33_ns* and *proj_cm55* builds through the `SOURCES` and `INCLUDES` variables of their Makefiles. Both projects include the mtb-stl and retarget-io libraries, and each has its own *retarget_io_init.c* file. Only one CPU initializes and uses the debug UART, so the two CPUs never access the UART at the same time.

On the selected core, the retarget-io middleware is configured to use the debug UART, and the onboard KitProg3 acts as the USB-UART bridge to create the virtual COM port. `tcpwm_safety_test_init()` prints a banner that shows the configured core and checks it against the CPUID part number (`0xD21` for Cortex&reg;-M33, `0xD22` for Cortex&reg;-M55); it is reported as `verified` when it matches. The test result and application messages are prefixed with `[CM33]` or `[CM55]`. `tcpwm_safety_test_process()` then polls the debug UART for a command. Each command runs one self-test from the Class-B Safety Test Library (mtb-stl):

### Test commands and pass criteria

- **Command `1` – Timer/counter test**: `SelfTest_Timer_Counter_init()` initializes the dedicated counter and installs the self-test ISR. `SelfTest_Counter_Timer()` programs the period (65535) and compare (50000) values, starts the counter, waits for the compare interrupt, and checks that the count value falls within the expected window (48800 to 51200). The counter interrupt and the counter are released after the test.

- **Command `2` – PWM test**: `SelfTest_PWM_init()` initializes the dedicated PWM and its terminal-count interrupt. `SelfTest_PWM()` configures a 1 ms period with a 33% duty cycle, samples the TCPWM line-out status for five periods, and checks that the off/on ratio is between 1.875 and 2.125. On PSOC&trade; Edge E84 and E846, the PWM period is computed from the HF clock that feeds the TCPWM peripheral clock dividers; this is CLK_HF10 (100 MHz), passed as `CY_MMIO_TCPWM0_CLK_HF_NR`. No external pin connection is needed. `SelfTest_PWM_DeInit()` releases the PWM and its interrupt.

- **Command `3` – PWM gate kill test**: The dedicated PWM is configured in "Stop on Kill" mode with the Kill 0 input set to rising edge. The LPCOMP output (channel 0, or channel 1 on KIT_PSE84_HMI) is routed through the trigger multiplexer to the Kill input of the PWM. The LPCOMP compares the CYBSP_LPCOMP_IN pin (positive input, routed through AMUXBUS B) with the internal local reference (negative input). The application first verifies that the PWM counter is running, then enables the comparator. A power-up transient of the comparator that kills the PWM while the settled output is low is cleared by restarting the PWM. `SelfTest_PWM_GateKill()` then reads the counter twice, 10 ms apart; the test passes when the counter has stopped. This test has limited scope since it only checks that the counter value did not change between two reads 10 ms apart. For a stronger check, mtb-stl also provides `SelfTest_PWM_GateKill_Outputs()` (TCPWM v2 or later), which checks the stopped and kill status and the line-out levels. It requires the PWM to be configured in "Stop on Kill" mode with immediate kill, which this code example does not enable.

> **Note:** The BSP routing code connects only the positive input of the LPCOMP (the CYBSP_LPCOMP_IN pin through the input switch of the other comparator and AMUXBUS B). The application calls `Cy_LPComp_ConnectULPReference()` to connect the local reference to the negative input before it enables the comparator.

On KIT_PSE84_AI and KIT_PSE84_HMI, the *design.modus* file of the kit adds the `CYBSP_LPCOMP_IN_SELF_DRIVE` alias to the LPCOMP input pin. When the alias is present, the application enables the self-drive code (`LPCOMP_IN_SELF_DRIVE`). It is based on the template, not on the BSP name, so it still works if you rename the BSP. These kits have no header pin that can reach the LPCOMP, so an on-board pin is used as the LPCOMP positive input: P10[7] (USER_LED1) on KIT_PSE84_AI and P10[5] (CO2_5V_EN) on KIT_PSE84_HMI. The pin is routed the same way as on KIT_PSE84_EVAL_EPC2 but stays a strong-drive GPIO. The application holds the pin low while it enables the comparator, checks with `SelfTest_PWM_GateKill()` that the PWM is still running (a low input must not kill the PWM), then drives the pin high and checks that the PWM is killed. The pin is driven low again after the test. If you use another kit, keep the alias only on a pin that the firmware may drive.

On KIT_PSE846_EVAL_EPC2, the `PWM_GATEKILL_SOFTWARE_KILL` define selects a software kill. The application sets it when *design.modus* has no CYBSP_LPCOMP. All port 10 pins that can reach the LPCOMP are connected to the receive outputs of the Ethernet PHY (P10[4] ETH_RXD3/BT_HOST_WAKE, P10[5] ETH_RX_CTL, P10[6] ETH_RXD0, P10[7] ETH_RXD1), and the PHY reset is only pulled up, so the PHY always drives these pins. The LPCOMP is not configured, and the Kill input of the gate kill PWM is disabled in the BSP. The application verifies that the PWM counter is running, calls `Cy_TCPWM_TriggerStopOrKill_Single()` on the running PWM, and waits until the counter status shows that it has stopped (the command is synchronized to the counter clock) before it calls `SelfTest_PWM_GateKill()`. This verifies the "Stop on Kill" behavior of the counter but not the hardware kill signal path.

The TCPWM, LPCOMP, clock, pin, and trigger routing resources are configured with the Device Configurator in the CE's own *templates/TARGET_\<kit\>/config/design.modus* file for each kit, using the PDL personalities. The application uses only the aliases, so the same code runs on all supported kits and on both cores. All these resources are accessible from every protection context, so the CM55 CPU can run the self-tests without changes to the protection settings.

### Resources and settings

**Table 3. Application resources**

 Resource | Alias/object | KIT_PSE84_EVAL_EPC2 / KIT_PSE84_EVAL_EPC4 | KIT_PSE84_AI | KIT_PSE84_HMI | KIT_PSE846_EVAL_EPC2 | Purpose
 :------- | :----------- | :---------------------------------------- | :----------- | :------------ | :------------------- | :------
 SCB UART (PDL) | CYBSP_DEBUG_UART | SCB2 | SCB2 | SCB2 | SCB2 | Debug UART used by retarget-io and for command input
 TCPWM | CYBSP_TIMER_COUNTER_TEST | TCPWM[0] Group[0] Counter[2] | TCPWM[0] Group[0] Counter[3] | TCPWM[0] Group[0] Counter[2] | TCPWM[0] Group[0] Counter[5] | Timer/counter for the timer/counter test
 TCPWM | CYBSP_PWM | TCPWM[0] Group[0] Counter[3] | TCPWM[0] Group[0] Counter[5] | TCPWM[0] Group[0] Counter[3] | TCPWM[0] Group[0] Counter[3] | PWM for the PWM test
 TCPWM | CYBSP_PWM_GATEKILL | TCPWM[0] Group[0] Counter[4] | TCPWM[0] Group[0] Counter[6] | TCPWM[0] Group[0] Counter[4] | TCPWM[0] Group[0] Counter[4], Kill input disabled (software kill) | PWM for the PWM gate kill test (Stop on Kill, Kill 0 = LPCOMP output)
 Peripheral clock | CYBSP_TCPWM_TEST_CLK_DIV | PERI[0] Group[1] 8-bit divider[4] | PERI[0] Group[1] 8-bit divider[4] | PERI[0] Group[1] 8-bit divider[3] | PERI[0] Group[1] 8-bit divider[4] | Counter clock for the three test counters (CLK_HF10 / 1 = 100 MHz)
 Low-power comparator | CYBSP_LPCOMP | Channel 0 | Channel 0 | Channel 1 | Not used | Generates the gate kill signal (local reference on the negative input)
 GPIO | CYBSP_LPCOMP_IN | P10[7] (CYBSP_ARD_D9), analog, external 1.8 V | P10[7] (CYBSP_USER_LED1), strong drive, driven by firmware | P10[5] (CYBSP_CO2_5V_EN), strong drive, driven by firmware | Not used | Positive input of the comparator (via AMUXBUS B)

> **Note:** On KIT_PSE846_EVAL_EPC2, CYBSP_TIMER_COUNTER_TEST uses TCPWM[0] Group[0] Counter[5] because Counter[2] is used by the BSP's CYBSP_PWM_LED_CTRL (USER_LED3, P20[7]). The LPCOMP is not configured and P10[7] keeps only its BSP alias CYBSP_ETH_RXD_1; see the software kill description of command `3`.

<br>