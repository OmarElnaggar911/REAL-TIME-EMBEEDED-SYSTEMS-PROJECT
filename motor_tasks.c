#include "main.h"
#include "cmsis_os2.h"
#include "motor_control.h"
#include "motor_tasks.h"
#include "lcd_i2c.h"
#include <stdio.h>
#include <stdint.h>

extern I2C_HandleTypeDef hi2c2;

/* Task periods (ms) matching our FreeRTOS architecture */
#define CONTROL_PERIOD_MS   20U
#define INPUT_PERIOD_MS     50U
#define LCD_PERIOD_MS       250U

#define EVT_HW_READY        (1U << 0)

static osEventFlagsId_t sys_events = NULL;

static void ControlTask(void *argument)
{
    (void)argument;

    if (MotorControl_Init() != HAL_OK)
    {
        MotorControl_EmergencyStop();
        Error_Handler();
    }

    /* Notify InputTask and LcdTask that hardware is initialized */
    (void)osEventFlagsSet(sys_events, EVT_HW_READY);

    uint32_t tick_freq = osKernelGetTickFreq();
    if (tick_freq == 0U) tick_freq = 1000U;

    uint32_t last_tick = osKernelGetTickCount();
    uint32_t next_wake = last_tick;

    for (;;)
    {
        next_wake += CONTROL_PERIOD_MS;
        if (osDelayUntil(next_wake) != osOK)
        {
            next_wake = osKernelGetTickCount();
        }

        uint32_t now = osKernelGetTickCount();
        float dt = (float)(now - last_tick) / (float)tick_freq;
        last_tick = now;

        if (dt < 0.005f) dt = 0.005f;
        if (dt > 0.100f) dt = 0.100f;

        MotorControl_Update(dt);
    }
}

static void InputTask(void *argument)
{
    (void)argument;

    (void)osEventFlagsWait(sys_events, EVT_HW_READY, osFlagsWaitAll | osFlagsNoClear, osWaitForever);

    for (;;)
    {
        MotorControl_SamplePot();
        (void)osDelay(INPUT_PERIOD_MS);
    }
}

static void LcdTask(void *argument)
{
    MotorStatus st;
    char line1[24];
    char line2[24];
    (void)argument;

    (void)osEventFlagsWait(sys_events, EVT_HW_READY, osFlagsWaitAll | osFlagsNoClear, osWaitForever);

    bool lcd_ready = LCD_Init(&hi2c2);

    for (;;)
    {
        if (!lcd_ready)
        {
            lcd_ready = LCD_Init(&hi2c2);
            (void)osDelay(500U);
            continue;
        }

        MotorControl_GetStatus(&st);

#if CALIBRATION_MODE
        (void)snprintf(line1, sizeof(line1), "M1:%-6d P:%-4u",
                       (int)st.enc1_raw, (unsigned int)st.adc_raw);
        (void)snprintf(line2, sizeof(line2), "M2:%-6d CAL   ",
                       (int)st.enc2_raw);
#else

        /* Row 1: target RPM + PWM duty (%) actually sent to each motor
         *        e.g. "T:120 D: 80/ 80"
         * Row 2: measured RPM of each encoder, or ERR if the motor is being
         *        driven but its encoder reports nothing
         *        e.g. "M1:118  M2:ERR " */
        unsigned int t_rpm  = (st.target_rpm > 999U) ? 999U : (unsigned int)st.target_rpm;
        unsigned int m1_rpm = (st.motor1_rpm > 999U) ? 999U : (unsigned int)st.motor1_rpm;
        unsigned int m2_rpm = (st.motor2_rpm > 999U) ? 999U : (unsigned int)st.motor2_rpm;
        unsigned int d1_pct = ((unsigned int)st.motor1_duty_permille + 5U) / 10U;
        unsigned int d2_pct = ((unsigned int)st.motor2_duty_permille + 5U) / 10U;
        if (d1_pct > 100U) d1_pct = 100U;
        if (d2_pct > 100U) d2_pct = 100U;

        char m1_txt[4];
        char m2_txt[4];
        if (st.enc1_fault != 0U) (void)snprintf(m1_txt, sizeof(m1_txt), "ERR");
        else                     (void)snprintf(m1_txt, sizeof(m1_txt), "%3u", m1_rpm);
        if (st.enc2_fault != 0U) (void)snprintf(m2_txt, sizeof(m2_txt), "ERR");
        else                     (void)snprintf(m2_txt, sizeof(m2_txt), "%3u", m2_rpm);

        (void)snprintf(line1, sizeof(line1), "T:%3u D:%3u/%3u", t_rpm, d1_pct, d2_pct);
        (void)snprintf(line2, sizeof(line2), "M1:%s  M2:%s ", m1_txt, m2_txt);
#endif
        line1[16] = '\0';
        line2[16] = '\0';
        LCD_SetCursor(0U, 0U);
        LCD_Print(line1);
        LCD_SetCursor(1U, 0U);
        LCD_Print(line2);

        (void)osDelay(LCD_PERIOD_MS);
    }
}

void MotorTasks_Init(void)
{
    sys_events = osEventFlagsNew(NULL);
    if (sys_events == NULL) Error_Handler();

    static const osThreadAttr_t control_attr = {
        .name       = "ControlTask",
        .stack_size = 1024U,
        .priority   = osPriorityHigh
    };

    static const osThreadAttr_t input_attr = {
        .name       = "InputTask",
        .stack_size = 512U,
        .priority   = osPriorityNormal
    };

    static const osThreadAttr_t lcd_attr = {
        .name       = "LcdTask",
        .stack_size = 1024U,
        .priority   = osPriorityLow
    };

    if (osThreadNew(ControlTask, NULL, &control_attr) == NULL) Error_Handler();
    if (osThreadNew(InputTask,   NULL, &input_attr)   == NULL) Error_Handler();
    if (osThreadNew(LcdTask,     NULL, &lcd_attr)     == NULL) Error_Handler();
}
