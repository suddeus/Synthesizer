#include <avr_lib/protocols/spi.hpp>

namespace spi {

#ifdef PLATFORM_atmega328p

    Master::Master() {
        init();
    }

    void Master::init() const {
        utils::getPortPORT(_cs.port) |= _BV(_cs.bit); // Disable chip select

        utils::setPinMode(_cs, utils::PINMODE::OUT);
        utils::setPinMode(_mosi, utils::PINMODE::OUT);
        utils::setPinMode(_sck, utils::PINMODE::OUT);
        utils::setPinMode(_miso, utils::PINMODE::IN);

        SPSR = 0; // Disable double speed
        SPCR = _BV(SPE) | _BV(MSTR) | _BV(SPR0);  // CPU clock / 16.
    }


    uint8_t Master::transfer(const uint8_t data [[maybe_unused]]) const {
        utils::getPortPORT(_cs.port) &= ~_BV(_cs.bit); // Enable chip select

        SPDR = data;
        while (!(SPSR & _BV(SPIF))) {} // Wait until sending
        const uint8_t result = SPDR;

        utils::getPortPORT(_cs.port) |= _BV(_cs.bit); // Disable chip select

        return result;
    }

#endif


#ifdef PLATFORM_attiny84a

    Slave::Slave() {
        init();
    }

    void Slave::init() const {
        utils::setPinMode(_mosi, utils::PINMODE::IN);
        utils::setPinMode(_miso, utils::PINMODE::OUT);
        utils::setPinMode(_sck, utils::PINMODE::IN);

        USICR = _BV(USIWM0) | _BV(USICS1);
    }

    // ReSharper disable once CppMemberFunctionMayBeStatic
    uint8_t Slave::transfer(const uint8_t data) const {
        USIDR = data;
        USISR = _BV(USIOIF);

        while (!(USISR & _BV(USIOIF))) {}

        const uint8_t result = USIDR;
        return result;
    }

#endif

}
