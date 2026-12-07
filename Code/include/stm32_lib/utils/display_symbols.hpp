#pragma once

#include <stdint.h>
#include <etl/array.h>

namespace utils {
    constexpr uint8_t GLYPH_WIDTH = 5;
    constexpr uint8_t GLYPH_HEIGHT = 7;


    const etl::array<uint8_t, 5>& getGlyph(char symbol);

}