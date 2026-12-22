#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

#include "main.h"
#include <stdint.h>

/* Set to 1U during Stage 3 to display raw encoder counts on the LCD.
 * Set to 0U for normal Closed-Loop PID + Cross-Coupled Sync operation. */
#define CALIBRATION_MODE    0U

/* Set to 0U to control target RPM with the 10k potentiometer.
 * Set to 1U to use a fixed constant target RPM (useful for step tests). */
#define USE_FIXED_TARGET    0U
#define FIXED_TARGET_RPM    100.0f

typedef struct
{
    uint16_t target_rpm;
    uint16_t motor1_rpm;
    uint16_t motor2_rpm;
    uint16_t motor1_duty_permille;
    uint16_t motor2_duty_permille;
    int16_t  enc1_raw;
    int16_t  enc2_raw;
    uint16_t adc_raw;
    uint8_t  adc_ok;
    uint8_t  enc1_fault;   /* 1 = motor 1 driven but its encoder reads ~0 */
    uint8_t  enc2_fault;   /* 1 = motor 2 driven but its encoder reads ~0 */
} MotorStatus;

HAL_StatusTypeDef MotorControl_Init(void);
void MotorControl_SamplePot(void);
void MotorControl_Update(float dt_seconds);
void MotorControl_EmergencyStop(void);
void MotorControl_GetStatus(MotorStatus *status_out);

#endif /* MOTOR_CONTROL_H */
