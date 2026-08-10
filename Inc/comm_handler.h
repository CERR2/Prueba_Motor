/**
 * @file comm_handler.h
 * @brief Unifica la recepción de comandos por USB e I2C (esclavo)
 */

#ifndef COMM_HANDLER_H
#define COMM_HANDLER_H

#include "app_common.h"

// Dirección I2C esclava (configurable, por ejemplo 0x30)
#define I2C_SLAVE_ADDR  0x30

// Inicializa el handler (arranca la recepción I2C esclava)
void COMM_Init(void);

// Función que deben llamar los callbacks de USB e I2C para notificar que hay datos
void COMM_DataReceived(uint8_t* buffer, uint16_t length);

#endif /* COMM_HANDLER_H */