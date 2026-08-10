/**
 * @file output_control.h
 * @brief Control de salidas digitales y entrada al estado seguro (STM32)
 */

#ifndef OUTPUT_CONTROL_H
#define OUTPUT_CONTROL_H

#include "app_common.h"

// Inicializa el módulo (pone modo digital y apaga salidas)
void OUTPUT_CONTROL_init(void);

// Alias para compatibilidad con el nombre original EFM8
#define ONOFF_init()  OUTPUT_CONTROL_init()

// Controla una salida ON/OFF (solo en modo digital)
void ONOFF_set(uint8_t channel, bool state);

// Entra en estado seguro: para todos los motores, apaga salidas y notifica al host
void enter_safe_state(void);

#endif /* OUTPUT_CONTROL_H */