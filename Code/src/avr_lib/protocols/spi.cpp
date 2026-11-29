#include <avr_lib/protocols/spi.hpp>

namespace spi {
    Master::Master() {
        init();
    }

    void Master::init() const {
#ifdef PLATFORM_atmega328p
        utils::getPortPORT(_cs.port) |= _BV(_cs.bit); // Disable chip select

        utils::setPinMode(_cs, utils::PINMODE::OUT);
        utils::setPinMode(_mosi, utils::PINMODE::OUT);
        utils::setPinMode(_sck, utils::PINMODE::OUT);
        utils::setPinMode(_miso, utils::PINMODE::IN);

        SPSR = 0; // Disable double speed
        SPCR = _BV(SPE) | _BV(MSTR) | _BV(SPR0);  // CPU clock / 16.
#else
    #warning "SPI Master doesn't implemented for this platform"
#endif
    }


    uint8_t Master::transfer(const uint8_t data [[maybe_unused]]) const {
#ifdef PLATFORM_atmega328p
        utils::getPortPORT(_cs.port) &= ~_BV(_cs.bit); // Enable chip select

        SPDR = data;
        while (!(SPSR & _BV(SPIF))) {} // Wait until sending
        const uint8_t result = SPDR;

        utils::getPortPORT(_cs.port) |= _BV(_cs.bit); // Disable chip select

        return result;
#else
        return -1;
    #warning "SPI Master transfer doesn't implemented for this platform"
#endif
    }
}
