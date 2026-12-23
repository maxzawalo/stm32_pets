#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H


// для Proteus отключение проверки VTOR при старте:
#define configCHECK_HANDLER_INSTALLATION        0

/* ================= ОСНОВНЫЕ НАСТРОЙКИ ЯДРА ================= */
#define configUSE_PREEMPTION                    1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0
#define configUSE_TICKLESS_IDLE                 0
#define configCPU_CLOCK_HZ                      ( 72000000UL )
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000 )
#define configMAX_PRIORITIES                    ( 5 )
#define configMINIMAL_STACK_SIZE                ( ( unsigned short ) 128 )
#define configMAX_TASK_NAME_LEN                 ( 12 )
#define configUSE_16_BIT_TICKS                  0
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configQUEUE_REGISTRY_SIZE               0
#define configUSE_QUEUE_SETS                    0
#define configUSE_TIME_SLICING                  1

/* ================= НАСТРОЙКИ ПАМЯТИ (ИЗ 20 КБ RAM) ================= */
#define configSUPPORT_STATIC_ALLOCATION         0
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configTOTAL_HEAP_SIZE                   ( ( size_t ) ( 8 * 1024 ) ) // 8 КБ под кучу FreeRTOS
#define configAPPLICATION_ALLOCATED_HEAP        0

/* ================= ХУКИ И ОТЛАДКА ================= */
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configCHECK_FOR_STACK_OVERFLOW          0
#define configUSE_MALLOC_FAILED_HOOK            0

/* ================= ПРОГРАММНЫЕ ТАЙМЕРЫ ================= */
#define configUSE_TIMERS                        0
#define configTIMER_TASK_PRIORITY               ( 2 )
#define configTIMER_QUEUE_LENGTH                5
#define configTIMER_TASK_STACK_DEPTH            ( configMINIMAL_STACK_SIZE )

/* ================= ВКЛЮЧЕНИЕ ФУНКЦИЙ API ================= */
#define INCLUDE_vTaskPrioritySet                0
#define INCLUDE_uxTaskPriorityGet               0
#define INCLUDE_vTaskDelete                     0
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1

/* ================= ПРИОРИТЕТЫ ПРЕРЫВАНИЙ CORTEX-M3 ================= */
// #ifdef __NVIC_PRIO_BITS
//     #define configPRIO_BITS __NVIC_PRIO_BITS
// #else
    #define configPRIO_BITS 4
// #endif

/* Самый низкий приоритет прерываний (15) для SysTick и PendSV */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15

/*
 * Максимальный приоритет прерываний, из которых разрешено вызывать API FreeRTOS (5).
 * Прерывание TIM1_UP_IRQ (20 кГц ШИМ) имеет приоритет 0 (выше 5), поэтому
 * FreeRTOS НИКОГДА не блокирует его критическими секциями!
 */
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5

/*
 * Для полной совместимости с Proteus и STM32F103:
 * 0xF0 (240) - самый низкий приоритет (SysTick и PendSV)
 * 0x50 (80)  - порог маскирования (прерывание TIM1 с приоритетом 0 выше этого порога)
 */
#define configKERNEL_INTERRUPT_PRIORITY         0xF0
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    0x50
// #define configKERNEL_INTERRUPT_PRIORITY         ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )
// #define configMAX_SYSCALL_INTERRUPT_PRIORITY    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )

#define INCLUDE_xTaskGetSchedulerState          1

/* ================= ПРИВЯЗКА ВЕКТОРОВ К LIBOPENCM3 ================= */
#define vPortSVCHandler     sv_call_handler
#define xPortPendSVHandler  pend_sv_handler
#define xPortSysTickHandler sys_tick_handler

#endif /* FREERTOS_CONFIG_H */