#include <stm32_lib/spi_display_160x128.hpp>
#include <stm32_lib/utils/ports.hpp>
#include <stm32_lib/utils/spi_setting.hpp>
#include <stm32_lib/utils/display_symbols.hpp>

#include <stm32f4xx_ll_spi.h>
#include <stm32f4xx_ll_bus.h>

#include "../../include/stm32_lib/utils/board.hpp"

#define INVERT 0 // Inverting display colors

namespace {
    void sendByte(const uint8_t byte) {
        while (!LL_SPI_IsActiveFlag_TXE(SPI1)) {}
        LL_SPI_TransmitData8(SPI1, byte);
    }

    void waitSpi() {
        while (!LL_SPI_IsActiveFlag_TXE(SPI1)) {}
        while (LL_SPI_IsActiveFlag_BSY(SPI1)) {}
    }
}

namespace display_160x128 {

    Display::Display(const utils::IOPin cs, const utils::IOPin rs, const utils::IOPin rst)
        : cs_(cs), sck_(utils::PORT::A, 5), mosi_(utils::PORT::A, 7), rs_(rs), rst_(rst) {
        init();
    }

    void Display::sendCommand(const uint8_t cmd, const uint8_t *data, const uint32_t size) const {
        utils::setPinOutput(rs_, false);
        chipSelect();
        sendByte(cmd);
        waitSpi();
        utils::setPinOutput(rs_, true);
        for (uint32_t i = 0; i < size; i++) {
            sendByte(data[i]);
        }
        waitSpi();
        chipDeselect();
    }

    void Display::chipSelect() const {
        utils::setPinOutput(cs_, false);
    }

    void Display::chipDeselect() const {
        utils::setPinOutput(cs_, true);
    }

    void Display::reset() const {
        utils::setPinOutput(rst_, false);
        utils::board::delay(20);
        utils::setPinOutput(rst_, true);
        utils::board::delay(150);
    }

    void Display::init() const {
        // Enable clocks
        LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
        LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SPI1);

        // Set up output ports
        utils::setPinOutput(cs_, true);
        utils::setPinOutput(rst_, true);
        utils::setPinOutput(rs_, true);
        utils::setPinMode(cs_, utils::PINMODE::OUT);
        utils::setPinMode(rst_, utils::PINMODE::OUT);
        utils::setPinMode(rs_, utils::PINMODE::OUT);

        // Set up SPI
        utils::setUpMasterSPI_5_7();

        // Reset
        reset();

        struct Setting { uint8_t opcode, size, data[16]; };
        static constexpr Setting settings[] = {
            // Frame timing for normal, idle and partial modes, then LCD drive inversion.
            {.opcode = 0xB1, .size = 3, .data = {0x01, 0x2C, 0x2D}},
            {.opcode = 0xB2, .size = 3, .data = {0x01, 0x2C, 0x2D}},
            {.opcode = 0xB3, .size = 6, .data = {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D}},
            {.opcode = 0xB4, .size = 1, .data = {0x07}},
            // Panel power settings and VCOM (the LCD common electrode voltage).
            {.opcode = 0xC0, .size = 3, .data = {0xA2, 0x02, 0x84}},
            {.opcode = 0xC1, .size = 1, .data = {0xC5}},
            {.opcode = 0xC2, .size = 2, .data = {0x0A, 0x00}},
            {.opcode = 0xC3, .size = 2, .data = {0x8A, 0x2A}},
            {.opcode = 0xC4, .size = 2, .data = {0x8A, 0xEE}},
            {.opcode = 0xC5, .size = 1, .data = {0x0E}},
            // Positive and negative gamma curves shape the display's brightness response.
            {.opcode = 0xE0, .size = 16, .data = {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                    0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10}
            },
            {.opcode = 0xE1, .size = 16, .data = {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                    0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10}
            },
            {.opcode = 0x3A, .size = 1, .data = {0x05}}, // COLMOD selects two bytes per pixel (RGB565).
            {.opcode = 0x36, .size = 1, .data = {0xA8}}, // MADCTL sets address order, orientation, and color order.
        };

        // SWRESET
        sendCommand(0x01);
        utils::board::delay(150);

        // SWRESET
        sendCommand(0x11);
        utils::board::delay(120);

        for (const auto&[opcode, size, data] : settings) {
            sendCommand(opcode, data, size);
        }

        // Turn displayed color inversion on or off.
        sendCommand(INVERT ? 0x21 : 0x20);

        // NORON
        sendCommand(0x13);
        utils::board::delay(10);

        // NORON
        sendCommand(0x29);
        utils::board::delay(100);
    }

    void Display::drawFillRect(const uint8_t x, const uint8_t y, const uint8_t width, const uint8_t height, const uint16_t color) const {
        const uint8_t columns[] = {0, x, 0, static_cast<uint8_t>(x + width - 1)};
        const uint8_t rows[] = {0, y, 0, static_cast<uint8_t>(y + height - 1)};

        const auto color_high_byte = static_cast<uint8_t>(color >> 8);
        const auto color_low_byte = static_cast<uint8_t>(color);

        sendCommand(0x2A, columns, 4);
        sendCommand(0x2B, rows, 4);

        chipSelect();
        utils::setPinOutput(rs_, false);
        sendByte(0x2C);
        waitSpi();
        utils::setPinOutput(rs_, true);

        for (uint32_t i = 0; i < width * height; ++i) {
            sendByte(color_high_byte);
            sendByte(color_low_byte);
        }
        waitSpi();
        chipDeselect();
    }

    void Display::drawText(const uint8_t x, const uint8_t y, const uint16_t background_color, const uint16_t foreground_color, const uint8_t* text, const uint8_t text_length) const {
        const uint8_t columns[] = {0, x, 0, static_cast<uint8_t>(x + utils::GLYPH_WIDTH * text_length - 1)};
        const uint8_t rows[] = {0, y, 0, static_cast<uint8_t>(y + utils::GLYPH_HEIGHT - 1)};

        const auto background_color_high_byte = static_cast<uint8_t>(background_color >> 8);
        const auto background_color_low_byte = static_cast<uint8_t>(background_color);
        const auto foreground_color_high_byte = static_cast<uint8_t>(foreground_color >> 8);
        const auto foreground_color_low_byte = static_cast<uint8_t>(foreground_color);

        sendCommand(0x2A, columns, 4);
        sendCommand(0x2B, rows, 4);

        chipSelect();
        utils::setPinOutput(rs_, false);
        sendByte(0x2C);
        waitSpi();
        utils::setPinOutput(rs_, true);

        for (uint32_t row = 0; row < utils::GLYPH_HEIGHT; ++row) {
            for (uint32_t col = 0; col < utils::GLYPH_WIDTH * text_length; ++col) {
                if ((utils::getGlyph(text[col / utils::GLYPH_WIDTH])[col % utils::GLYPH_WIDTH] & (1 << row)) != 0) {
                    sendByte(foreground_color_high_byte);
                    sendByte(foreground_color_low_byte);
                } else {
                    sendByte(background_color_high_byte);
                    sendByte(background_color_low_byte);
                }
            }
        }
        waitSpi();
        chipDeselect();
    }
}
