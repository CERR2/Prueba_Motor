/**
 * @file motor_unipolar.c
 * @brief Implementación del control de motor unipolar / salidas digitales (STM32)
 */

#include "motor_unipolar.h"
#include "output_control.h"
#include "main.h"

#define TIMER_CLOCK_HZ          84000000UL
#define UNIPOLAR_PRESCALER      839      // Divide 84 MHz / 840 = 100 kHz
#define UNIPOLAR_TICK_CLOCK     (TIMER_CLOCK_HZ / (UNIPOLAR_PRESCALER + 1))  // 100 kHz

// Declaración del handle del timer TIM5 (definido en main.c)
extern TIM_HandleTypeDef htim5;

// Variables de estado
static volatile uint8_t  unipolar_phase = 0;
static volatile uint32_t unipolar_step_count = 0;
static volatile uint32_t unipolar_step_target = 0;
static volatile bool     unipolar_half_step = false;
static volatile bool     unipolar_direction = true;
static volatile OutputMode unipolar_mode = OUTPUT_MODE_DIGITAL;

// -------------------- Funciones de ayuda --------------------
static uint16_t unipolar_freq_to_ticks(uint16_t freq) {
    uint32_t ticks = UNIPOLAR_TICK_CLOCK / freq;
    if (ticks < 1) ticks = 1;
    if (ticks > 65535) ticks = 65535;
    return (uint16_t)ticks;
}

static void apply_unipolar_freq(uint16_t freq) {
    uint16_t ticks = unipolar_freq_to_ticks(freq);
    __HAL_TIM_SET_AUTORELOAD(&htim5, ticks - 1);
    __HAL_TIM_SET_COUNTER(&htim5, 0);
}

static void set_phase(uint8_t phase) {
    // Apagar todas
    HAL_GPIO_WritePin(PHASE1_GPIO_Port, PHASE1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE2_GPIO_Port, PHASE2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE3_GPIO_Port, PHASE3_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE4_GPIO_Port, PHASE4_Pin, GPIO_PIN_RESET);

    switch (phase) {
        case 0: HAL_GPIO_WritePin(PHASE1_GPIO_Port, PHASE1_Pin, GPIO_PIN_SET); break;
        case 1: HAL_GPIO_WritePin(PHASE1_GPIO_Port, PHASE1_Pin, GPIO_PIN_SET);
                HAL_GPIO_WritePin(PHASE2_GPIO_Port, PHASE2_Pin, GPIO_PIN_SET); break;
        case 2: HAL_GPIO_WritePin(PHASE2_GPIO_Port, PHASE2_Pin, GPIO_PIN_SET); break;
        case 3: HAL_GPIO_WritePin(PHASE2_GPIO_Port, PHASE2_Pin, GPIO_PIN_SET);
                HAL_GPIO_WritePin(PHASE3_GPIO_Port, PHASE3_Pin, GPIO_PIN_SET); break;
        case 4: HAL_GPIO_WritePin(PHASE3_GPIO_Port, PHASE3_Pin, GPIO_PIN_SET); break;
        case 5: HAL_GPIO_WritePin(PHASE3_GPIO_Port, PHASE3_Pin, GPIO_PIN_SET);
                HAL_GPIO_WritePin(PHASE4_GPIO_Port, PHASE4_Pin, GPIO_PIN_SET); break;
        case 6: HAL_GPIO_WritePin(PHASE4_GPIO_Port, PHASE4_Pin, GPIO_PIN_SET); break;
        case 7: HAL_GPIO_WritePin(PHASE4_GPIO_Port, PHASE4_Pin, GPIO_PIN_SET);
                HAL_GPIO_WritePin(PHASE1_GPIO_Port, PHASE1_Pin, GPIO_PIN_SET); break;
    }
}

// -------------------- Funciones públicas --------------------
void MOTOR_UNIPOLAR_init(void) {
    // Apagar todas las fases
    HAL_GPIO_WritePin(PHASE1_GPIO_Port, PHASE1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE2_GPIO_Port, PHASE2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE3_GPIO_Port, PHASE3_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE4_GPIO_Port, PHASE4_Pin, GPIO_PIN_RESET);

    unipolar_phase = 0;
    unipolar_step_target = 0;
    unipolar_step_count = 0;
    unipolar_mode = OUTPUT_MODE_DIGITAL;

    // ✅ Configurar prescaler para TIM5
    __HAL_TIM_SET_PRESCALER(&htim5, UNIPOLAR_PRESCALER);

    HAL_TIM_Base_Stop_IT(&htim5);
}

void MOTOR_UNIPOLAR_move(uint32_t steps, bool direction, uint16_t step_freq, bool half_step) {
    if (steps == 0 || step_freq < 1 || step_freq > 1000) {
        enter_safe_state();
        return;
    }

    __disable_irq();
    unipolar_direction = direction;
    unipolar_half_step = half_step;
    unipolar_step_count = 0;
    unipolar_step_target = steps * (half_step ? 2 : 1);  // ✅ Sin duplicar frecuencia
    apply_unipolar_freq(step_freq);  // ✅ Usar step_freq directamente
    __enable_irq();

    MOTOR_UNIPOLAR_setMode(OUTPUT_MODE_MOTOR);
    HAL_TIM_Base_Start_IT(&htim5);
}

void MOTOR_UNIPOLAR_stop(void) {
    HAL_TIM_Base_Stop_IT(&htim5);
    HAL_GPIO_WritePin(PHASE1_GPIO_Port, PHASE1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE2_GPIO_Port, PHASE2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE3_GPIO_Port, PHASE3_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PHASE4_GPIO_Port, PHASE4_Pin, GPIO_PIN_RESET);
    unipolar_step_target = 0;
    unipolar_step_count = 0;
}

void MOTOR_UNIPOLAR_setMode(OutputMode mode) {
    __disable_irq();
    if (mode == OUTPUT_MODE_MOTOR) {
        unipolar_mode = OUTPUT_MODE_MOTOR;
    } else {
        unipolar_mode = OUTPUT_MODE_DIGITAL;
        MOTOR_UNIPOLAR_stop();
    }
    __enable_irq();
}

OutputMode MOTOR_UNIPOLAR_getMode(void) {
    return unipolar_mode;
}

// -------------------- ISR del timer --------------------
void PCA0_UNIPOLAR_ISR(void) {
    if (unipolar_mode != OUTPUT_MODE_MOTOR) return;
    if (unipolar_step_count >= unipolar_step_target) {
        MOTOR_UNIPOLAR_stop();
        return;
    }

    if (unipolar_direction) {
        unipolar_phase = (unipolar_half_step) ? (unipolar_phase + 1) % 8 : (unipolar_phase + 1) % 4;
    } else {
        unipolar_phase = (unipolar_half_step) ? (unipolar_phase + 7) % 8 : (unipolar_phase + 3) % 4;
    }

    set_phase(unipolar_phase);
    unipolar_step_count++;
}

// -------------------- Callback HAL para TIM5 --------------------
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM5) {
        PCA0_UNIPOLAR_ISR();
    }
}
