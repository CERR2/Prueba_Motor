/**
 * @file output_control.c
 * @brief Implementación de las salidas digitales y el estado seguro (STM32)
 *
 * Adaptación del EFM8:
 * - Los pines P0.6, P0.7, P1.0, P1.1 ahora son PD12, PD13, PD14, PD15.
 * - Usa directamente la HAL para GPIO y los módulos de motor (bipolar, unipolar).
 */

#include "output_control.h"
#include "motor_bipolar.h"   /* MOTOR_BIPOLAR_stop */
#include "motor_unipolar.h"  /* MOTOR_UNIPOLAR_stop, MOTOR_UNIPOLAR_setMode, OUTPUT_MODE_... */
#include "main.h"            /* Etiquetas de pines: UNI_PH1_Pin, UNI_PH1_GPIO_Port, etc. */

/**
 * @brief Inicializa el modo digital y apaga todas las salidas ON/OFF
 */
void OUTPUT_CONTROL_init(void)
{
    // Forzar modo digital (el unipolar no usará los pines como fases)
    MOTOR_UNIPOLAR_setMode(OUTPUT_MODE_DIGITAL);

    // Apagar todas las salidas (fases)
    HAL_GPIO_WritePin(UNI_PH1_GPIO_Port, UNI_PH1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(UNI_PH2_GPIO_Port, UNI_PH2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(UNI_PH3_GPIO_Port, UNI_PH3_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(UNI_PH4_GPIO_Port, UNI_PH4_Pin, GPIO_PIN_RESET);
}

/**
 * @brief Activa/desactiva una salida digital
 * @param channel 0..3 (corresponde a PD12, PD13, PD14, PD15)
 * @param state   true = HIGH, false = LOW
 */
void ONOFF_set(uint8_t channel, bool state)
{
    // Solo actúa en modo digital
    if (MOTOR_UNIPOLAR_getMode() != OUTPUT_MODE_DIGITAL)
        return;

    GPIO_TypeDef *port;
    uint16_t pin;

    switch (channel) {
        case 0: port = UNI_PH1_GPIO_Port; pin = UNI_PH1_Pin; break;
        case 1: port = UNI_PH2_GPIO_Port; pin = UNI_PH2_Pin; break;
        case 2: port = UNI_PH3_GPIO_Port; pin = UNI_PH3_Pin; break;
        case 3: port = UNI_PH4_GPIO_Port; pin = UNI_PH4_Pin; break;
        default: return;
    }

    HAL_GPIO_WritePin(port, pin, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief Entra en estado seguro: detiene todos los motores y apaga las salidas
 */
void enter_safe_state(void)
{
    // Detener motores bipolares
    MOTOR_BIPOLAR_stop(0);
    MOTOR_BIPOLAR_stop(1);
    MOTOR_BIPOLAR_stop(2);

    // Deshabilitar drivers bipolares (ahorrar energía)
    MOTOR_BIPOLAR_enable(0, false);
    MOTOR_BIPOLAR_enable(1, false);
    MOTOR_BIPOLAR_enable(2, false);

    // Detener motor unipolar
    MOTOR_UNIPOLAR_stop();

    // Apagar todas las salidas ON/OFF
    HAL_GPIO_WritePin(UNI_PH1_GPIO_Port, UNI_PH1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(UNI_PH2_GPIO_Port, UNI_PH2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(UNI_PH3_GPIO_Port, UNI_PH3_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(UNI_PH4_GPIO_Port, UNI_PH4_Pin, GPIO_PIN_RESET);

    // Enviar mensaje de error al host
    uint8_t error_msg[] = { 0x02, 'E', 0x01, 0x00, 0x03 };
    error_msg[3] = error_msg[1] ^ error_msg[2];   // CRC
    USB_send(error_msg, 5);

    // Cambiar el estado global
    system_state = STATE_SAFE;
}
