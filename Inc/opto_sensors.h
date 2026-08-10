/**
 * @file opto_sensors.h
 * @brief Gestión de hasta 6 sensores ópticos con mapeo configurable (STM32)
 *
 * Cada sensor (PE0..PE5) se puede asignar a:
 * - Motor bipolar 0, 1, 2 (ID 0,1,2)
 * - Motor unipolar (ID 3)
 * - Parada global (ID 0xFF)
 *
 * La detección se hace por polling con debounce (3 muestras estables).
 */

#ifndef OPTO_SENSORS_H
#define OPTO_SENSORS_H

#include "app_common.h"

#define MAX_OPTO  6   // Número de sensores

// Estructura de mapeo (se guarda en EEPROM/Flash)
typedef struct {
    uint8_t pin_mask;       // (1<<pin) para PE0..PE5
    uint8_t target_motor;   // 0,1,2,3 o 0xFF (global stop)
    uint8_t enabled;        // 1 = activo, 0 = deshabilitado
} OptoMapEntry;

// Array global de mapeo (definido en opto_sensors.c)
extern OptoMapEntry opto_map[MAX_OPTO];

// Funciones
void OPTO_init(void);
void OPTO_Poll(void);
bool OPTO_SetMapping(uint8_t idx, uint8_t pin, uint8_t motor, bool en);
void OPTO_GetMapping(uint8_t idx, uint8_t* pin, uint8_t* motor, bool* en);

#endif /* OPTO_SENSORS_H */