# FreeRTOS reference (not built)

Original FreeRTOS version. Wokwi's Blue Pill simulator does not complete
FreeRTOS's SVC/PSP first-task startup, so `../src/` uses a TIM2 ISR writer +
main-loop reader with PRIMASK critical section, plus the same WWDG reset test.
