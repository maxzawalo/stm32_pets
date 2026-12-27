#include "board_io.h"

#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/exti.h>
#include <libopencm3/cm3/nvic.h>

#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>

/* Кнопка 1: PA0 */
#define BTN_NEXT_PORT   GPIOA
#define BTN_NEXT_PIN    GPIO0
#define BTN_NEXT_EXTI   EXTI0

/* Кнопка 2: PA9 (вывод 30) */
#define BTN_MENU_PORT   GPIOA
#define BTN_MENU_PIN    GPIO9
#define BTN_MENU_EXTI   EXTI9

/* Светодиод: PC13 */
#define LED_RCC     RCC_GPIOC
#define LED_PORT    GPIOC
#define LED_PIN     GPIO13

static QueueHandle_t btn_queue = NULL;

void led_blink(uint8_t count, uint32_t delay_ms)
{
    for (uint8_t i = 0; i < count; i++) {
        gpio_clear(LED_PORT, LED_PIN);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        gpio_set(LED_PORT, LED_PIN);
        if (i + 1 < count) {
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }
}

void board_io_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(LED_RCC);
    rcc_periph_clock_enable(RCC_AFIO);

    /* Светодиод PC13 */
    gpio_set_mode(LED_PORT, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, LED_PIN);
    gpio_set(LED_PORT, LED_PIN);

    /* Обе кнопки PA0 и PA9 на одном порту GPIOA (Pull-Up) */
    gpio_set_mode(GPIOA, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, BTN_NEXT_PIN | BTN_MENU_PIN);
    gpio_set(GPIOA, BTN_NEXT_PIN | BTN_MENU_PIN);

    btn_queue = xQueueCreate(4, sizeof(btn_event_t));

    /* Прерывание EXTI0 для PA0 */
    exti_select_source(BTN_NEXT_EXTI, BTN_NEXT_PORT);
    exti_set_trigger(BTN_NEXT_EXTI, EXTI_TRIGGER_FALLING);
    exti_reset_request(BTN_NEXT_EXTI);
    exti_enable_request(BTN_NEXT_EXTI);

    /* Прерывание EXTI9 для PA9 */
    exti_select_source(BTN_MENU_EXTI, BTN_MENU_PORT);
    exti_set_trigger(BTN_MENU_EXTI, EXTI_TRIGGER_FALLING);
    exti_reset_request(BTN_MENU_EXTI);
    exti_enable_request(BTN_MENU_EXTI);

    nvic_set_priority(NVIC_EXTI0_IRQ, 0xF0);
    nvic_enable_irq(NVIC_EXTI0_IRQ);

    /* Линия EXTI9 обслуживается вектором EXTI9_5 */
    nvic_set_priority(NVIC_EXTI9_5_IRQ, 0xF0);
    nvic_enable_irq(NVIC_EXTI9_5_IRQ);
}

/* Обработчик PA0 */
void exti0_isr(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    exti_reset_request(BTN_NEXT_EXTI);

    if (btn_queue != NULL) {
        btn_event_t ev = BTN_EVENT_NEXT;
        xQueueSendFromISR(btn_queue, &ev, &xHigherPriorityTaskWoken);
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

/* Обработчик PA9 (входит в группу линий 5..9) */
void exti9_5_isr(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    if (exti_get_flag_status(BTN_MENU_EXTI)) {
        exti_reset_request(BTN_MENU_EXTI);

        if (btn_queue != NULL) {
            btn_event_t ev = BTN_EVENT_SELECT;
            xQueueSendFromISR(btn_queue, &ev, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}

btn_event_t board_wait_button(void)
{
    btn_event_t ev = BTN_EVENT_NONE;

    if (xQueueReceive(btn_queue, &ev, portMAX_DELAY) == pdTRUE) {
        vTaskDelay(pdMS_TO_TICKS(40)); /* Антидребезг */

        bool pressed = (ev == BTN_EVENT_NEXT && gpio_get(BTN_NEXT_PORT, BTN_NEXT_PIN) == 0) ||
                       (ev == BTN_EVENT_SELECT && gpio_get(BTN_MENU_PORT, BTN_MENU_PIN) == 0);

        if (pressed) {
            return ev;
        }
        xQueueReset(btn_queue);
    }
    return BTN_EVENT_NONE;
}

void board_clear_events(void)
{
    if (btn_queue != NULL) {
        xQueueReset(btn_queue);
    }
}