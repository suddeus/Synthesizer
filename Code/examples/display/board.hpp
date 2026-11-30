#pragma once

#include <stdint.h>

namespace board {
inline constexpr unsigned coreHz = 16'000'000; // Nominal frequency of the internal HSI oscillator.
inline constexpr unsigned sampleHz = 100'000;    // TIM2 triggers one sample every 10 us.

// Initialize the clocks, the millisecond time base, and the acquisition peripherals.
void init();
// Milliseconds since initialization, with uint32_t wraparound.
uint32_t millis();
void delay(uint32_t ms);
// Fill a writable buffer with count ADC readings. True means the full block arrived.
// Inspect the readings only on success. count must be in the range 1 through 65,535.
bool capture(uint16_t* samples, unsigned count);
}
