/**
 * @file system_utils.h
 * @brief Utilidades del sistema: Watchdog, heartbeat, comandos de recuperación
 */

#ifndef SYSTEM_UTILS_H
#define SYSTEM_UTILS_H

#include "app_common.h"

void feed_wdt(void);
void send_heartbeat(void);
bool is_recovery_command(uint8_t *buffer);
// No se necesitan más declaraciones aquí porque ya están en app_common.h
// Dejamos el archivo por si en el futuro añadimos algo propio.

#endif /* SYSTEM_UTILS_H */