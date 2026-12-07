#include <stm32_lib/utils/spi_setting.hpp>

#include <stm32f4xx_ll_bus.h>
#include <stm32f4xx_ll_gpio.h>
#include <stm32f4xx_ll_spi.h>

void utils::setUpMasterSPI_5_7() {
    constexpr auto sck = LL_GPIO_PIN_5;
    constexpr auto mosi = LL_GPIO_PIN_7;
    for (constexpr uint32_t spiPins[] = {sck, mosi}; const auto pin : spiPins) {
        LL_GPIO_SetAFPin_0_7(GPIOA, pin, LL_GPIO_AF_5);
        LL_GPIO_SetPinSpeed(GPIOA, pin, LL_GPIO_SPEED_FREQ_HIGH);
        LL_GPIO_SetPinMode(GPIOA, pin, LL_GPIO_MODE_ALTERNATE);
    }

    LL_SPI_SetTransferDirection(SPI1, LL_SPI_HALF_DUPLEX_TX);
    LL_SPI_SetMode(SPI1, LL_SPI_MODE_MASTER);
    LL_SPI_SetClockPolarity(SPI1, LL_SPI_POLARITY_LOW);
    LL_SPI_SetClockPhase(SPI1, LL_SPI_PHASE_1EDGE);
    LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV2);
    LL_SPI_SetNSSMode(SPI1, LL_SPI_NSS_SOFT);
    LL_SPI_SetDataWidth(SPI1, LL_SPI_DATAWIDTH_8BIT);
    LL_SPI_Enable(SPI1);
}
