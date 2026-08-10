/**
 * @file motor_bipolar.h
 * @brief Control de 3 motores paso a paso bipolares con drivers STEP/DIR (STM32)
 *
 * Adaptación del firmware original EFM8UB20 a STM32F439 (NUCLEO-F439ZI).
 * Se utilizan los timers TIM2, TIM3 y TIM4 en modo Output Compare toggle
 * para generar los pulsos de paso.
 */

#ifndef MOTOR_BIPOLAR_H
#define MOTOR_BIPOLAR_H

#include "app_common.h"

// -------------------- Parámetros de los motores --------------------
#define MIN_FREQ_HZ   31U
#define MAX_FREQ_HZ   20000U

#define TIMER_CLOCK_HZ       84000000UL
#define TIMER_PRESCALER      839      // Divide 84 MHz / 840 = 100 kHz
#define TIMER_TICK_CLOCK_HZ  (TIMER_CLOCK_HZ / (TIMER_PRESCALER + 1))  // 100 kHz

// -------------------- Asignación de pines (generada por CubeMX) --------------------
// Motor 0: STEP=PA0, DIR=PC0, EN=PC1, SLP=PC2
#define M0_STEP_PORT    GPIOA
#define M0_STEP_PIN     GPIO_PIN_0
#define M0_DIR_PORT     GPIOC
#define M0_DIR_PIN      GPIO_PIN_0
#define M0_EN_PORT      GPIOC
#define M0_EN_PIN       GPIO_PIN_1
#define M0_SLP_PORT     GPIOC
#define M0_SLP_PIN      GPIO_PIN_2

// Motor 1: STEP=PB4, DIR=PC3, EN=PC4, SLP=PC5
#define M1_STEP_PORT    GPIOB
#define M1_STEP_PIN     GPIO_PIN_4
#define M1_DIR_PORT     GPIOC
#define M1_DIR_PIN      GPIO_PIN_3
#define M1_EN_PORT      GPIOC
#define M1_EN_PIN       GPIO_PIN_4
#define M1_SLP_PORT     GPIOC
#define M1_SLP_PIN      GPIO_PIN_5

// Motor 2: STEP=PB6, DIR=PC6, EN=PC7, SLP=PC8
#define M2_STEP_PORT    GPIOB
#define M2_STEP_PIN     GPIO_PIN_6
#define M2_DIR_PORT     GPIOC
#define M2_DIR_PIN      GPIO_PIN_6
#define M2_EN_PORT      GPIOC
#define M2_EN_PIN       GPIO_PIN_7
#define M2_SLP_PORT     GPIOC
#define M2_SLP_PIN      GPIO_PIN_8

// -------------------- Timers asignados a cada motor --------------------
#define MOTOR0_TIM      htim2
#define MOTOR0_CHANNEL  TIM_CHANNEL_1
#define MOTOR1_TIM      htim3
#define MOTOR1_CHANNEL  TIM_CHANNEL_1
#define MOTOR2_TIM      htim4
#define MOTOR2_CHANNEL  TIM_CHANNEL_1

// -------------------- Prototipos de funciones --------------------
void MOTOR_BIPOLAR_init(void);
void MOTOR_BIPOLAR_setDir(uint8_t motor_id, bool direction);
void MOTOR_BIPOLAR_enable(uint8_t motor_id, bool enable);
void MOTOR_BIPOLAR_sleep(uint8_t motor_id, bool sleep_enable);
void MOTOR_BIPOLAR_start(uint8_t motor_id, uint16_t step_freq);
void MOTOR_BIPOLAR_stop(uint8_t motor_id);
void MOTOR_BIPOLAR_moveSteps(uint8_t motor_id, uint32_t steps, bool direction, uint16_t step_freq);
void MOTOR_BIPOLAR_moveAccel(uint8_t motor_id, uint32_t steps, bool direction, uint16_t step_freq, uint32_t ramp_steps);
void MOTOR_BIPOLAR_moveSmooth(uint8_t motor_id, uint32_t steps, bool direction, uint16_t step_freq, uint32_t ramp_steps);

// ISR de los motores bipolares (llamada desde HAL_TIM_OC_DelayElapsedCallback)
void MOTOR_BIPOLAR_ISR(uint8_t motor_id);

#endif /* MOTOR_BIPOLAR_H */
