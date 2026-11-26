# FreeRTOS reference (not built)

This is the original FreeRTOS version of demo-26b. It is kept as a reference
only: Wokwi's STM32F103 Blue Pill simulation does not complete FreeRTOS's
SVC/PSP first-task startup (`prvTaskStartFirstPort` returns and the CPU ends in
`prvTaskExitError`). The runnable simulation in `../src/` uses a bare-metal
scheduler instead.

For a FreeRTOS exercise, use demo-15/16/17/26a/26c or a supported board such as
Wokwi Nucleo-C031C6 / real hardware.
