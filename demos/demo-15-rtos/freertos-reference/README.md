# FreeRTOS reference (not built)

Original FreeRTOS V11.3.3 version with lib/freertos and the Cortex-M3 port.
Wokwi's STM32F103 Blue Pill simulator does not complete FreeRTOS's SVC/PSP
first-task startup (`prvTaskStartFirstTask` returns, CPU ends in
`prvTaskExitError`). The runnable `../src/` uses a cooperative bare-metal
scheduler with the same 10 ms / 100 ms / 1 s tasks and a task table emulating
`vTaskList` / stack watermarks.
