#pragma once

#include <stm32_lib/utils/ports.hpp>

namespace display_160x128 {

    class Display {
    public:
        // Display(utils::IOPin cs, utils::IOPin sck, utils::IOPin mosi, utils::IOPin rs, utils::IOPin rst);
        Display(utils::IOPin cs, utils::IOPin rs, utils::IOPin rst);

        void chipSelect() const;
        void chipDeselect() const;

        // void drawPoint(uint8_t x, uint8_t y, uint16_t color) const;

        void drawFillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, uint16_t color) const;

        void drawText(uint8_t x, uint8_t y, uint16_t background_color, uint16_t foreground_color, const uint8_t* text, uint8_t text_length) const;

    private:
        utils::IOPin cs_; // Chip select
        utils::IOPin sck_; // Serial clock
        utils::IOPin mosi_; // MOSI
        utils::IOPin rs_; // D/C — Data command
        utils::IOPin rst_; // Reset

        constexpr static uint8_t X_OFFSET = 0;
        constexpr static uint8_t Y_OFFSET = 0;
        constexpr static uint8_t WIDTH = 128;
        constexpr static uint8_t HEIGHT = 160;

        void init() const;

        void reset() const;

        void sendCommand(uint8_t cmd, const uint8_t* data = nullptr, uint32_t size = 0) const;
    };

}