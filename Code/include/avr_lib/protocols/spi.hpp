#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr_lib/utils/ports.hpp>

namespace spi {

#ifdef PLATFORM_atmega328p
    // Use PB3 as MOSI, PB4 as MISO, PB5 as SCK and PB2 as CS
    class Master {
    public:
        Master();

        uint8_t transfer(uint8_t data) const;
    private:
        utils::IOPin _cs{.port = utils::PORT::B, .bit = 2};
        utils::IOPin _mosi{.port = utils::PORT::B, .bit = 3};
        utils::IOPin _miso{.port = utils::PORT::B, .bit = 4};
        utils::IOPin _sck{.port = utils::PORT::B, .bit = 5};

        void init() const;
    };
#else
    #warning "No SPI master library defined"
#endif


#ifdef PLATFORM_attiny84a
    // CS should be implemented separately
    // Use PA6 as MOSI, PA5 as MISO and PA4 as SCK
    class Slave {
    public:
        Slave();

        uint8_t transfer(uint8_t data = 0) const;

    private:
        utils::IOPin _mosi{.port = utils::PORT::A, .bit = 6};
        utils::IOPin _miso{.port = utils::PORT::A, .bit = 5};
        utils::IOPin _sck{.port = utils::PORT::A, .bit = 4};

        void init() const;
    };
#else
    #warning "No SPI slave library defined"
#endif

}