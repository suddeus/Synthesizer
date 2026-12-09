#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/power.h>

#include <stdint.h>
#include <util/delay.h>

#include <avr_lib/oscillator.hpp>

constexpr uint64_t CPU_FREQ = F_CPU;


namespace {

}

int main() {
    clock_prescale_set(clock_div_1);

    Oscillator osc;
    osc.start();
    // _delay_ms(20);
    // osc.stop();

    _delay_ms(2000);
    osc.stop();

    while (true) {}

    return 0;
}