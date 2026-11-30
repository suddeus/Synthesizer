#include "display.hpp"
#include "board.hpp"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_spi.h"

namespace {
constexpr auto cs = LL_GPIO_PIN_4;    // Chip select, active low.
constexpr auto dc = LL_GPIO_PIN_2;    // Low for commands, high for parameters and pixels.
constexpr auto reset = LL_GPIO_PIN_3; // Hardware reset, active low.

// Some panels expose a region that starts a few pixels into controller RAM.
// xOffset and yOffset shift the address window. See README for panel variants.
constexpr uint8_t xOffset = 0;
constexpr uint8_t yOffset = 0;
// MADCTL reverses the row address order (MY), swaps row and column (MV) for
// landscape, and sets the panel's red/blue order (BGR).
constexpr uint8_t madctl = 0xA8;
constexpr bool invert = false;

void writeByte(uint8_t byte) {
    // TXE means the transmit register can accept another byte, even while
    // the previous one is being shifted out on the wire.
    while (!LL_SPI_IsActiveFlag_TXE(SPI1)) {}
    LL_SPI_TransmitData8(SPI1, byte);
}

void waitForSpi() {
    // Wait for both the transmit register and the on-wire transfer. Keep D/C
    // and CS stable until the LCD has received the last bit.
    while (!LL_SPI_IsActiveFlag_TXE(SPI1)) {}
    while (LL_SPI_IsActiveFlag_BSY(SPI1)) {}
}

void command(uint8_t opcode, const uint8_t* data = nullptr, unsigned size = 0) {
    // Select the LCD and send the opcode with D/C low. Once its last bit is
    // out, switch D/C high for the optional arguments in the same transaction.
    LL_GPIO_ResetOutputPin(GPIOA, cs | dc);
    writeByte(opcode);
    waitForSpi();
    LL_GPIO_SetOutputPin(GPIOA, dc);
    for (unsigned i = 0; i < size; ++i) {
        writeByte(data[i]);
    }
    waitForSpi();
    LL_GPIO_SetOutputPin(GPIOA, cs);
}
}

void display::init() {
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SPI1);

    // Set the output latches before switching the pins to output mode. That
    // way CS and RESET start high as soon as the GPIO drives them.
    LL_GPIO_SetOutputPin(GPIOA, cs | dc | reset);
    constexpr uint32_t controlPins[] = {cs, dc, reset};
    for (auto pin : controlPins) {
        LL_GPIO_SetPinMode(GPIOA, pin, LL_GPIO_MODE_OUTPUT);
    }
    // Alternate function 5 connects these two pins to the SPI1 peripheral.
    constexpr auto sck = LL_GPIO_PIN_5;
    constexpr auto mosi = LL_GPIO_PIN_7;
    constexpr uint32_t spiPins[] = {sck, mosi};
    for (auto pin : spiPins) {
        LL_GPIO_SetAFPin_0_7(GPIOA, pin, LL_GPIO_AF_5);
        LL_GPIO_SetPinSpeed(GPIOA, pin, LL_GPIO_SPEED_FREQ_HIGH);
        LL_GPIO_SetPinMode(GPIOA, pin, LL_GPIO_MODE_ALTERNATE);
    }

    // SPI1 generates the clock and sends 8-bit words on MOSI. Mode 0 idles
    // the clock low and samples on the rising edge. APB2 / 2 gives 8 MHz.
    // Software NSS allows the driver to hold the separate GPIO CS low.
    LL_SPI_SetTransferDirection(SPI1, LL_SPI_HALF_DUPLEX_TX);
    LL_SPI_SetMode(SPI1, LL_SPI_MODE_MASTER);
    LL_SPI_SetClockPolarity(SPI1, LL_SPI_POLARITY_LOW);
    LL_SPI_SetClockPhase(SPI1, LL_SPI_PHASE_1EDGE);
    LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV2);
    LL_SPI_SetNSSMode(SPI1, LL_SPI_NSS_SOFT);
    LL_SPI_SetDataWidth(SPI1, LL_SPI_DATAWIDTH_8BIT);
    LL_SPI_Enable(SPI1);

    // Pulse the reset pin, wait for recovery, then reset the controller via
    // SPI and exit sleep. Give it time to wake before sending the settings.
    LL_GPIO_ResetOutputPin(GPIOA, reset);
    board::delay(20);
    LL_GPIO_SetOutputPin(GPIOA, reset);
    board::delay(150);

    command(0x01); // SWRESET
    board::delay(150);
    command(0x11); // SLPOUT
    board::delay(120);
    // Each row is a controller command followed by the length and the bytes
    // of its panel-specific arguments. Send only size bytes from each row.
    struct Setting { uint8_t opcode, size, data[16]; };
    static constexpr Setting settings[] = {
        // Frame timing for normal, idle and partial modes, then LCD drive inversion.
        {0xB1, 3, {0x01, 0x2C, 0x2D}},
        {0xB2, 3, {0x01, 0x2C, 0x2D}},
        {0xB3, 6, {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D}},
        {0xB4, 1, {0x07}},
        // Panel power settings and VCOM (the LCD common electrode voltage).
        {0xC0, 3, {0xA2, 0x02, 0x84}},
        {0xC1, 1, {0xC5}},
        {0xC2, 2, {0x0A, 0x00}},
        {0xC3, 2, {0x8A, 0x2A}},
        {0xC4, 2, {0x8A, 0xEE}},
        {0xC5, 1, {0x0E}},
        // Positive and negative gamma curves shape the display's brightness response.
        {0xE0, 16, {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                    0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10}},
        {0xE1, 16, {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                    0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10}},
        {0x3A, 1, {0x05}}, // COLMOD selects two bytes per pixel (RGB565).
        {0x36, 1, {madctl}}, // MADCTL sets address order, orientation, and color order.
    };
    for (const auto& setting : settings) {
        command(setting.opcode, setting.data, setting.size);
    }
    command(invert ? 0x21 : 0x20); // Turn displayed color inversion on or off.
    command(0x13); // NORON
    board::delay(10);
    command(0x29); // DISPON
    board::delay(100);
}

void display::beginFrame() {
    // CASET and RASET take inclusive start and end coordinates, each in
    // high-byte / low-byte order. The chosen coordinates fit in one byte.
    constexpr uint8_t columns[] = {0, xOffset, 0, xOffset + width - 1};
    constexpr uint8_t rows[] = {0, yOffset, 0, yOffset + height - 1};
    command(0x2A, columns, sizeof(columns)); // CASET sets the column range.
    command(0x2B, rows, sizeof(rows));       // RASET sets the row range.
    // Start the RAM write and keep CS low while writeRow streams the pixels.
    // The controller advances its address automatically through the window.
    LL_GPIO_ResetOutputPin(GPIOA, cs | dc);
    writeByte(0x2C); // RAMWR
    waitForSpi();
    LL_GPIO_SetOutputPin(GPIOA, dc);
}

void display::writeRow(const uint16_t (&pixels)[width]) {
    // The controller expects each RGB565 word most significant byte first.
    for (const auto pixel : pixels) {
        writeByte(static_cast<uint8_t>(pixel >> 8));
        writeByte(static_cast<uint8_t>(pixel));
    }
}

void display::endFrame() {
    // The final byte can still be on the wire when writeRow returns.
    waitForSpi();
    LL_GPIO_SetOutputPin(GPIOA, cs);
}
