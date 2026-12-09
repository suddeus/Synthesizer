#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <math.h>

#include <avr_lib/oscillator.hpp>

namespace {
    constexpr uint16_t PWM_TOP = 255;

    const uint8_t sine[128] PROGMEM = {
        128,134,140,146,152,158,165,170,176,182,188,193,198,203,208,213,
        218,222,226,230,234,237,240,243,245,248,250,251,253,254,254,255,
        255,255,254,254,253,251,250,248,245,243,240,237,234,230,226,222,
        218,213,208,203,198,193,188,182,176,170,165,158,152,146,140,134,
        128,121,115,109,103,97,90,85,79,73,67,62,57,52,47,42,
        37,33,29,25,21,18,15,12,10,7,5,4,2,1,1,0,
        0,0,1,1,2,4,5,7,10,12,15,18,21,25,29,33,
        37,42,47,52,57,62,67,73,79,85,90,97,103,109,115,121
    };

    volatile uint32_t current_phase_ = 0;
    volatile uint32_t phase_step_ = 1;
}

extern "C" {

ISR(TIM0_OVF_vect) {
    current_phase_ += phase_step_;

    const uint8_t index = current_phase_ >> 25;
    OCR0B = pgm_read_byte(&sine[index]);
}

}

Oscillator::Oscillator(const WAVEFORM waveform, const float frequency) {
    waveform_ = waveform;
    frequency_ = frequency;

    sample_rate_ = F_CPU / (PWM_TOP + 1.0f);
    setFrequency(frequency);

    init();
}

void Oscillator::init() {
    TCCR0A = 0;
    TCCR0B = 0;
    TCNT0 = 0;
    OCR0B = PWM_TOP / 2;

    TCCR0A = _BV(WGM00) | _BV(WGM01);

    DDRA |= _BV(PA7);
    TIFR0 = _BV(TOV0);
    TIMSK0 = 0;
    TCCR0B |= _BV(CS00);

    setFrequency(frequency_);
    sei();
}

void Oscillator::setFrequency(const float frequency) {
    frequency_ = frequency;
    const auto new_phase_step = static_cast<uint32_t>(
        frequency * (4294967296.0f / sample_rate_)
    );

    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        phase_step_ = new_phase_step;
    }
}

void Oscillator::start() {
    is_active_ = true;
    TIMSK0 |= _BV(TOIE0); // Enable interrupt

    TCCR0A |= _BV(COM0B1); // Toggle OC0B on Compare Match
    TIFR0 = _BV(TOV0);
}

void Oscillator::stop() {
    is_active_ = false;
    TIMSK0 &= ~_BV(TOIE0); // Disable interrupt

    TCCR0A &= ~(_BV(COM0B1) | _BV(COM0B0)); // Normal port operation, OC0B disconnected
    PORTA &= ~_BV(PA7);
}


