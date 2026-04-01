/*******************************************************************************
* File Name:   main.c
*
* Description: This is the source code for the SAR ADC basic example for
*              ModusToolbox.
*
* Related Document: See README.md
*
*
*******************************************************************************
 * (c) 2025, Infineon Technologies AG, or an affiliate of Infineon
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
#include "cybsp.h"
#include "cy_pdl.h"
#include "mtb_hal.h"
#include "cy_retarget_io.h"

/******************************************************************************
* Macros
*******************************************************************************/
/* 8MHz IMO clock with 8000000 reload value to generate 1s interrupt */
#define SYSTICK_RELOAD_VAL          (8000000UL)

/* ADC channel result valid value */
#define ADC_RESULT_VALID_VAL        (0xFFFF)

/*******************************************************************************
* Global Variables
*******************************************************************************/
/* For the Retarget-IO (Debug UART) usage */
static cy_stc_scb_uart_context_t  DEBUG_UART_context;   /* Debug UART context */
static mtb_hal_uart_t DEBUG_UART_hal_obj;               /* Debug UART HAL object */

/* SysTick one second flag */
volatile bool systick_one_second_flag = false;

/* ADC conversion starting flag */
volatile bool start_adc_conversion = false;

/*******************************************************************************
* Function Prototypes
*******************************************************************************/
/* ADC channel result reading */
uint16_t read_adc_channel_result(void);

/* SysTick interrupt handler */
void systick_intr_handler(void);

/* Check if the user button is pressed */
bool user_button_is_pressed(void);

/*******************************************************************************
* Function Definitions
*******************************************************************************/

/*******************************************************************************
* Function Name: main
*********************************************************************************
* Summary:
* This is the main function.
*
* Parameters:
*  void
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result;

    /* Initialize the device and board peripherals */
    result = cybsp_init();
    /* Board init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Initialize the debug UART */
    result = Cy_SCB_UART_Init(CYBSP_DEBUG_UART_HW, &CYBSP_DEBUG_UART_config, &DEBUG_UART_context);
    /* UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }
    Cy_SCB_UART_Enable(CYBSP_DEBUG_UART_HW);

    /* Setup the HAL UART */
    result = mtb_hal_uart_setup(&DEBUG_UART_hal_obj, &CYBSP_DEBUG_UART_hal_config, &DEBUG_UART_context, NULL);
    /* HAL UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Initialize retarget-io to use the debug UART port */
    result = cy_retarget_io_init(&DEBUG_UART_hal_obj);
    /* retarget-io init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Initialize the systick, set the 8MHz IMO as clock source */
    Cy_SysTick_Init(CY_SYSTICK_CLOCK_SOURCE_CLK_IMO, SYSTICK_RELOAD_VAL);
    /* Set Systick interrupt callback */
    Cy_SysTick_SetCallback(0, systick_intr_handler);

    /* Initialize ADC */
    if(CY_SAR2_SUCCESS != Cy_SAR2_Init(USER_ADC_HW, &USER_ADC_config))
    {
        CY_ASSERT(0);
    }

    /* CLear ADC conversion starting flag */
    start_adc_conversion = false;

    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen */
    printf("\x1b[2J\x1b[;H");
    printf("********************************************************************************\r\n");
    printf("SAR ADC basic example\r\n");
    printf("********************************************************************************\r\n");
    printf("Press user button to start or stop SAR ADC conversion\r\n");

    /* Enable global interrupts */
    __enable_irq();

    for (;;)
    {
        /* Check if 'SW' was pressed */
        if(user_button_is_pressed())
        {
            if(!start_adc_conversion)
            {
                start_adc_conversion = true;
                /* Enable Systick and the Systick interrupt */
                Cy_SysTick_Enable();
                systick_one_second_flag = false;
                printf("\r\nStart SAR ADC conversion\r\n");
            }
            else
            {
                start_adc_conversion = false;
                printf("Stop SAR ADC conversion\r\n");
                /* Disable Systick and the Systick interrupt */
                Cy_SysTick_Disable();
            }
        }

        /* If flag is true, trigger SAR ADC every second */
        if(start_adc_conversion && systick_one_second_flag)
        {
            systick_one_second_flag = false;
            /* Read ADC channel result */
            uint16_t adc_result = read_adc_channel_result();
            if(adc_result != ADC_RESULT_VALID_VAL)
            {
                printf("ADC channel result of potentiometer = %d\r\n", adc_result);
            }
            else
            {
                printf("ADC channel result is valid\r\n");
            }
        }
    }
}

/*******************************************************************************
* Function Name: read_adc_channel_result
********************************************************************************
* Summary:
* This function is the SAR ADC channel result reading by polling.
*
* Parameters:
*  void
*
* Return:
*  uint16_t - Return ADC conversion result; 0xFFFF.
*
*******************************************************************************/
uint16_t read_adc_channel_result(void)
{
    uint32_t status = 0;
    uint32_t result_status = 0;
    uint16_t channel_result = ADC_RESULT_VALID_VAL;

    /* Trigger SAR ADC group 0 conversion */
    Cy_SAR2_Channel_SoftwareTrigger(USER_ADC_HW, USER_ADC_channel_0_IDX);

    /* Wait for group conversion done */
    do
    {
        status = Cy_SAR2_Channel_GetGroupStatus(USER_ADC_HW, USER_ADC_channel_0_IDX);
    } while(!(status & 0xFFFF));

    /* Check whether the group conversion completed */
    if(CY_SAR2_GRP_COMPLETE == (status & CY_SAR2_GRP_COMPLETE))
    {
        /* Get the ADC conversion result and status */
        channel_result = Cy_SAR2_Channel_GetResult(USER_ADC_HW, USER_ADC_channel_0_IDX, &result_status);
        if(CY_SAR2_STATUS_VALID != (result_status & CY_SAR2_STATUS_VALID))
        {
            channel_result = ADC_RESULT_VALID_VAL;
        }
    }

    /* Clear ADC channel status by clearing interrup register */
    Cy_SAR2_Channel_ClearInterrupt(USER_ADC_HW, USER_ADC_channel_0_IDX, status & 0xFFFF);

    return channel_result;
}

/*******************************************************************************
* Function Name: systick_intr_handler
********************************************************************************
*  Summary:
*  Systick interrupt handler
*
*  Parameters:
*  None
*
*  Return:
*  None
*
**********************************************************************************/
void systick_intr_handler(void)
{
    systick_one_second_flag = true;
}

/*******************************************************************************
* Function Name: user_button_is_pressed
****************************************************************************//**
* Summary:
*  Check if the user button is pressed.
*
* Return:
*  Returns the status of user button.
*
*******************************************************************************/
bool user_button_is_pressed(void)
{
    uint32_t pressCount = 0;

    if(Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_NUM) != CYBSP_BTN_PRESSED)
    {
        return false;
    }
    /* Check if User button is pressed */
    while (Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_NUM) == CYBSP_BTN_PRESSED)
    {
        /* Wait for 10 ms */
        Cy_SysLib_Delay(10);
        pressCount++;
    }
    /* Add a delay to avoid glitches */
    Cy_SysLib_Delay(10);

    if(10 < pressCount)
    {
        return true;
    }
    else
    {
        return false;
    }
}

/* [] END OF FILE */
