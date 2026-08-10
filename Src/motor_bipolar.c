/**
 * @file motor_bipolar.c
 * @brief Implementación del control de motores bipolares (STM32)
 *
 * Adaptación de la versión EFM8. Se eliminan los registros PCA y se usan
 * los timers de STM32 en modo Output Compare Toggle.
 *
 * Lógica de perfiles de velocidad (trapezoidal y S‑curve) intacta.
 */

#include "motor_bipolar.h"
#include "output_control.h"   /* enter_safe_state() */
#include "main.h"            /* etiquetas de pines alternativas */


// Reloj de los timers (APB1 * 2 = 42MHz * 2 = 84MHz)
#define TIMER_CLOCK_HZ   84000000UL

// Declaraciones de los handles de los timers (definidos en main.c)
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;

// -------------------- Variables estáticas (una entrada por motor) --------------------
static volatile uint32_t step_target[3]  = {0};
static volatile uint32_t step_count[3]   = {0};
static volatile uint32_t accel_toggles[3]= {0};
static volatile uint32_t deccel_start[3] = {0};
static volatile uint16_t target_freq[3]  = {0};
static volatile uint8_t  use_scurve[3]   = {0};

// Tabla S‑curve (igual que en el original)
static const uint16_t sLUT[33] = {
     0, 3, 12, 27, 48, 75, 108, 146,
   190, 238, 290, 346, 405, 468, 533, 600,
   670, 740, 812, 885, 958,1032,1105,1178,
  1250,1320,1387,1452,1514,1572,1626,1675,1719
};

// -------------------- Funciones de ayuda --------------------
static uint16_t freq_to_ticks(uint16_t freq) {
    uint32_t ticks = TIMER_TICK_CLOCK_HZ / (2UL * freq);
    if (ticks < 1) ticks = 1;
    if (ticks > 65535) ticks = 65535;
    return (uint16_t)ticks;
}

static void apply_ticks(TIM_HandleTypeDef *htim, uint32_t channel, uint16_t ticks) {
    uint32_t cnt = __HAL_TIM_GET_COUNTER(htim);
    uint16_t ccr = (uint16_t)(cnt + ticks);   // Overflow natural
    __HAL_TIM_SET_COMPARE(htim, channel, ccr);
}

static uint16_t trapezoid_freq(uint8_t ch, uint32_t tc) {
    if (tc <= accel_toggles[ch]) {
        uint32_t f = (target_freq[ch] * tc) / (accel_toggles[ch] ? accel_toggles[ch] : 1);
        return (uint16_t)(f ? f : 1);
    }
    if (tc < deccel_start[ch]) return target_freq[ch];
    if (tc < step_target[ch]) {
        uint32_t dt = tc - deccel_start[ch];
        uint32_t f = (target_freq[ch] * (accel_toggles[ch] - dt)) / (accel_toggles[ch] ? accel_toggles[ch] : 1);
        return (uint16_t)(f ? f : 1);
    }
    return 1;
}

static uint16_t scurve_freq(uint8_t ch, uint32_t tc) {
    if (tc <= accel_toggles[ch]) {
        uint32_t idx = (tc * 32UL) / (accel_toggles[ch] ? accel_toggles[ch] : 1);
        if (idx > 32) idx = 32;
        uint32_t f = (target_freq[ch] * sLUT[idx]) / sLUT[32];
        return (uint16_t)(f ? f : 1);
    }
    if (tc < deccel_start[ch]) return target_freq[ch];
    if (tc < step_target[ch]) {
        uint32_t done = tc - deccel_start[ch];
        uint32_t idx = (done * 32UL) / (accel_toggles[ch] ? accel_toggles[ch] : 1);
        if (idx > 32) idx = 32;
        uint32_t f = (target_freq[ch] * sLUT[32 - idx]) / sLUT[32];
        return (uint16_t)(f ? f : 1);
    }
    return 1;
}

// -------------------- Inicialización --------------------
void MOTOR_BIPOLAR_init(void) {
    // Configurar pines DIR, EN, SLP como salidas y poner valores seguros
    // Motor 0
    HAL_GPIO_WritePin(M0_DIR_PORT, M0_DIR_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(M0_EN_PORT,  M0_EN_PIN,  GPIO_PIN_SET);   // EN=1 (deshabilitado)
    HAL_GPIO_WritePin(M0_SLP_PORT, M0_SLP_PIN, GPIO_PIN_SET);   // SLP=1 (despierto)
    // Motor 1
    HAL_GPIO_WritePin(M1_DIR_PORT, M1_DIR_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(M1_EN_PORT,  M1_EN_PIN,  GPIO_PIN_SET);
    HAL_GPIO_WritePin(M1_SLP_PORT, M1_SLP_PIN, GPIO_PIN_SET);
    // Motor 2
    HAL_GPIO_WritePin(M2_DIR_PORT, M2_DIR_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(M2_EN_PORT,  M2_EN_PIN,  GPIO_PIN_SET);
    HAL_GPIO_WritePin(M2_SLP_PORT, M2_SLP_PIN, GPIO_PIN_SET);

    // Parar todos los timers de motores (por si acaso)
    HAL_TIM_OC_Stop_IT(&MOTOR0_TIM, MOTOR0_CHANNEL);
    HAL_TIM_OC_Stop_IT(&MOTOR1_TIM, MOTOR1_CHANNEL);
    HAL_TIM_OC_Stop_IT(&MOTOR2_TIM, MOTOR2_CHANNEL);

    // Configurar prescaler para todos los temporizadores de motores
    __HAL_TIM_SET_PRESCALER(&MOTOR0_TIM, TIMER_PRESCALER);
    __HAL_TIM_SET_PRESCALER(&MOTOR1_TIM, TIMER_PRESCALER);
    __HAL_TIM_SET_PRESCALER(&MOTOR2_TIM, TIMER_PRESCALER);

    // Limpiar variables de estado
    for (uint8_t i = 0; i < 3; i++) {
        step_target[i] = step_count[i] = accel_toggles[i] = deccel_start[i] = target_freq[i] = use_scurve[i] = 0;
    }
}

// -------------------- Funciones de control inmediato --------------------
void MOTOR_BIPOLAR_setDir(uint8_t motor_id, bool direction) {
    if (motor_id > 2) return;
    GPIO_PinState state = direction ? GPIO_PIN_SET : GPIO_PIN_RESET;
    switch (motor_id) {
        case 0: HAL_GPIO_WritePin(M0_DIR_PORT, M0_DIR_PIN, state); break;
        case 1: HAL_GPIO_WritePin(M1_DIR_PORT, M1_DIR_PIN, state); break;
        case 2: HAL_GPIO_WritePin(M2_DIR_PORT, M2_DIR_PIN, state); break;
    }
}

void MOTOR_BIPOLAR_enable(uint8_t motor_id, bool enable) {
    if (motor_id > 2) return;
    // enable = LOW activa el driver
    GPIO_PinState state = enable ? GPIO_PIN_RESET : GPIO_PIN_SET;
    switch (motor_id) {
        case 0: HAL_GPIO_WritePin(M0_EN_PORT, M0_EN_PIN, state); break;
        case 1: HAL_GPIO_WritePin(M1_EN_PORT, M1_EN_PIN, state); break;
        case 2: HAL_GPIO_WritePin(M2_EN_PORT, M2_EN_PIN, state); break;
    }
}

void MOTOR_BIPOLAR_sleep(uint8_t motor_id, bool sleep_enable) {
    if (motor_id > 2) return;
    // sleep_enable = LOW duerme el driver
    GPIO_PinState state = sleep_enable ? GPIO_PIN_RESET : GPIO_PIN_SET;
    switch (motor_id) {
        case 0: HAL_GPIO_WritePin(M0_SLP_PORT, M0_SLP_PIN, state); break;
        case 1: HAL_GPIO_WritePin(M1_SLP_PORT, M1_SLP_PIN, state); break;
        case 2: HAL_GPIO_WritePin(M2_SLP_PORT, M2_SLP_PIN, state); break;
    }
}

// -------------------- Arranque y parada --------------------
void MOTOR_BIPOLAR_start(uint8_t motor_id, uint16_t step_freq) {
    if (motor_id > 2 || step_freq < MIN_FREQ_HZ || step_freq > MAX_FREQ_HZ) {
        enter_safe_state();
        return;
    }

    TIM_HandleTypeDef *htim;
    uint32_t channel;
    switch (motor_id) {
        case 0: htim = &MOTOR0_TIM; channel = MOTOR0_CHANNEL; break;
        case 1: htim = &MOTOR1_TIM; channel = MOTOR1_CHANNEL; break;
        case 2: htim = &MOTOR2_TIM; channel = MOTOR2_CHANNEL; break;
        default: return;
    }

    uint16_t ticks = freq_to_ticks(step_freq);
    apply_ticks(htim, channel, ticks);
    HAL_TIM_OC_Start_IT(htim, channel);
}

void MOTOR_BIPOLAR_stop(uint8_t motor_id) {
    if (motor_id > 2) return;

    TIM_HandleTypeDef *htim;
    uint32_t channel;
    switch (motor_id) {
        case 0: htim = &MOTOR0_TIM; channel = MOTOR0_CHANNEL; break;
        case 1: htim = &MOTOR1_TIM; channel = MOTOR1_CHANNEL; break;
        case 2: htim = &MOTOR2_TIM; channel = MOTOR2_CHANNEL; break;
        default: return;
    }

    HAL_TIM_OC_Stop_IT(htim, channel);

    // Deshabilitar el driver (ahorrar energía)
    MOTOR_BIPOLAR_enable(motor_id, false);

    step_target[motor_id]   = 0;
    step_count[motor_id]    = 0;
    accel_toggles[motor_id] = 0;
    deccel_start[motor_id]  = 0;
    target_freq[motor_id]   = 0;
    use_scurve[motor_id]    = 0;
}

// -------------------- Movimientos con perfil --------------------
void MOTOR_BIPOLAR_moveSteps(uint8_t motor_id, uint32_t steps, bool direction, uint16_t step_freq) {
    if (motor_id > 2 || steps == 0 || step_freq < MIN_FREQ_HZ || step_freq > MAX_FREQ_HZ) {
        enter_safe_state();
        return;
    }
    __disable_irq();
    MOTOR_BIPOLAR_setDir(motor_id, direction);
    MOTOR_BIPOLAR_sleep(motor_id, false);
    MOTOR_BIPOLAR_enable(motor_id, true);   // <--- AÑADIR ESTA LÍNEA
    use_scurve[motor_id]    = 0;
    target_freq[motor_id]   = step_freq;
    accel_toggles[motor_id] = 0;
    step_count[motor_id]    = 0;
    step_target[motor_id]   = steps * 2;   // cada paso completo son 2 toggles
    __enable_irq();
    MOTOR_BIPOLAR_start(motor_id, step_freq);
}

void MOTOR_BIPOLAR_moveAccel(uint8_t motor_id, uint32_t steps, bool direction, uint16_t step_freq, uint32_t ramp_steps) {
    if (motor_id > 2 || steps == 0 || step_freq < MIN_FREQ_HZ || step_freq > MAX_FREQ_HZ) {
        enter_safe_state();
        return;
    }
    uint32_t max_ramp = steps / 2;
    if (ramp_steps > max_ramp) ramp_steps = max_ramp;

    __disable_irq();
    MOTOR_BIPOLAR_setDir(motor_id, direction);
    MOTOR_BIPOLAR_sleep(motor_id, false);
    MOTOR_BIPOLAR_enable(motor_id, true);   // <--- AÑADIR ESTA LÍNEA
    use_scurve[motor_id]    = 0;
    target_freq[motor_id]   = step_freq;
    accel_toggles[motor_id] = ramp_steps * 2;
    step_count[motor_id]    = 0;
    step_target[motor_id]   = steps * 2;
    deccel_start[motor_id]  = step_target[motor_id] - accel_toggles[motor_id];
    __enable_irq();
    apply_ticks((motor_id==0?&MOTOR0_TIM: (motor_id==1?&MOTOR1_TIM:&MOTOR2_TIM)),
                (motor_id==0?MOTOR0_CHANNEL: (motor_id==1?MOTOR1_CHANNEL:MOTOR2_CHANNEL)),
                freq_to_ticks(1));   // arranca a frecuencia mínima
    HAL_TIM_OC_Start_IT((motor_id==0?&MOTOR0_TIM: (motor_id==1?&MOTOR1_TIM:&MOTOR2_TIM)),
                        (motor_id==0?MOTOR0_CHANNEL: (motor_id==1?MOTOR1_CHANNEL:MOTOR2_CHANNEL)));
}

void MOTOR_BIPOLAR_moveSmooth(uint8_t motor_id, uint32_t steps, bool direction, uint16_t step_freq, uint32_t ramp_steps) {
    if (motor_id > 2 || steps == 0 || step_freq < MIN_FREQ_HZ || step_freq > MAX_FREQ_HZ) {
        enter_safe_state();
        return;
    }
    uint32_t max_r = steps / 2U;
    if (ramp_steps > max_r) ramp_steps = max_r;

    __disable_irq();
    MOTOR_BIPOLAR_setDir(motor_id, direction);
    MOTOR_BIPOLAR_sleep(motor_id, false);
    MOTOR_BIPOLAR_enable(motor_id, true);   // <--- AÑADIR ESTA LÍNEA
    use_scurve[motor_id]    = 1;
    target_freq[motor_id]   = step_freq;
    accel_toggles[motor_id] = ramp_steps * 2;
    step_count[motor_id]    = 0;
    step_target[motor_id]   = steps * 2;
    deccel_start[motor_id]  = step_target[motor_id] - accel_toggles[motor_id];
    __enable_irq();
    apply_ticks((motor_id==0?&MOTOR0_TIM: (motor_id==1?&MOTOR1_TIM:&MOTOR2_TIM)),
                (motor_id==0?MOTOR0_CHANNEL: (motor_id==1?MOTOR1_CHANNEL:MOTOR2_CHANNEL)),
                freq_to_ticks(1));
    HAL_TIM_OC_Start_IT((motor_id==0?&MOTOR0_TIM: (motor_id==1?&MOTOR1_TIM:&MOTOR2_TIM)),
                        (motor_id==0?MOTOR0_CHANNEL: (motor_id==1?MOTOR1_CHANNEL:MOTOR2_CHANNEL)));
}

// -------------------- ISR común para todos los motores --------------------
void MOTOR_BIPOLAR_ISR(uint8_t motor_id) {
    if (motor_id > 2) return;

    step_count[motor_id]++;

    if (step_target[motor_id] == 0) return;
    if (step_count[motor_id] >= step_target[motor_id]) {
        MOTOR_BIPOLAR_stop(motor_id);
        return;
    }

    uint16_t freq = use_scurve[motor_id] ? scurve_freq(motor_id, step_count[motor_id])
                                         : trapezoid_freq(motor_id, step_count[motor_id]);
    uint16_t ticks = freq_to_ticks(freq);

    TIM_HandleTypeDef *htim;
    uint32_t channel;
    switch (motor_id) {
        case 0: htim = &MOTOR0_TIM; channel = MOTOR0_CHANNEL; break;
        case 1: htim = &MOTOR1_TIM; channel = MOTOR1_CHANNEL; break;
        case 2: htim = &MOTOR2_TIM; channel = MOTOR2_CHANNEL; break;
        default: return;
    }
    apply_ticks(htim, channel, ticks);
}

// -------------------- Callback HAL del Output Compare --------------------
// Este callback sobreescribe el débil de la HAL y se llama en la interrupción de cada timer.
void HAL_TIM_OC_DelayElapsedCallback(TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM2) {
        MOTOR_BIPOLAR_ISR(0);
    } else if (htim->Instance == TIM3) {
        MOTOR_BIPOLAR_ISR(1);
    } else if (htim->Instance == TIM4) {
        MOTOR_BIPOLAR_ISR(2);
    }
    // Nota: TIM5 no se procesa aquí; es para el motor unipolar.
}
