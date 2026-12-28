#include "modbus_als.h"
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/usart.h>
#include <FreeRTOS.h>
#include <task.h>

/* Пины RS-485 на USART1 */
#define RS485_PORT      GPIOA
#define RS485_TX_PIN    GPIO9
#define RS485_RX_PIN    GPIO10
#define RS485_DE_PIN    GPIO8   /* Подключить к DE и /RE микросхемы MAX485 */

#define MODBUS_BAUDRATE 9600
#define FUNC_READ_HOLD  0x03

#define REG_ALS_LUX     0x0002  /* Регистры освещенности (0x0002 High, 0x0003 Low) */
#define REG_TH_START    0x0000  /* RS-WS-N01-8-T: 0x0000 = Влажность (*10), 0x0001 = Температура (*10) */

#define ALS_TX_TICKS    3       /* Задержка отпускания DE/RE для Ambient Light Sensor */
#define TH_TX_TICKS     4       /* Задержка отпускания DE/RE для RS-WS-N01-8-T */

static inline void rs485_set_tx(void)
{
    gpio_set(RS485_PORT, RS485_DE_PIN);
}

static inline void rs485_set_rx(void)
{
    gpio_clear(RS485_PORT, RS485_DE_PIN);
}

static uint16_t modbus_crc16(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t pos = 0; pos < len; pos++) {
        crc ^= (uint16_t)buf[pos];
        for (int i = 0; i < 8; i++) {
            if (crc & 0x0001) {
                crc >>= 1;
                crc ^= 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

void modbus_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_USART1);

    gpio_set_mode(RS485_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL, RS485_TX_PIN);
    gpio_set_mode(RS485_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOAT, RS485_RX_PIN);
    gpio_set_mode(RS485_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, RS485_DE_PIN);

    rs485_set_rx();

    usart_set_baudrate(USART1, MODBUS_BAUDRATE);
    usart_set_databits(USART1, 8);
    usart_set_stopbits(USART1, USART_STOPBITS_1);
    usart_set_mode(USART1, USART_MODE_TX_RX);
    usart_set_parity(USART1, USART_PARITY_NONE);
    usart_set_flow_control(USART1, USART_FLOWCONTROL_NONE);

    usart_enable(USART1);
}

static void modbus_send_frame(const uint8_t *frame, uint16_t len, TickType_t tx_ticks)
{
    /* Сбрасываем флаги ошибок (ORE, FE, NE) и очищаем приемный буфер перед отправкой */
    while (USART_SR(USART1) & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
        (void)usart_recv(USART1);
    }

    rs485_set_tx();
    vTaskDelay(pdMS_TO_TICKS(1));

    for (uint16_t i = 0; i < len; i++) {
        usart_send_blocking(USART1, frame[i]);
    }

    vTaskDelay(tx_ticks);

    rs485_set_rx();
}

static uint16_t modbus_receive_frame(uint8_t *buf, uint16_t expected_len, uint32_t timeout_ms)
{
    uint16_t count = 0;
    TickType_t start_tick = xTaskGetTickCount();
    TickType_t timeout_ticks = pdMS_TO_TICKS(timeout_ms);

    while (count < expected_len) {
        if (usart_get_flag(USART1, USART_SR_RXNE)) {
            buf[count++] = (uint8_t)usart_recv(USART1);
        } else {
            if ((xTaskGetTickCount() - start_tick) >= timeout_ticks) {
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    return count;
}

static bool modbus_read_2regs(uint8_t slave_addr, uint16_t start_reg, TickType_t tx_ticks, uint8_t out_data[4])
{
    uint8_t tx_buf[8];
    uint8_t rx_buf[9];

    tx_buf[0] = slave_addr;
    tx_buf[1] = FUNC_READ_HOLD;
    tx_buf[2] = (start_reg >> 8) & 0xFF;
    tx_buf[3] = start_reg & 0xFF;
    tx_buf[4] = 0x00;
    tx_buf[5] = 0x02;

    uint16_t crc = modbus_crc16(tx_buf, 6);
    tx_buf[6] = crc & 0xFF;
    tx_buf[7] = (crc >> 8) & 0xFF;

    modbus_send_frame(tx_buf, sizeof(tx_buf), tx_ticks);

    uint16_t rx_len = modbus_receive_frame(rx_buf, sizeof(rx_buf), 200);
    if (rx_len != sizeof(rx_buf)) {
        return false;
    }

    if (rx_buf[0] != slave_addr || rx_buf[1] != FUNC_READ_HOLD || rx_buf[2] != 4) {
        return false;
    }

    uint16_t resp_crc = ((uint16_t)rx_buf[8] << 8) | rx_buf[7];
    if (resp_crc != modbus_crc16(rx_buf, 7)) {
        return false;
    }

    for (int i = 0; i < 4; i++) {
        out_data[i] = rx_buf[3 + i];
    }
    return true;
}

bool modbus_read_lux_mlux(uint8_t slave_addr, uint32_t *out_mlux)
{
    uint8_t data[4];
    if (!modbus_read_2regs(slave_addr, REG_ALS_LUX, ALS_TX_TICKS, data)) {
        return false;
    }

    uint16_t high_word = ((uint16_t)data[0] << 8) | data[1];
    uint16_t low_word  = ((uint16_t)data[2] << 8) | data[3];
    *out_mlux = ((uint32_t)high_word << 16) | low_word;
    return true;
}

bool modbus_read_th_x10(uint8_t slave_addr, int16_t *out_temp_x10, uint16_t *out_hum_x10)
{
    uint8_t data[4];
    if (!modbus_read_2regs(slave_addr, REG_TH_START, TH_TX_TICKS, data)) {
        return false;
    }

    /* У RS-WS-N01-8-T первый регистр (0x0000) — влажность, второй (0x0001) — температура */
    *out_hum_x10  = ((uint16_t)data[0] << 8) | data[1];
    *out_temp_x10 = (int16_t)(((uint16_t)data[2] << 8) | data[3]);
    return true;
}
