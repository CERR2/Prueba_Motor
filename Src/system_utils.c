/**
 * @file system_utils.c
 * @brief Implementación de las funciones de sistema: WDT, heartbeat, recovery
 */

#include "system_utils.h"
#include "main.h"
#include "usbd_cdc_if.h"     // Para CDC_Transmit_FS (ya incluido en app_common, pero lo ponemos por claridad)

// Variable global del sistema (definición real)
volatile SystemState system_state = STATE_NORMAL;
extern IWDG_HandleTypeDef hiwdg;

/**
 * @brief Alimenta el Watchdog independiente (IWDG)
 * @note  Se debe llamar periódicamente (cada 500 ms)
 */
void feed_wdt(void)
{
    HAL_IWDG_Refresh(&hiwdg);
}

/**
 * @brief Envía un heartbeat cada 5 segundos (trama con CRC)
 *        STX + 'H' + system_state + CRC + ETX
 */
void send_heartbeat(void)
{
    static uint32_t last_heartbeat = 0;
    uint32_t now = HAL_GetTick();

    if ((now - last_heartbeat) >= 5000) {
        uint8_t heartbeat[] = { 0x02, 'H', (uint8_t)system_state, 0x00, 0x03 };
        heartbeat[3] = heartbeat[1] ^ heartbeat[2];  // CRC = 'H' ^ state
        USB_send(heartbeat, 5);
        last_heartbeat = now;
    }
}

/**
 * @brief Verifica si la trama recibida es un comando de recuperación 'R'
 * @param buffer Trama completa
 * @return true si es 'R' válido, false en caso contrario
 */
bool is_recovery_command(uint8_t *buffer)
{
    // Formato de trama mínima: STX + 'R' + CRC + ETX (4 bytes)
    if (buffer[0] == 0x02 && buffer[1] == 'R' && buffer[3] == 0x03) {
        uint8_t crc = buffer[1];          // CRC esperado: 0x52
        if (buffer[2] == crc) {
            return true;
        }
    }
    return false;
}
