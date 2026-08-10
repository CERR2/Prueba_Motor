/**
 * @file opto_sensors.c
 * @brief Implementación del polling y mapeo de sensores ópticos (STM32)
 *
 * Los pines PE0..PE5 se leen mediante HAL_GPIO_ReadPin().
 * El debounce se hace con un contador de 3 muestras estables.
 */

#include "opto_sensors.h"
#include "motor_bipolar.h"    // MOTOR_BIPOLAR_stop()
#include "motor_unipolar.h"   // MOTOR_UNIPOLAR_stop()
#include "output_control.h"   // enter_safe_state()
#include "main.h"             // Etiquetas de pines (OPTO0_Pin, OPTO0_GPIO_Port, etc.)
#include <string.h>

// Mapeo global (definición)
OptoMapEntry opto_map[MAX_OPTO] = {0};

// Variables de debounce
static uint8_t last_state[MAX_OPTO] = {0};
static uint8_t debounce_cnt[MAX_OPTO] = {0};
static bool action_executed[MAX_OPTO] = {false};  // ✅ NUEVO: flag de acción ejecutada

#define DEBOUNCE_TICKS  3   // 3 lecturas estables para confirmar

// Arreglo con los puertos y pines de cada sensor (definidos en main.h)
// NOTA: CubeMX genera macros OPTOx_Pin y OPTOx_GPIO_Port.
// Los nombres pueden ser OPTO0_Pin, OPTO1_Pin, etc.
// Asegúrate de que coinciden con los asignados en CubeMX.
static const GPIO_TypeDef* opto_ports[MAX_OPTO] = {
    OPTO0_GPIO_Port, OPTO1_GPIO_Port, OPTO2_GPIO_Port,
    OPTO3_GPIO_Port, OPTO4_GPIO_Port, OPTO5_GPIO_Port
};
static const uint16_t opto_pins[MAX_OPTO] = {
    OPTO0_Pin, OPTO1_Pin, OPTO2_Pin,
    OPTO3_Pin, OPTO4_Pin, OPTO5_Pin
};

// -------------------- Inicialización --------------------
void OPTO_init(void) {
    // Limpiar mapeo y estados de debounce
    for (uint8_t i = 0; i < MAX_OPTO; i++) {
        opto_map[i].pin_mask = 0;
        opto_map[i].target_motor = 0xFF;   // por defecto, global stop
        opto_map[i].enabled = 0;
        last_state[i] = 0;
        debounce_cnt[i] = 0;
        action_executed[i] = false;  // ✅ AÑADIDO: resetear flag
    }
    // Los pines ya están configurados por CubeMX como entradas con pull-up.
}

// -------------------- Polling principal (llamar periódicamente) --------------------
void OPTO_Poll(void) {
    for (uint8_t i = 0; i < MAX_OPTO; i++) {
        if (!opto_map[i].enabled || opto_map[i].pin_mask == 0) {
            continue;
        }

        // Leer el pin (activo en LOW)
        GPIO_PinState raw = HAL_GPIO_ReadPin((GPIO_TypeDef*)opto_ports[i], opto_pins[i]);
        bool active = (raw == GPIO_PIN_RESET);

        // Lógica de debounce
        if (active == last_state[i]) {
            if (debounce_cnt[i] < DEBOUNCE_TICKS) {
                debounce_cnt[i]++;
            }
        } else {
            debounce_cnt[i] = 0;
            last_state[i] = active;
            action_executed[i] = false;  // ✅ Resetear flag cuando cambia el estado
        }

        // Si el estado está estable, activo y no se ha ejecutado la acción
        if (debounce_cnt[i] >= DEBOUNCE_TICKS && active && !action_executed[i]) {
            // ✅ AÑADIR: Marcar que ya ejecutamos la acción
            action_executed[i] = true;

            // Ejecutar la acción correspondiente
            uint8_t tgt = opto_map[i].target_motor;
            if (tgt <= 2) {
                MOTOR_BIPOLAR_stop(tgt);
            } else if (tgt == 3) {
                MOTOR_UNIPOLAR_stop();
            } else if (tgt == 0xFF) {
                enter_safe_state();
            }

            // NO reiniciamos debounce_cnt aquí, lo dejamos en 3 para que se mantenga estable
            // Solo se reiniciará cuando el sensor se desactive (cambio de estado)
        }
    }
}

// -------------------- Configuración del mapeo --------------------
bool OPTO_SetMapping(uint8_t idx, uint8_t pin, uint8_t motor, bool en) {
    // Validaciones
    if (idx >= MAX_OPTO) return false;
    if (pin > 5) return false;
    if (motor > 3 && motor != 0xFF) return false;   // solo 0-3 o 0xFF

    // Límite de 2 sensores por motor (excepto 0xFF que es global)
    uint8_t count = 0;
    for (uint8_t j = 0; j < MAX_OPTO; j++) {
        if (j != idx && opto_map[j].enabled && opto_map[j].target_motor == motor) {
            count++;
        }
    }
    if (en && motor != 0xFF && count >= 2) {
        return false;   // ya hay 2 sensores asignados a ese motor
    }

    // Aplicar mapeo
    opto_map[idx].pin_mask = (1u << pin);
    opto_map[idx].target_motor = motor;
    opto_map[idx].enabled = en ? 1 : 0;

    // Resetear debounce
    debounce_cnt[idx] = 0;
    last_state[idx] = 0;
    action_executed[idx] = false;  // ✅ AÑADIDO: resetear flag

    return true;
}

void OPTO_GetMapping(uint8_t idx, uint8_t* pin, uint8_t* motor, bool* en) {
    if (idx >= MAX_OPTO) return;

    if (pin) {
        // Devolver el número de pin (0-5) a partir de la máscara
        *pin = 0;
        for (uint8_t p = 0; p < 6; p++) {
            if (opto_map[idx].pin_mask & (1u << p)) {
                *pin = p;
                break;
            }
        }
    }
    if (motor) *motor = opto_map[idx].target_motor;
    if (en) *en = (opto_map[idx].enabled != 0);
}
