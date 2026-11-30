#pragma once

#include "board.hpp"

namespace scope {
// Analyze an entire capture (160 ms at 100 kHz), then pick a shorter window to draw.
inline constexpr unsigned sampleCount = 16'000;
inline constexpr unsigned adcMax = 4095;          // Largest unsigned 12-bit code.
inline constexpr unsigned analogSupplyMv = 3300;  // Nominal ADC reference. Use measured VDDA for calibration.
inline constexpr unsigned inputFullScaleMv = 5000; // Top of the displayed voltage scale, before the divider.

constexpr unsigned inputMillivolts(uint16_t raw) {
    // First scale the code to the voltage at PA0: raw * VDDA / 4095.
    // The divider passes 10 / (6.8 + 10) of the input, so undo it with 168 / 100.
    // Combine both operations and add half the denominator to round once, in mV.
    constexpr unsigned denominator = adcMax * 100;
    return (static_cast<uint32_t>(raw) * analogSupplyMv * 168 + denominator / 2) /
        denominator;
}

struct Frame {
    unsigned start;       // Index of the first displayed sample in the capture.
    unsigned samples;     // Number of samples in the displayed window.
    unsigned frequencyHz; // Estimate from the whole capture, or 0 if unavailable.
    bool triggered;       // The window starts on a confirmed rising edge.
};

inline Frame selectFrame(const uint16_t (&data)[sampleCount]) {
    // This trigger is a software choice of where to start the picture. The
    // timer has already acquired the entire block at a fixed sample rate.
    // Find the observed range so the edge thresholds adapt to the signal's
    // amplitude and DC offset.
    unsigned minimum = adcMax;
    unsigned maximum = 0;
    for (const unsigned reading : data) {
        if (reading < minimum) minimum = reading;
        if (reading > maximum) maximum = reading;
    }

    // Start with a free-running 20 ms window. A nearly flat block (span under
    // 24 ADC counts) has too little variation for this edge detector.
    constexpr unsigned samplesPerMs = board::sampleHz / 1'000;
    Frame frame{0, 20 * samplesPerMs, 0, false};
    const auto span = maximum - minimum;
    if (span < 24) return frame;

    // Require a low-to-high excursion across two thresholds (hysteresis).
    // Once armed at low, remember the latest midpoint crossing. Count and
    // timestamp that crossing when the signal reaches high, then wait for low
    // again. Small fluctuations near the midpoint cannot by themselves add edges.
    const auto middle = minimum + span / 2;
    const auto hysteresis = span / 12 + 2;
    const auto low = middle - hysteresis;
    const auto high = middle + hysteresis;
    bool armed = data[0] <= low;
    unsigned crossing = 0;
    unsigned first = 0;
    unsigned last = 0;
    unsigned edges = 0;
    for (unsigned i = 1; i < sampleCount; ++i) {
        if (data[i] <= low) armed = true;
        if (!armed) continue;
        if (data[i - 1] < middle && data[i] >= middle) crossing = i;
        if (data[i] >= high) {
            if (edges == 0) first = crossing;
            last = crossing;
            ++edges;
            armed = false;
        }
    }
    if (edges < 2) return frame; // Two rising edges are needed to measure one period.

    // N rising edges span N - 1 periods. Timing them together reduces the
    // effect of locating each edge only to the resolution of one sample.
    // Hz = periods * samples/second / elapsed samples, rounded to a whole Hz.
    const auto elapsed = last - first;
    const auto periods = edges - 1;
    frame.frequencyHz = (board::sampleHz * periods + elapsed / 2) / elapsed;
    // Pick the shortest preset that can show roughly two periods, or use 100 ms
    // if no preset is long enough. Cross-multiply to keep fractional periods.
    // For example, at 500 Hz two periods take 4 ms, so the 5 ms preset wins.
    constexpr unsigned windowsMs[] = {1, 2, 5, 10, 20, 50, 100};
    for (const auto ms : windowsMs) {
        frame.samples = ms * samplesPerMs;
        // Allow one sample of quantization at the edge of a time range.
        if ((frame.samples + 1) * periods >= 2 * elapsed) break;
    }
    // Use the first confirmed edge only if the whole window fits after it.
    // A late first edge keeps the window at index 0 (FREE) and retains the Hz estimate.
    if (first + frame.samples <= sampleCount) {
        frame.start = first;
        frame.triggered = true;
    }
    return frame;
}
}
