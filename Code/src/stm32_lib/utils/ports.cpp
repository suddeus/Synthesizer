#include <stm32_lib/utils/ports.hpp>

namespace utils {

    GPIO_TypeDef* getPortGPIO(const PORT& port) {
        if (port == PORT::A) {
            return GPIOA;
        }
        if (port == PORT::B) {
            return GPIOB;
        }
        __builtin_unreachable();
    }

    uint32_t getPinNumber(const uint32_t port_number) {
        switch (port_number) {
            case 0: return LL_GPIO_PIN_0;
            case 1: return LL_GPIO_PIN_1;
            case 2: return LL_GPIO_PIN_2;
            case 3: return LL_GPIO_PIN_3;
            case 4: return LL_GPIO_PIN_4;
            case 5: return LL_GPIO_PIN_5;
            case 6: return LL_GPIO_PIN_6;
            case 7: return LL_GPIO_PIN_7;
            case 8: return LL_GPIO_PIN_8;
            case 9: return LL_GPIO_PIN_9;
            case 10: return LL_GPIO_PIN_10;
            case 11: return LL_GPIO_PIN_11;
            case 12: return LL_GPIO_PIN_12;
            case 13: return LL_GPIO_PIN_13;
            case 14: return LL_GPIO_PIN_14;
            case 15: return LL_GPIO_PIN_15;
            default: __builtin_unreachable();
        }
    }

    void setPinMode(const IOPin& pin, const PINMODE& mode) {
        switch (mode) {
            case PINMODE::IN:
                LL_GPIO_SetPinMode(getPortGPIO(pin.port), getPinNumber(pin.port_number), LL_GPIO_MODE_INPUT);
                break;
            case PINMODE::OUT:
                LL_GPIO_SetPinMode(getPortGPIO(pin.port), getPinNumber(pin.port_number), LL_GPIO_MODE_OUTPUT);
                break;
            case PINMODE::ALTERNATE:
                LL_GPIO_SetPinMode(getPortGPIO(pin.port), getPinNumber(pin.port_number), LL_GPIO_MODE_ALTERNATE);
                break;
            case PINMODE::ANALOG_NO_PULL:
                LL_GPIO_SetPinMode(getPortGPIO(pin.port), getPinNumber(pin.port_number), LL_GPIO_MODE_ANALOG);
                LL_GPIO_SetPinPull(getPortGPIO(pin.port), getPinNumber(pin.port_number), LL_GPIO_PULL_NO);
                break;
            default:
                __builtin_unreachable();
        }
    }

    void setPinOutput(const IOPin& pin, const bool output) {
        if (output) {
            LL_GPIO_SetOutputPin(getPortGPIO(pin.port), getPinNumber(pin.port_number));
        } else {
            LL_GPIO_ResetOutputPin(getPortGPIO(pin.port), getPinNumber(pin.port_number));
        }
    }

}