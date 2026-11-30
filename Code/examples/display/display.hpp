#pragma once

#include <stdint.h>

namespace display {
// Logical dimensions after rotating the 128-by-160 panel to landscape.
inline constexpr int width = 160;
inline constexpr int height = 128;

// Configure the GPIO and SPI pins, then wake and configure the LCD controller.
void init();
// Open a full-screen write, send height RGB565 rows in top-to-bottom order,
// then call endFrame to finish the SPI transfer and release chip select.
void beginFrame();
void writeRow(const uint16_t (&pixels)[width]);
void endFrame();
}
