#include <stm32_lib/spi_display_160x128.hpp>
#include <stm32_lib/utils/board.hpp>

#include <etl/string.h>
#include <etl/to_string.h>

#define BACKGROUND_COLOR 0x00
#define FOREGROUND_COLOR 0xFF

int main () {
    utils::board::init();

    const display_160x128::Display dsp(
        {.port = utils::PORT::A, .port_number = 4},
        {.port = utils::PORT::A, .port_number = 2},
        {.port = utils::PORT::A, .port_number = 3}
    );

    dsp.drawFillRect(0, 0, 160, 128, BACKGROUND_COLOR);

    // constexpr uint8_t text[12] = "hello world";
    // dsp.drawText(10, 10, BACKGROUND_COLOR, FOREGROUND_COLOR, text, 11);

    etl::string<6> adc_result;

    while (true) {
        etl::to_string(utils::board::readAdc1(), adc_result);
        const auto data = reinterpret_cast<const uint8_t*>(adc_result.c_str());

        dsp.drawFillRect(0, 0, 160, 128, BACKGROUND_COLOR);
        dsp.drawText(10, 10, BACKGROUND_COLOR, FOREGROUND_COLOR, data, adc_result.length());

        utils::board::delay(50);
    }


    return 0;
}
