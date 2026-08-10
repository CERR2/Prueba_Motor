/**
 * @file eeprom_config.c
 * @brief Implementación de la persistencia en Flash (STM32)
 */

#include "eeprom_config.h"
#include "motor_unipolar.h"
#include "opto_sensors.h"
#include "stm32f4xx_hal_flash.h"
#include "stm32f4xx_hal_flash_ex.h"

Config config;

// -------------------- Lectura de Flash (directa) --------------------
static uint8_t r_flash(uint32_t addr) {
    return *(uint8_t*)addr;
}

// -------------------- Escritura de un byte (requiere sector borrado previamente) --------------------
static void w_flash(uint32_t addr, uint8_t value) {
    HAL_FLASH_Unlock();
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_BYTE, addr, value);
    HAL_FLASH_Lock();
}

// -------------------- Borrado del sector --------------------
static void erase_flash_page(uint32_t addr) {
    // Alinear a inicio de sector (para sector 11)
    // La función FLASH_Erase_Sector recibe el número de sector.
    // Asumimos sector 11 (128KB).
    HAL_FLASH_Unlock();
    FLASH_EraseInitTypeDef erase = {
        .TypeErase = FLASH_TYPEERASE_SECTORS,
        .Sector = FLASH_SECTOR_11,
        .NbSectors = 1,
        .VoltageRange = VOLTAGE_RANGE_3
    };
    uint32_t sectorError;
    HAL_FLASHEx_Erase(&erase, &sectorError);
    HAL_FLASH_Lock();
}

// -------------------- Inicialización --------------------
void EEPROM_init(void) {
    Config c1, c2;
    uint32_t base1 = FLASH_CONFIG_ADDR;
    uint32_t base2 = FLASH_CONFIG_ADDR + FLASH_CONFIG_SIZE;

    for (uint8_t i = 0; i < sizeof(Config); i++) {
        ((uint8_t*)&c1)[i] = r_flash(base1 + i);
        ((uint8_t*)&c2)[i] = r_flash(base2 + i);
    }

    // Verificar si ambas copias coinciden
    uint8_t match = 1;
    for (uint8_t i = 0; i < sizeof(Config); i++) {
        if (((uint8_t*)&c1)[i] != ((uint8_t*)&c2)[i]) {
            match = 0;
            break;
        }
    }

    if (match) {
        config = c1;
    } else {
        // Valores por defecto
        config.motor_speed = 50;
        config.output_mask = 0;
        config.output_mode = 0;
        for (uint8_t i = 0; i < MAX_OPTO; i++) {
            config.opto_map[i].pin_mask = 0;
            config.opto_map[i].target_motor = 0xFF;
            config.opto_map[i].enabled = 0;
        }
        EEPROM_writeConfig();  // guardar defaults
    }

    // Validar rango
    if (config.motor_speed > 100) {
        config.motor_speed = 50;
        EEPROM_writeConfig();
    }

    // Aplicar modo al unipolar
    MOTOR_UNIPOLAR_setMode(config.output_mode ? OUTPUT_MODE_MOTOR : OUTPUT_MODE_DIGITAL);

    // Restaurar mapeo de sensores
    for (uint8_t i = 0; i < MAX_OPTO; i++) {
        if (config.opto_map[i].pin_mask) {
            uint8_t p = 0;
            for (; p < 6; p++) if (config.opto_map[i].pin_mask & (1u << p)) break;
            OPTO_SetMapping(i, p, config.opto_map[i].target_motor, config.opto_map[i].enabled);
        }
    }
}

// -------------------- Escritura de la configuración --------------------
void EEPROM_writeConfig(void) {
    // Actualizar campos dinámicos
    config.output_mode = (MOTOR_UNIPOLAR_getMode() == OUTPUT_MODE_MOTOR) ? 1 : 0;
    for (uint8_t i = 0; i < MAX_OPTO; i++) {
        config.opto_map[i] = opto_map[i];
    }

    uint32_t base1 = FLASH_CONFIG_ADDR;
    uint32_t base2 = FLASH_CONFIG_ADDR + FLASH_CONFIG_SIZE;

    // Borrar sector que contiene ambas copias
    erase_flash_page(base1);

    // Escribir copia 1
    for (uint8_t i = 0; i < sizeof(Config); i++) {
        w_flash(base1 + i, ((uint8_t*)&config)[i]);
    }
    // Escribir copia 2
    for (uint8_t i = 0; i < sizeof(Config); i++) {
        w_flash(base2 + i, ((uint8_t*)&config)[i]);
    }
}
