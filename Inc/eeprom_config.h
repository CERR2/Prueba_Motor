/**
 * @file eeprom_config.h
 * @brief Configuración persistente en Flash interna (STM32)
 */

#ifndef EEPROM_CONFIG_H
#define EEPROM_CONFIG_H

#include "app_common.h"
#include "opto_sensors.h"

// Dirección del sector elegido (sector 11, 128KB, en dispositivos de 2MB)
// Ajusta según tu dispositivo. Para STM32F439ZI de 2MB: sector 11 empieza en 0x081E0000
#define FLASH_CONFIG_ADDR   0x080E0000UL   // Inicio del Sector 11 (2MB Flash)
#define FLASH_CONFIG_SIZE   sizeof(Config)   // 21 bytes (o el que sea)

typedef struct {
    uint8_t motor_speed;
    uint8_t output_mask;
    uint8_t output_mode;
    OptoMapEntry opto_map[MAX_OPTO];
} Config;

extern Config config;

void EEPROM_init(void);
void EEPROM_writeConfig(void);

#endif /* EEPROM_CONFIG_H */
