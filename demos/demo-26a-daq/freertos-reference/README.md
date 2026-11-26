# FreeRTOS reference (not built)

Original FreeRTOS version. Wokwi's Blue Pill simulator does not complete
FreeRTOS's SVC/PSP first-task startup, so `../src/` uses a bare-metal
1 kHz flag + main-loop sampler with the same commands and ring buffer.
