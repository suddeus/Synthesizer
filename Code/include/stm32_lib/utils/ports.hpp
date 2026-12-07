#pragma once

#include <stm32f4xx_ll_gpio.h>
#include <stdint.h>

namespace utils {
    enum class PORT : uint8_t {
        A,
        B,
    };

    enum class PINMODE : uint8_t {
        IN, OUT, ALTERNATE, ANALOG_NO_PULL
    };

    struct IOPin {
        PORT port;
        uint32_t port_number;
    };


    GPIO_TypeDef* getPortGPIO(const PORT& port);

    uint32_t getPinNumber(uint32_t port_number);

    void setPinMode(const IOPin& pin, const PINMODE& mode);

    void setPinOutput(const IOPin& pin, bool output);

}
