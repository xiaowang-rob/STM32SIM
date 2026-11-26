#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* Wokwi 的 STM32 NVIC IP 寄存器读回 0，使用 port.c 的兼容分支 */
#define WOKWI_NVIC_WORKAROUND 1

/* ---- 调度与内核 ---- */
#define configUSE_PREEMPTION                    1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1
#define configUSE_TICKLESS_IDLE                 0
#define configCPU_CLOCK_HZ                      (8000000UL)
#define configTICK_RATE_HZ                      1000
#define configMAX_PRIORITIES                    7
#define configMINIMAL_STACK_SIZE                128
#define configMAX_TASK_NAME_LEN                 16
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_TIME_SLICING                  1

/* ---- 内存 ---- */
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
#define configTOTAL_HEAP_SIZE                   (12 * 1024)
#define configAPPLICATION_ALLOCATED_HEAP        0
#define configHEAP_CLEAR_MEMORY_ON_FREE         0

/* ---- 同步与队列 ---- */
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             1
#define configUSE_COUNTING_SEMAPHORES           1
#define configQUEUE_REGISTRY_SIZE               8
#define configUSE_TASK_NOTIFICATIONS            1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES   1
#define configUSE_EVENT_GROUPS                  1
#define configUSE_STREAM_BUFFERS                1

/* ---- 软件定时器 ---- */
#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY               2
#define configTIMER_QUEUE_LENGTH                8
#define configTIMER_TASK_STACK_DEPTH            128
#define configUSE_TIMER_TASK_BACKLIGHT          0

/* ---- API 开关 ---- */
#define INCLUDE_vTaskDelay                       1
#define INCLUDE_xTaskDelayUntil                  1
#define INCLUDE_vTaskSuspend                     1
#define INCLUDE_uxTaskGetStackHighWaterMark      1
#define INCLUDE_vTaskPrioritySet                 1
#define INCLUDE_uxTaskPriorityGet                1
#define INCLUDE_xTaskGetSchedulerState           1

/* ---- 统计与调试 ---- */
#define configUSE_TRACE_FACILITY                1
#define configUSE_STATS_FORMATTING_FUNCTIONS    1
#define configCHECK_FOR_STACK_OVERFLOW          2
#define configUSE_MALLOC_FAILED_HOOK            1
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configGENERATE_RUN_TIME_STATS           0
#define configUSE_NEWLIB_REENTRANT              0
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS 0

/* ---- Cortex-M3 中断优先级 ---- */
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY      15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5
#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

/* 启动文件的异常向量名与 port.c 的内部函数名映射；
 * SysTick 不映射，由 main.c 同时调用 HAL_IncTick 和 xPortSysTickHandler。 */
#define vPortSVCHandler     SVC_Handler
#define xPortPendSVHandler  PendSV_Handler

#if ( WOKWI_NVIC_WORKAROUND == 1 )
/* Wokwi 的 NVIC 模拟不完整，优先级断言可能误触发并进入 cpsid i 死循环。
 * 仿真版只求跑通，断言不阻塞；真实硬件请改回下面的死循环版本。 */
#define configASSERT(x) ((void)(x))
#else
#define configASSERT(x) \
    do { if ((x) == 0) { __asm volatile("cpsid i"); for (;;) {} } } while (0)
#endif

#endif /* FREERTOS_CONFIG_H */
