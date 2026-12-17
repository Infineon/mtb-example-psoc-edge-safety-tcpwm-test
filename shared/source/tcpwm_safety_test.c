/*******************************************************************************
* File Name        : tcpwm_safety_test.c
*
* Description      : This is the source code for the Class-B safety test of
*                    the TCPWM peripheral, shared by the CM33 non-secure and CM55
*                    projects.
*
* Related Document : See README.md
*
********************************************************************************
* (c) 2026, Infineon Technologies AG, or an affiliate of Infineon
* Technologies AG. All rights reserved.
* This software, associated documentation and materials ("Software") is
* owned by Infineon Technologies AG or one of its affiliates ("Infineon")
* and is protected by and subject to worldwide patent protection, worldwide
* copyright laws, and international treaty provisions. Therefore, you may use
* this Software only as provided in the license agreement accompanying the
* software package from which you obtained this Software. If no license
* agreement applies, then any use, reproduction, modification, translation, or
* compilation of this Software is prohibited without the express written
* permission of Infineon.
*
* Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE
* IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
* INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF
* THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A
* SPECIFIC USE/PURPOSE OR MERCHANTABILITY.
* Infineon reserves the right to make changes to the Software without notice.
* You are responsible for properly designing, programming, and testing the
* functionality and safety of your intended application of the Software, as
* well as complying with any legal requirements related to its use. Infineon
* does not guarantee that the Software will be free from intrusion, data theft
* or loss, or other breaches ("Security Breaches"), and Infineon shall have
* no liability arising out of any Security Breaches. Unless otherwise
* explicitly approved by Infineon, the Software may not be used in any
* application where a failure of the Product or any consequences of the use
* thereof can reasonably be expected to result in personal injury.
*******************************************************************************/

/*******************************************************************************
* Header Files
*******************************************************************************/
#include <stdio.h>
#include "cybsp.h"
#include "SelfTest.h"
#include "tcpwm_safety_test.h"

/*******************************************************************************
* Macros
*******************************************************************************/
/* Core name and expected CPUID part number */
#if defined(COMPONENT_CM55)
    #define CORE_TAG                "CM55"
    #define CORE_DESCRIPTION        "Arm Cortex-M55 (proj_cm55)"
    #define CORE_CPUID_PARTNO       (0xD22UL)
#else
    #define CORE_TAG                "CM33"
    #define CORE_DESCRIPTION        "Arm Cortex-M33 non-secure (proj_cm33_ns)"
    #define CORE_CPUID_PARTNO       (0xD21UL)
#endif

/* Prefix for UART messages */
#define LOG_TAG                     "[" CORE_TAG "] "

/* Set when the CYBSP_LPCOMP_IN pin has the CYBSP_LPCOMP_IN_SELF_DRIVE alias in
 * design.modus (KIT_PSE84_AI and KIT_PSE84_HMI templates). The firmware then
 * drives the LPCOMP input pin instead of an external 1.8 V source. */
#if defined(CYBSP_LPCOMP_IN_SELF_DRIVE_PORT)
    #define LPCOMP_IN_SELF_DRIVE
#endif

/* Set when design.modus has no CYBSP_LPCOMP (KIT_PSE846_EVAL_EPC2 template).
 * All pins that can reach the LPCOMP are driven by other devices on the board,
 * so the firmware kills the PWM with a software command instead. */
#if !defined(CYBSP_LPCOMP_HW)
    #define PWM_GATEKILL_SOFTWARE_KILL
#endif

/* Available commands */
#define SELFTEST_CMD_TIMER          ('1')
#define SELFTEST_CMD_PWM            ('2')
#define SELFTEST_CMD_PWM_GATE_KILL  ('3')

/* The PWM self-test samples the TCPWM line-out status register on PSOC Edge,
 * so the pin arguments are ignored. */
#define PWM_IN_PIN_PORT             (NULL)
#define PWM_IN_PIN_NUM              (0U)

/* HF clock that feeds the TCPWM (CLK_HF10) */
#define PWM_SOURCE_HFCLK            (CY_MMIO_TCPWM0_CLK_HF_NR)

/* LPCOMP settling time in milliseconds */
#define LPCOMP_SETTLE_TIME_MS       (1U)

/* PWM restart time in microseconds */
#define PWM_RESTART_TIME_US         (100U)

#if defined(PWM_GATEKILL_SOFTWARE_KILL)
/* Maximum wait for the software kill to stop the counter, in microseconds */
#define PWM_KILL_TIMEOUT_US         (10000UL)

/* Settling time after the counter has stopped, in milliseconds */
#define PWM_KILL_SETTLE_TIME_MS     (1U)
#endif

/*******************************************************************************
* Global Variables
*******************************************************************************/
#if !defined(PWM_GATEKILL_SOFTWARE_KILL)
/* Low-power comparator context */
static cy_stc_lpcomp_context_t lpcomp_context;
#endif

/*******************************************************************************
* Function Prototypes
*******************************************************************************/
static void timer_test(void);
static void pwm_test(void);
static void pwm_gate_kill_test(void);
static void pwm_gate_kill_run(void);
static void pwm_gate_kill_release(void);

/*******************************************************************************
* Function Name: tcpwm_safety_test_init
********************************************************************************
* Summary:
* Prints the configured core and checks it against the CPUID part number. Also
* prints the list of available commands. The debug UART must be initialized
* before calling this function.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
void tcpwm_safety_test_init(void)
{
    uint32_t cpuid_partno = (SCB->CPUID & SCB_CPUID_PARTNO_Msk) >>
                            SCB_CPUID_PARTNO_Pos;

    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen. */
    printf("\x1b[2J\x1b[;H");

    printf("****************** "
           "Class-B: TCPWM SAFETY TEST "
           "****************** \r\n\n");

    printf("Self-tests running on : %s\r\n", CORE_DESCRIPTION);
    printf("CPUID part number     : 0x%03lX (%s)\r\n\n",
           (unsigned long)cpuid_partno,
           (CORE_CPUID_PARTNO == cpuid_partno) ? "verified" : "MISMATCH");

    /* Display available commands */
    printf("Available commands \r\n");
    printf("1 : Run SelfTest for Timer/ Counter\r\n");
    printf("2 : Run SelfTest for PWM\r\n");
    printf("3 : Run SelfTest for PWM Gate Kill\r\n\n");
}

/*******************************************************************************
* Function Name: tcpwm_safety_test_process
********************************************************************************
* Summary:
* Reads a command from the debug UART, and runs the corresponding
* Timer/Counter, PWM, or PWM Gate Kill self-test.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
void tcpwm_safety_test_process(void)
{
    uint32_t cmd = Cy_SCB_UART_Get(CYBSP_DEBUG_UART_HW);

    if (CY_SCB_UART_RX_NO_DATA != cmd)
    {
        if (SELFTEST_CMD_TIMER == cmd)
        {
            printf("\r\n" LOG_TAG "[Command] : Run SelfTest for Timer/ Counter\r\n");
            timer_test();
        }
        else if (SELFTEST_CMD_PWM == cmd)
        {
            printf("\r\n" LOG_TAG "[Command] : Run SelfTest for PWM\r\n");
            pwm_test();
        }
        else if (SELFTEST_CMD_PWM_GATE_KILL == cmd)
        {
            printf("\r\n" LOG_TAG "[Command] : Run SelfTest for PWM Gate Kill\r\n");
            pwm_gate_kill_test();
        }
        else
        {
            printf("\r\n" LOG_TAG "Enter a valid command\r\n");
        }
    }
}

/*******************************************************************************
* Function Name: timer_test
********************************************************************************
* Summary:
* Configures the dedicated TCPWM counter in Timer/Counter mode and verifies that
* the counter increments and reaches the compare value within the expected
* count window.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void timer_test(void)
{
    /* Initialize the TCPWM for timer/counter test */
    SelfTest_Timer_Counter_init(CYBSP_TIMER_COUNTER_TEST_HW,
                                CYBSP_TIMER_COUNTER_TEST_NUM,
                                &CYBSP_TIMER_COUNTER_TEST_config,
                                (IRQn_Type)CYBSP_TIMER_COUNTER_TEST_IRQ);

    /* Run Timer/Counter self-test */
    if (OK_STATUS != SelfTest_Counter_Timer())
    {
        printf(LOG_TAG "Error: Timer Counter fail\r\n");
    }
    else
    {
        printf(LOG_TAG "Success: Timer Counter pass\r\n");
    }

    /* Release the interrupt and the counter after the test */
    NVIC_DisableIRQ((IRQn_Type)CYBSP_TIMER_COUNTER_TEST_IRQ);
    Cy_TCPWM_Counter_Disable(CYBSP_TIMER_COUNTER_TEST_HW,
                             CYBSP_TIMER_COUNTER_TEST_NUM);
}

/*******************************************************************************
* Function Name: pwm_test
********************************************************************************
* Summary:
* Configures the dedicated TCPWM counter as a 1 ms period PWM with a 33% duty
* cycle. The PWM line output is sampled for five periods, and the off/on ratio
* is checked against the expected thresholds.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void pwm_test(void)
{
    /* Initialize the TCPWM for PWM test */
    if (OK_STATUS != SelfTest_PWM_init(CYBSP_PWM_HW, CYBSP_PWM_NUM,
                                       &CYBSP_PWM_config,
                                       (IRQn_Type)CYBSP_PWM_IRQ))
    {
        printf(LOG_TAG "Error: PWM self-test initialization fail\r\n");
        return;
    }

    /* Run PWM self-test */
    if (OK_STATUS != SelfTest_PWM(PWM_IN_PIN_PORT, PWM_IN_PIN_NUM,
                                  PWM_SOURCE_HFCLK))
    {
        printf(LOG_TAG "Error: PWM fail\r\n");
    }
    else
    {
        printf(LOG_TAG "Success: PWM pass\r\n");
    }

    /* Release the PWM and its interrupt after the test */
    SelfTest_PWM_DeInit((IRQn_Type)CYBSP_PWM_IRQ);
}

/*******************************************************************************
* Function Name: pwm_gate_kill_test
********************************************************************************
* Summary:
* Configures the dedicated PWM in "Stop on Kill" mode. The LPCOMP output is
* routed to the Kill input of the PWM. When the voltage on the LPCOMP positive
* input (CYBSP_LPCOMP_IN pin) is higher than the internal local reference, the
* comparator output kills the PWM. The test passes when the PWM counter has
* stopped.
*
* On KIT_PSE84_EVAL_EPC2 and KIT_PSE84_EVAL_EPC4 the input voltage is applied
* externally. On KIT_PSE84_AI and KIT_PSE84_HMI (LPCOMP_IN_SELF_DRIVE, set when
* the CYBSP_LPCOMP_IN_SELF_DRIVE alias exists in design.modus) the firmware
* drives the input pin: it first checks that a low
* input does not kill the PWM, then drives the pin high and checks that the PWM
* is killed.
*
* On KIT_PSE846_EVAL_EPC2 (PWM_GATEKILL_SOFTWARE_KILL, set when design.modus has
* no CYBSP_LPCOMP) the LPCOMP is not used and the Kill input of the PWM is
* disabled. The firmware calls Cy_TCPWM_TriggerStopOrKill_Single() on the
* running PWM and waits until the counter has stopped. This verifies the "Stop
* on Kill" behavior of the counter, but not the hardware kill signal path.
*
* This test has limited scope since it only checks that the counter value did
* not change between two reads 10 ms apart. For a stronger check, mtb-stl also
* provides SelfTest_PWM_GateKill_Outputs() (TCPWM v2 or later), which checks the
* stopped and kill status and the line-out levels. It requires the PWM to be
* configured in "Stop on Kill" mode with immediate kill, which this template
* does not enable.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void pwm_gate_kill_test(void)
{
    pwm_gate_kill_run();

    /* Single cleanup path for every exit of the test */
    pwm_gate_kill_release();
}

/*******************************************************************************
* Function Name: pwm_gate_kill_run
********************************************************************************
* Summary:
* Runs the PWM gate kill self-test and prints the result. The caller must call
* pwm_gate_kill_release() after this function returns, whatever the outcome.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void pwm_gate_kill_run(void)
{
    Cy_TCPWM_PWM_Disable(CYBSP_PWM_GATEKILL_HW, CYBSP_PWM_GATEKILL_NUM);

#if defined(PWM_GATEKILL_SOFTWARE_KILL)
    /* Configure the TCPWM for PWM operation */
    if (CY_TCPWM_SUCCESS != Cy_TCPWM_PWM_Init(CYBSP_PWM_GATEKILL_HW,
                                              CYBSP_PWM_GATEKILL_NUM,
                                              &CYBSP_PWM_GATEKILL_config))
    {
        printf(LOG_TAG "Error: PWM GateKill initialization fail\r\n");
        return;
    }

    /* Enable and start the PWM */
    Cy_TCPWM_PWM_Enable(CYBSP_PWM_GATEKILL_HW, CYBSP_PWM_GATEKILL_NUM);
    Cy_TCPWM_TriggerReloadOrIndex_Single(CYBSP_PWM_GATEKILL_HW,
                                         CYBSP_PWM_GATEKILL_NUM);

    /* The PWM must be running before the kill */
    if (OK_STATUS == SelfTest_PWM_GateKill(CYBSP_PWM_GATEKILL_HW,
                                           CYBSP_PWM_GATEKILL_NUM))
    {
        printf(LOG_TAG "Error: PWM GateKill precondition fail - "
               "PWM counter is not running\r\n");
        return;
    }

    /* Kill the running PWM with a software command */
    Cy_TCPWM_TriggerStopOrKill_Single(CYBSP_PWM_GATEKILL_HW,
                                      CYBSP_PWM_GATEKILL_NUM);

    /* The kill command is synchronized to the counter clock, so wait until
     * the counter has stopped before the self-test samples it. If the kill
     * does not take effect, the self-test reports the failure. */
    for (uint32_t wait_us = 0UL; (wait_us < PWM_KILL_TIMEOUT_US) &&
         (0UL != (Cy_TCPWM_PWM_GetStatus(CYBSP_PWM_GATEKILL_HW,
                                         CYBSP_PWM_GATEKILL_NUM) &
                  CY_TCPWM_PWM_STATUS_COUNTER_RUNNING)); wait_us++)
    {
        Cy_SysLib_DelayUs(1U);
    }
    Cy_SysLib_Delay(PWM_KILL_SETTLE_TIME_MS);
#else
#if defined(LPCOMP_IN_SELF_DRIVE)
    /* Keep the LPCOMP input low until the kill is requested */
    Cy_GPIO_Write(CYBSP_LPCOMP_IN_PORT, CYBSP_LPCOMP_IN_PIN, 0U);
#endif

    /* Initialize the low-power comparator */
    if (CY_LPCOMP_SUCCESS != Cy_LPComp_Init(CYBSP_LPCOMP_HW, CYBSP_LPCOMP_CHANNEL,
                                            &CYBSP_LPCOMP_config, &lpcomp_context))
    {
        printf(LOG_TAG "Error: LPCOMP initialization fail\r\n");
        return;
    }

    /* Connect the internal reference to the negative input */
    Cy_LPComp_UlpReferenceEnable(CYBSP_LPCOMP_HW);
    Cy_LPComp_ConnectULPReference(CYBSP_LPCOMP_HW, CYBSP_LPCOMP_CHANNEL);

    /* Configure the TCPWM for PWM operation */
    if (CY_TCPWM_SUCCESS != Cy_TCPWM_PWM_Init(CYBSP_PWM_GATEKILL_HW,
                                              CYBSP_PWM_GATEKILL_NUM,
                                              &CYBSP_PWM_GATEKILL_config))
    {
        printf(LOG_TAG "Error: PWM GateKill initialization fail\r\n");
        return;
    }

    /* Enable and start the PWM */
    Cy_TCPWM_PWM_Enable(CYBSP_PWM_GATEKILL_HW, CYBSP_PWM_GATEKILL_NUM);
    Cy_TCPWM_TriggerReloadOrIndex_Single(CYBSP_PWM_GATEKILL_HW,
                                         CYBSP_PWM_GATEKILL_NUM);

    /* The PWM must be running before the kill */
    if (OK_STATUS == SelfTest_PWM_GateKill(CYBSP_PWM_GATEKILL_HW,
                                           CYBSP_PWM_GATEKILL_NUM))
    {
        printf(LOG_TAG "Error: PWM GateKill precondition fail - "
               "PWM counter is not running\r\n");
        return;
    }

    /* Enable the comparator */
    Cy_LPComp_Enable(CYBSP_LPCOMP_HW, CYBSP_LPCOMP_CHANNEL, &lpcomp_context);
    Cy_SysLib_Delay(LPCOMP_SETTLE_TIME_MS);

    /* Restart the PWM if the comparator power-up killed it */
    if (0UL == Cy_LPComp_GetCompare(CYBSP_LPCOMP_HW, CYBSP_LPCOMP_CHANNEL))
    {
        Cy_TCPWM_PWM_Disable(CYBSP_PWM_GATEKILL_HW, CYBSP_PWM_GATEKILL_NUM);
        Cy_TCPWM_PWM_Enable(CYBSP_PWM_GATEKILL_HW, CYBSP_PWM_GATEKILL_NUM);
        Cy_TCPWM_TriggerReloadOrIndex_Single(CYBSP_PWM_GATEKILL_HW,
                                             CYBSP_PWM_GATEKILL_NUM);
        Cy_SysLib_DelayUs(PWM_RESTART_TIME_US);
    }

#if defined(LPCOMP_IN_SELF_DRIVE)
    /* A low input must not kill the PWM */
    if (OK_STATUS == SelfTest_PWM_GateKill(CYBSP_PWM_GATEKILL_HW,
                                           CYBSP_PWM_GATEKILL_NUM))
    {
        printf(LOG_TAG "Error: PWM GateKill fail - "
               "PWM stopped while the LPCOMP input is low\r\n");
        return;
    }

    /* Drive the LPCOMP input above the reference to kill the PWM */
    Cy_GPIO_Write(CYBSP_LPCOMP_IN_PORT, CYBSP_LPCOMP_IN_PIN, 1U);
    Cy_SysLib_Delay(LPCOMP_SETTLE_TIME_MS);
#endif
#endif /* PWM_GATEKILL_SOFTWARE_KILL */

    /* Run PWM GateKill self-test */
    if (OK_STATUS != SelfTest_PWM_GateKill(CYBSP_PWM_GATEKILL_HW,
                                           CYBSP_PWM_GATEKILL_NUM))
    {
        printf(LOG_TAG "Error: PWM GateKill fail\r\n");
#if !defined(LPCOMP_IN_SELF_DRIVE) && !defined(PWM_GATEKILL_SOFTWARE_KILL)
        printf(LOG_TAG "Ensure LPCOMP +ve pin is connected to 1.8 V - "
               "refer to the Hardware setup section in the README\r\n");
#endif
    }
    else
    {
        printf(LOG_TAG "Success: PWM GateKill pass\r\n");
    }
}

/*******************************************************************************
* Function Name: pwm_gate_kill_release
********************************************************************************
* Summary:
* Releases the resources used by the PWM gate kill test: resets the self-drive
* pin, disables the LPCOMP channel, the ULP reference and the LPCOMP block, and
* disables the PWM. It is safe to call it when the test stopped early.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void pwm_gate_kill_release(void)
{
#if defined(LPCOMP_IN_SELF_DRIVE)
    Cy_GPIO_Write(CYBSP_LPCOMP_IN_PORT, CYBSP_LPCOMP_IN_PIN, 0U);
#endif
#if !defined(PWM_GATEKILL_SOFTWARE_KILL)
    Cy_LPComp_Disable(CYBSP_LPCOMP_HW, CYBSP_LPCOMP_CHANNEL, &lpcomp_context);
    Cy_LPComp_UlpReferenceDisable(CYBSP_LPCOMP_HW);
    Cy_LPComp_GlobalDisable(CYBSP_LPCOMP_HW);
#endif
    Cy_TCPWM_PWM_Disable(CYBSP_PWM_GATEKILL_HW, CYBSP_PWM_GATEKILL_NUM);
}

/* [] END OF FILE */
