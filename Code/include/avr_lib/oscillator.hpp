#pragma once

#include <etl/optional.h>

#ifndef PLATFORM_attiny84a
    #warning "SPI Master transfer doesn't implemented for this platform"
#else


class Oscillator {
public:
    enum class WAVEFORM {
        SQUARE,
        SINE
    };

    explicit Oscillator(WAVEFORM waveform = WAVEFORM::SINE, float frequency = 440.0);

    void setWaveform(WAVEFORM waveform);

    void setFrequency(float frequency);

    void start();

    void stop();

private:
    bool is_active_ = false;
    WAVEFORM waveform_;
    float frequency_;
    float sample_rate_;


    void init();
};

#endif
