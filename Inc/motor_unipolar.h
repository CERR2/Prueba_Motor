/**
 * @file motor_unipolar.h
 * @brief Control de motor unipolar y salidas digitales compartidas (STM32)
 *
 * Los 4 pines de fase (PD12-PD15) pueden operar como:
 * - Motor unipolar (secuencia de fases)
 * - Salidas digitales ON/OFF (modo DIGITAL)
 *
 * TIM5 se usa como base de tiempo para la secuencia de pasos.
 */

#ifndef MOTOR_UNIPOLAR_H
#define MOTOR_UNIPOLAR_H

#include "app_common.h"

// -------------------- Pines de las fases (generados por CubeMX) --------------------
#define PHASE1_GPIO_Port   UNI_PH1_GPIO_Port   // PD12
#define PHASE1_Pin         UNI_PH1_Pin
#define PHASE2_GPIO_Port   UNI_PH2_GPIO_Port   // PD13
#define PHASE2_Pin         UNI_PH2_Pin
#define PHASE3_GPIO_Port   UNI_PH3_GPIO_Port   // PD14
#define PHASE3_Pin         UNI_PH3_Pin
#define PHASE4_GPIO_Port   UNI_PH4_GPIO_Port   // PD15
#define PHASE4_Pin         UNI_PH4_Pin

// En motor_unipolar.h
#define TIMER_CLOCK_HZ       84000000UL
#define UNIPOLAR_PRESCALER   839      // Mismo prescaler que los bipolares
#define UNIPOLAR_TICK_CLOCK  (TIMER_CLOCK_HZ / (UNIPOLAR_PRESCALER + 1))  // 100 kHz

// -------------------- Modos de operación --------------------
typedef enum {
    OUTPUT_MODE_MOTOR,    // Fases controladas por el motor
    OUTPUT_MODE_DIGITAL   // Fases como salidas ON/OFF
} OutputMode;

// -------------------- Funciones públicas --------------------
void MOTOR_UNIPOLAR_init(void);
void MOTOR_UNIPOLAR_move(uint32_t steps, bool direction, uint16_t step_freq, bool half_step);
void MOTOR_UNIPOLAR_stop(void);
void MOTOR_UNIPOLAR_setMode(OutputMode mode);
OutputMode MOTOR_UNIPOLAR_getMode(void);

// Función que se ejecuta en cada interrupción de TIM5 (llamada desde HAL)
void PCA0_UNIPOLAR_ISR(void);

#endif /* MOTOR_UNIPOLAR_H */
