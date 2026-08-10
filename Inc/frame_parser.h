/**
 * @file frame_parser.h
 * @brief Intérprete de tramas USB/I2C (STM32)
 *
 * Formato de trama: STX(0x02) + CMD + DATOS + CRC(XOR) + ETX(0x03)
 */

#ifndef FRAME_PARSER_H
#define FRAME_PARSER_H

#include "app_common.h"

void parse_frame(uint8_t* data, uint8_t length);

#endif /* FRAME_PARSER_H */