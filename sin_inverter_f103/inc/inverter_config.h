#ifndef INVERTER_CONFIG_H
#define INVERTER_CONFIG_H

#include <stdint.h>

/* ================= 1. ПАРАМЕТРЫ ШИМ И СИНУСА ================= */
#define PWM_ARR                     1800U       // 72 МГц / (1800 * 2) = 20 кГц
#define SINE_SAMPLES                400U        // 400 отсчетов на 20 мс (50 Гц)

/* ================= 2. МАСШТАБЫ FIXED-POINT ================= */
#define MOD_Q10_SCALE_BITS          10U         // 2^10 = 1024
#define MOD_Q10_ONE                 (1U << MOD_Q10_SCALE_BITS)

#define PCT_TO_MOD_Q10(pct)         (((uint32_t)(pct) * MOD_Q10_ONE + 50U) / 100U)

#define MOD_MIN_PCT                 15U         // Нижний предел модуляции: 15% (исключает глубокий провал на хх)
#define MOD_MAX_PCT                 96U         // Верхний предел модуляции: 96% (запас для 240 Ом)
#define MOD_INIT_PCT                16U         // Мягкий старт с 16% (плавный выход на 220 В на хх)

#define MOD_Q10_MIN                 ((uint16_t)PCT_TO_MOD_Q10(MOD_MIN_PCT))
#define MOD_Q10_MAX                 ((uint16_t)PCT_TO_MOD_Q10(MOD_MAX_PCT))
#define MOD_Q10_INIT                ((uint16_t)PCT_TO_MOD_Q10(MOD_INIT_PCT))


/* ================= 3. ЦЕЛЕВОЕ НАПРЯЖЕНИЕ И ЗАЩИТЫ (мВ) ================= */
#define TARGET_V_RMS_MV             220000U     // Целевое действующее напряжение: 220.0 В
#define OVERVOLTAGE_LIMIT_MV        265000U     // Отключение с подтверждением: 265.0 В
#define OV_INSTANT_LIMIT_MV         360000U     // Мгновенное отключение при аварии: 360.0 В
#define VBAT_LOW_LIMIT_MV           10500U      // Порог разряда АКБ: 10.5 В
#define VBAT_PRESENT_MIN_MV         3000U       // Минимальное напряжение для детекта АКБ: 3.0 В
#define VBAT_RESTART_HYST_MV        500U        // Гистерезис АКБ для авторестарта: +0.5 В

/* Аппаратный перехват сброса нагрузки в прерывании 20 кГц (рабочий пик 220 В = 311 В) */
#define CYCLE_CLAMP_PEAK_MV         335000ULL   // Выше 335 В мгновенно снижает Mod на 25%
#define CYCLE_CLAMP_ADC_VAL         ((uint16_t)((CYCLE_CLAMP_PEAK_MV * ADC_MAX_VAL) / V_OUT_FULL_SCALE_MV))

/* Плавный пуск: +20 В каждые 10 мс (выход на 220 В за 110 мс без ударной накачки) */
#define SOFT_START_STEP_MV          20000U

/* ================= 4. ТАЙМИНГИ ЗАДАЧ И ЗАЩИТ ================= */
#define CTRL_LOOP_DT_MS             10U         // Синхронно с полупериодом 50 Гц (10 мс)
#define UART_TELEMETRY_DT_MS        100U        // Период вывода в UART (100 мс)
#define OV_CONFIRM_TICKS            8U          // 80 мс (8 полупериодов) подтверждения перенапряжения
#define RESTART_CLEAN_TICKS         25U         // 250 мс чистого нуля перед рестартом
#define RESTART_MAX_VOUT_MV         30000U      // Порог разряда выхода для рестарта: 30.0 В
#define FAULT_RETRY_DELAY_MS        300U        // Пауза перед авторестартом (мс)
#define MAX_FAULT_RETRIES           50U         // Макс. число попыток авторестарта

/* ================= 5. КАЛИБРОВКА АЦП (мВ ПРИ ADC = 4095) ================= */
#define ADC_MAX_VAL                 4095U
#define V_OUT_FULL_SCALE_MV         539300U     // Калибровка канала V_out
#define V_BAT_FULL_SCALE_MV         18810U      // Калибровка канала V_bat
#define V_BAT_INIT_DEFAULT_MV       12490U      // Начальное значение V_bat до первого замера

/* ================= 6. СОСТОЯНИЕ ИНВЕРТОРА ================= */
typedef struct {
    volatile uint16_t mod_q10;      // Текущий индекс модуляции (0..1024)
    volatile uint8_t  enable;       // 1 - RUN, 0 - FAULT
    volatile uint8_t  fault_code;   // 0 - норма, 1 - OVERVOLT, 2 - LOW_BAT
    volatile uint32_t v_out_rms_mv; // Действующее выходное напряжение (мВ)
    volatile uint32_t v_out_peak_mv;// Амплитудное выходное напряжение (мВ)
    volatile uint32_t v_bat_mv;     // Напряжение АКБ (мВ)
} inverter_state_t;

extern inverter_state_t inv_state;

#endif /* INVERTER_CONFIG_H */
