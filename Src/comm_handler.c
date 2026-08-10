/**
 * @file comm_handler.c
 * @brief Implementación del gestor de comunicaciones unificado
 */

#include "comm_handler.h"
#include "main.h"          // hi2c1
#include "usbd_cdc_if.h"   // para CDC_Receive_FS
#include "stdbool.h"
#include <string.h>        // ✅ AÑADIDO para memset()

// Buffer común de recepción (definición real)
volatile uint8_t  usb_rx_buffer[64];
volatile uint16_t usb_rx_length = 0;
volatile bool     usb_data_ready = false;
// Variable para contar cuántas veces se ha llamado al callback sin encontrar ETX
static uint8_t incomplete_frame_count = 0;

extern I2C_HandleTypeDef hi2c1;

// Buffer interno para I2C (se copia al buffer común)
static uint8_t i2c_rx_buffer[64];

// -------------------- Inicialización --------------------
void COMM_Init(void) {
    // Limpiar buffer I2C antes de iniciar la recepción
    memset((void*)i2c_rx_buffer, 0, sizeof(i2c_rx_buffer));  // ✅ AÑADIDO

    // Iniciar recepción I2C en modo esclavo
    HAL_I2C_Slave_Receive_IT(&hi2c1, i2c_rx_buffer, 64);
}

// -------------------- Notificación de datos recibidos --------------------
void COMM_DataReceived(uint8_t* buffer, uint16_t length) {
    // ✅ Validar que length no sea 0
    if (length == 0) return;

    // ✅ Validar que length no exceda el buffer
    if (length > 64) length = 64;

    // Copiar al buffer global (protegido por desactivación de interrupciones)
    __disable_irq();
    for (uint16_t i = 0; i < length; i++) {
        usb_rx_buffer[i] = buffer[i];
    }
    usb_rx_length = length;
    usb_data_ready = true;
    __enable_irq();
}

// -------------------- Callback de recepción I2C (esclavo) --------------------
// Esta función se llama desde la interrupción HAL cuando se recibe un paquete.
// Debe estar declarada en stm32f4xx_it.c o aquí mismo.
void HAL_I2C_SlaveRxCpltCallback(I2C_HandleTypeDef *hi2c) {
    if (hi2c->Instance == I2C1) {
        uint16_t len = hi2c->XferSize - hi2c->XferCount;

        if (len > 0 && len <= 64) {
            // Buscar ETX SOLO en los bytes recibidos
            uint16_t frame_len = 0;
            for (uint16_t i = 0; i < len; i++) {
                if (i2c_rx_buffer[i] == 0x03) {
                    frame_len = i + 1;
                    break;
                }
            }

            if (frame_len > 0) {
                COMM_DataReceived(i2c_rx_buffer, frame_len);
                incomplete_frame_count = 0;  // ✅ Resetear contador
            } else {
                // ✅ Si no se encuentra ETX, es una trama incompleta
                incomplete_frame_count++;
                if (incomplete_frame_count >= 3) {
                    // Después de 3 tramas incompletas, descartar el buffer
                    memset((void*)i2c_rx_buffer, 0, sizeof(i2c_rx_buffer));
                    incomplete_frame_count = 0;
                }
            }
        }

        // Limpiar el buffer después de procesar
        memset((void*)i2c_rx_buffer, 0, sizeof(i2c_rx_buffer));

        // Reiniciar recepción
        HAL_I2C_Slave_Receive_IT(hi2c, i2c_rx_buffer, 64);
    }
}
