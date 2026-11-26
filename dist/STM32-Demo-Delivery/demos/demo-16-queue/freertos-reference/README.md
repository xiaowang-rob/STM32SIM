# FreeRTOS reference (not built)

Original FreeRTOS version. Wokwi's Blue Pill simulator does not complete
FreeRTOS's SVC/PSP first-task startup, so `../src/` uses a bare-metal
interrupt -> ring buffer -> main-loop parser with the same protocol.
