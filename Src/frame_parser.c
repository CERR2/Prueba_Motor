/**
 * @file frame_parser.c
 * @brief Implementación del intérprete de comandos (STM32)
 */

#include "frame_parser.h"
#include "motor_bipolar.h"
#include "motor_unipolar.h"
#include "output_control.h"
#include "opto_sensors.h"
#include "eeprom_config.h"
#include "main.h"          // para hi2c1
#include "usbd_cdc_if.h"   // para CDC_Transmit_FS (aunque usamos USB_send)

extern I2C_HandleTypeDef hi2c1;

// -------------------- Funciones auxiliares --------------------
static uint8_t calc_crc(uint8_t* d, uint8_t l) {
    uint8_t c = 0;
    for (uint8_t i = 0; i < l; i++) c ^= d[i];
    return c;
}

static uint16_t le16_to_int(uint8_t* d) {
    return (uint16_t)d[0] | ((uint16_t)d[1] << 8);
}

static uint32_t le32_to_int(uint8_t* d) {
    return (uint32_t)d[0] | ((uint32_t)d[1] << 8) |
           ((uint32_t)d[2] << 16) | ((uint32_t)d[3] << 24);
}

// Funciones auxiliares de respuesta
static void USB_send_error(uint8_t error_code) {
    uint8_t msg[] = {0x02, 'E', error_code, 0x00, 0x03};
    msg[3] = calc_crc(&msg[1], 2);
    USB_send(msg, 5);
}

static void USB_send_ack(void) {
    uint8_t msg[] = {0x02, 'K', 0x01, 0x00, 0x03};
    msg[3] = calc_crc(&msg[1], 2);
    USB_send(msg, 5);
}

static void USB_send_ack_with_data(uint8_t* data, uint8_t data_len) {
    uint8_t msg[64];
    msg[0] = 0x02;
    msg[1] = 'K';
    for (uint8_t i = 0; i < data_len; i++) {
        msg[2 + i] = data[i];
    }
    msg[2 + data_len] = calc_crc(&msg[1], 1 + data_len);
    msg[3 + data_len] = 0x03;
    USB_send(msg, 4 + data_len);
}

static void USB_send_with_crc(uint8_t* data, uint8_t data_len) {
    // data contiene solo el payload (sin STX, CRC y ETX)
    // data_len es el tamaño del payload
    uint8_t msg[64];
    msg[0] = 0x02;
    for (uint8_t i = 0; i < data_len; i++) {
        msg[1 + i] = data[i];
    }
    msg[1 + data_len] = calc_crc(data, data_len);  // CRC del payload
    msg[2 + data_len] = 0x03;
    USB_send(msg, 3 + data_len);
}

// -------------------- Función principal --------------------
void parse_frame(uint8_t* data, uint8_t len) {
    // Validación mínima
    if (len < 3 || data[0] != 0x02 || data[len - 1] != 0x03) {
        USB_send_error(0x02);
        return;
    }

    // Verificar CRC
    uint8_t crc = calc_crc(&data[1], len - 3);
    if (crc != data[len - 2]) {
        USB_send_error(0x03);
        return;
    }

    // Switch según el comando
    switch (data[1]) {

        // ---------- MOTORES BIPOLARES ----------
        case 'M': {
            if (len != 11) { USB_send_error(0x04); return; }
            uint8_t motor = data[2];
            uint32_t steps = le32_to_int(&data[3]);
            bool dir = data[7] != 0;
            uint16_t freq = le16_to_int(&data[8]);
            MOTOR_BIPOLAR_moveSteps(motor, steps, dir, freq);
            USB_send_ack();
            break;
        }
        case 'A': {
            if (len != 15) { USB_send_error(0x04); return; }
            uint8_t motor = data[2];
            uint32_t steps = le32_to_int(&data[3]);
            bool dir = data[7] != 0;
            uint16_t freq = le16_to_int(&data[8]);
            uint32_t ramp = le32_to_int(&data[10]);
            MOTOR_BIPOLAR_moveAccel(motor, steps, dir, freq, ramp);
            USB_send_ack();
            break;
        }
        case 'S': {
            if (len != 15) { USB_send_error(0x04); return; }
            uint8_t motor = data[2];
            uint32_t steps = le32_to_int(&data[3]);
            bool dir = data[7] != 0;
            uint16_t freq = le16_to_int(&data[8]);
            uint32_t ramp = le32_to_int(&data[10]);
            MOTOR_BIPOLAR_moveSmooth(motor, steps, dir, freq, ramp);
            USB_send_ack();
            break;
        }
        case 'P': {
            if (len != 4) { USB_send_error(0x04); return; }
            MOTOR_BIPOLAR_stop(data[2]);
            USB_send_ack();
            break;
        }
        case 'E': {
            if (len != 5) { USB_send_error(0x04); return; }
            MOTOR_BIPOLAR_enable(data[2], data[3] != 0);
            USB_send_ack();
            break;
        }
        case 'v': {
            if (len != 5) { USB_send_error(0x04); return; }
            MOTOR_BIPOLAR_setDir(data[2], data[3] != 0);
            USB_send_ack();
            break;
        }

        // ---------- MOTOR UNIPOLAR Y SALIDAS DIGITALES ----------
        case 'm': {
            if (len != 11) { USB_send_error(0x04); return; }
            uint32_t steps = le32_to_int(&data[2]);
            bool dir = data[6] != 0;
            uint16_t freq = le16_to_int(&data[7]);
            bool half = data[9] != 0;
            MOTOR_UNIPOLAR_move(steps, dir, freq, half);
            USB_send_ack();
            break;
        }
        case 'U': {
            if (len != 4) { USB_send_error(0x04); return; }
            OutputMode mode = (data[2] == 0) ? OUTPUT_MODE_DIGITAL : OUTPUT_MODE_MOTOR;
            MOTOR_UNIPOLAR_setMode(mode);
            USB_send_ack();
            break;
        }
        case 'O': {
            if (len != 5) { USB_send_error(0x04); return; }
            ONOFF_set(data[2], data[3] != 0);
            USB_send_ack();
            break;
        }

        // ---------- I2C MASTER ----------
        case 'I': {
            if (len < 5) { USB_send_error(0x04); return; }
            uint8_t addr = data[2];
            uint8_t dlen = data[3];
            if (len != (5 + dlen)) { USB_send_error(0x04); return; }
            if (dlen == 0) { USB_send_error(0x04); return; }
            HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(&hi2c1, addr << 1, &data[4], dlen, HAL_MAX_DELAY);
            uint8_t ack_data = (status == HAL_OK) ? 0x01 : 0x00;
            USB_send_ack_with_data(&ack_data, 1);
            break;
        }
        case 'i': {
            if (len != 5) { USB_send_error(0x04); return; }
            uint8_t addr = data[2];
            uint8_t dlen = data[3];
            if (dlen == 0 || dlen > 32) { USB_send_error(0x04); return; }
            uint8_t buf[32];
            HAL_StatusTypeDef status = HAL_I2C_Master_Receive(&hi2c1, (addr << 1) | 0x01, buf, dlen, HAL_MAX_DELAY);
            if (status == HAL_OK) {
                USB_send_ack_with_data(buf, dlen);
            } else {
                USB_send_error(0x07);
            }
            break;
        }

        // ---------- MAPEO DE SENSORES ÓPTICOS ----------
        case 0x58: {
            if (len != 7) { USB_send_error(0x04); return; }
            bool ok = false;
            if (data[4] <= 3 || data[4] == 0xFF) {
                ok = OPTO_SetMapping(data[2], data[3], data[4], data[5] != 0);
            }
            if (ok) EEPROM_writeConfig();
            uint8_t ack_data = ok ? 0x01 : 0x00;
            USB_send_ack_with_data(&ack_data, 1);
            break;
        }
        case 0x59: {
            if (len != 4) { USB_send_error(0x04); return; }
            uint8_t pin = 0, motor = 0;
            bool en = false;
            OPTO_GetMapping(data[2], &pin, &motor, &en);
            uint8_t payload[4] = {data[2], pin, motor, (uint8_t)en};
            USB_send_with_crc(payload, 4);
            break;
        }

        // ---------- COMANDOS DE SISTEMA ----------
        case 'R': {
            if (len != 3) { USB_send_error(0x04); return; }
            USB_send_ack();
            break;
        }
        case 'F': {
            if (len != 3) { USB_send_error(0x04); return; }
            Config defaultCfg;
            defaultCfg.motor_speed = 50;
            defaultCfg.output_mask = 0;
            defaultCfg.output_mode = 0;
            for (uint8_t i = 0; i < MAX_OPTO; i++) {
                defaultCfg.opto_map[i].pin_mask = 0;
                defaultCfg.opto_map[i].target_motor = 0xFF;
                defaultCfg.opto_map[i].enabled = 0;
            }
            config = defaultCfg;
            EEPROM_writeConfig();
            // Restaurar en runtime
            for (uint8_t i = 0; i < MAX_OPTO; i++) {
                if (config.opto_map[i].pin_mask) {
                    uint8_t p = 0;
                    for (; p < 6; p++) if (config.opto_map[i].pin_mask & (1u << p)) break;
                    OPTO_SetMapping(i, p, config.opto_map[i].target_motor, config.opto_map[i].enabled);
                }
            }
            MOTOR_UNIPOLAR_setMode(config.output_mode ? OUTPUT_MODE_MOTOR : OUTPUT_MODE_DIGITAL);
            USB_send_ack();  // ✅ CORREGIDO: usar función en lugar de goto
            break;
        }

        default: {
            USB_send_error(0x06);
        }
    }
}
