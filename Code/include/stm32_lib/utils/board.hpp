#pragma once

#include <stdint.h>

namespace utils::board {

    // Changing this variable does not affect CPU frequency
    inline constexpr unsigned BOARD_CPU_FREQ = 80'000'000;
    static_assert(BOARD_CPU_FREQ % 1000 == 0);

    void init();

    uint32_t millis();

    void delay(uint32_t ms);

    uint16_t readAdc1();
}