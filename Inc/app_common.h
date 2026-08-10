/**
 * @file app_common.h
 * @brief Definiciones y variables globales del sistema de control de motores (STM32)
 */

#ifndef APP_COMMON_H
#define APP_COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include "usbd_cdc_if.h"   // Para CDC_Transmit_FS (USB)

// -------------------- Estados del sistema --------------------
typedef enum {
    STATE_NORMAL,
    STATE_SAFE,
    STATE_RECOVERY
} SystemState;

// -------------------- Variables globales --------------------
extern volatile SystemState system_state;
extern volatile uint8_t  usb_rx_buffer[64];   // Buffer de recepción unificado
extern volatile uint16_t usb_rx_length;       // Longitud de la trama recibida
extern volatile bool     usb_data_ready;      // Bandera: nueva trama disponible

// -------------------- Macros de conveniencia --------------------
#define USB_send(buf, len)  CDC_Transmit_FS((uint8_t*)(buf), (uint16_t)(len))

// -------------------- Prototipos comunes --------------------
void feed_wdt(void);
void send_heartbeat(void);
bool is_recovery_command(uint8_t *buffer);

#endif /* APP_COMMON_H */