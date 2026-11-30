#include "board.hpp"
#include "display.hpp"
#include "scope.hpp"

namespace {
// Screen coordinates increase rightward and downward from the upper-left corner.
// Leave space to the left for voltage labels and below the plot for VPP and trigger status.
constexpr int plotLeft = 19;
constexpr int plotTop = 12;
constexpr int plotBottom = 114;
constexpr int plotWidth = display::width - plotLeft;

// RGB565 stores a pixel in 16 bits (5 red, 6 green, 5 blue).
constexpr uint16_t background = 0x0000;
constexpr uint16_t grid = 0x2945;
constexpr uint16_t trace = 0x07E0;
constexpr uint16_t textColor = 0x03FF;

// The DMA capture uses 32,000 bytes. Keep one 320-byte pixel row in SRAM
// because the full 40,960-byte image plus the capture would exceed the 64 KiB
// SRAM budget. The TFT controller stores the pixels it receives.
alignas(4) uint16_t samples[scope::sampleCount];
uint16_t row[display::width];

// The trace occupies one inclusive vertical segment at each plot x coordinate.
struct Column {
    uint8_t top;
    uint8_t bottom;
};
Column columns[plotWidth];

struct Glyph {
    char character;
    uint8_t strokes[5]; // Five columns, with the top pixel in bit zero.
};
// A compact 5-by-7 bitmap font for the characters used by the on-screen labels.
constexpr Glyph font[] = {
    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}},
    {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}},
    {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}},
    {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}},
    {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}},
    {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},
    {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}},
    {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
    {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {'m', {0x7C, 0x04, 0x18, 0x04, 0x78}},
    {'s', {0x48, 0x54, 0x54, 0x54, 0x24}},
    {'z', {0x44, 0x64, 0x54, 0x4C, 0x44}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}},
    {'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
};

void drawTextRow(int x, int glyphRow, const char* text) {
    // A row outside the glyph's seven pixels has nothing to draw. Test the
    // corresponding bit in each of its five columns and leave a one-pixel gap.
    // Spaces simply advance x. Callers place the labels within the row buffer.
    if (glyphRow < 0 || glyphRow >= 7) return;
    for (; *text != '\0'; ++text, x += 6) {
        for (const auto& glyph : font) {
            if (glyph.character != *text) continue;
            for (int column = 0; column < 5; ++column) {
                if ((glyph.strokes[column] >> glyphRow) & 1) {
                    row[x + column] = textColor;
                }
            }
            break;
        }
    }
}

// The formatting helpers return the new terminator so calls can be chained.
// Each caller provides enough room for its complete label and the terminator.
char* append(char* out, const char* text) {
    while (*text) *out++ = *text++;
    *out = '\0';
    return out;
}

char* appendNumber(char* out, unsigned value) {
    // Modulo 10 extracts the least significant digit first. Store the digits
    // temporarily, then copy them in display order. The do loop handles zero.
    char reverse[10];
    unsigned count = 0;
    do {
        reverse[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value);
    while (count) *out++ = reverse[--count];
    *out = '\0';
    return out;
}

uint8_t voltsToY(unsigned raw) {
    // Scale the reconstructed input voltage onto the plot's fixed 0-5 V range.
    // Round to the nearest pixel and subtract from plotBottom so higher volts
    // appear higher on screen. Clamping here only affects the plotted height.
    auto mv = scope::inputMillivolts(static_cast<uint16_t>(raw));
    if (mv > scope::inputFullScaleMv) mv = scope::inputFullScaleMv;
    const auto pixels = (mv * (plotBottom - plotTop) + scope::inputFullScaleMv / 2) /
        scope::inputFullScaleMv;
    return static_cast<uint8_t>(plotBottom - pixels);
}

unsigned prepareTrace(const scope::Frame& frame) {
    unsigned minimum = scope::adcMax;
    unsigned maximum = 0;
    auto previousY = voltsToY(samples[frame.start]);
    for (unsigned x = 0; x < plotWidth; ++x) {
        // Divide the selected sample window into adjacent [begin, end) intervals.
        // When there are more columns than samples, begin can equal end. Reuse
        // samples[begin] for that column so every column has a value.
        const auto begin = frame.start + x * frame.samples / plotWidth;
        const auto end = frame.start + (x + 1) * frame.samples / plotWidth;
        unsigned lo = samples[begin];
        unsigned hi = lo;
        for (auto i = begin + 1; i < end; ++i) {
            if (samples[i] < lo) lo = samples[i];
            if (samples[i] > hi) hi = samples[i];
        }
        if (lo < minimum) minimum = lo;
        if (hi > maximum) maximum = hi;

        // A vertical min-to-max segment preserves brief peaks when many samples
        // share a column. Extend it to the previous column's last sample so a
        // steep change stays connected even when each column has one sample.
        const auto top = voltsToY(hi);
        const auto bottom = voltsToY(lo);
        columns[x] = {top < previousY ? top : previousY,
                       bottom > previousY ? bottom : previousY};
        previousY = voltsToY(samples[end > begin ? end - 1 : begin]);
    }
    // VPP is the maximum minus the minimum in the displayed window. Use raw
    // readings here, so plot clipping and pixel rounding do not change VPP.
    return scope::inputMillivolts(static_cast<uint16_t>(maximum - minimum));
}

void draw(bool adcOk) {
    // Build the status labels once per frame. On a capture failure, show ADC ERR
    // and skip analysis of the partially filled or stale sample buffer.
    char timeText[12];
    timeText[0] = '\0';
    char freqText[16];
    freqText[0] = '\0';
    char amplitudeText[16];
    amplitudeText[0] = '\0';
    bool triggered = false;
    if (adcOk) {
        const auto frame = scope::selectFrame(samples);
        triggered = frame.triggered;
        const auto peakToPeak = prepareTrace(frame);
        // T is the full displayed window. There are sampleHz / 1000 samples per ms.
        append(appendNumber(append(timeText, "T "), frame.samples / (board::sampleHz / 1'000)), " ms");
        auto* frequency = append(freqText, "F ");
        if (frame.frequencyHz) {
            append(appendNumber(frequency, frame.frequencyHz), " Hz");
        } else {
            append(frequency, "-- Hz");
        }
        // Round mV to hundredths of a volt, then emit the two decimal digits
        // directly so the firmware can format VPP with integer arithmetic.
        const auto centivolts = (peakToPeak + 5) / 10;
        auto* v = appendNumber(append(amplitudeText, "VPP "), centivolts / 100);
        *v++ = '.';
        *v++ = static_cast<char>('0' + centivolts / 10 % 10);
        *v++ = static_cast<char>('0' + centivolts % 10);
        append(v, " V");
    } else {
        append(timeText, "ADC ERR");
    }

    // Stream the frame top to bottom. Each row gets a background, then the grid
    // and trace (trace wins where they overlap), then the text for that row.
    display::beginFrame();
    for (int y = 0; y < display::height; ++y) {
        for (auto& pixel : row) pixel = background;
        if (y >= plotTop && y <= plotBottom) {
            const auto gridY = y - plotTop; // Horizontal lines are spaced about 1 V apart.
            const bool horizontal = y == plotBottom || gridY == 0 ||
                gridY == 20 || gridY == 41 || gridY == 61 || gridY == 82;
            for (int x = 0; x < plotWidth; ++x) {
                const auto col = columns[x];
                if (adcOk && y >= col.top && y <= col.bottom) {
                    row[x + plotLeft] = trace;
                } else if (horizontal || x % 14 == 0) {
                    row[x + plotLeft] = grid;
                }
            }
        }
        drawTextRow(2, y - 2, timeText);
        drawTextRow(87, y - 2, freqText);
        drawTextRow(2, y - plotTop, "5V");
        drawTextRow(2, y - (plotBottom - 6), "0V");
        drawTextRow(2, y - 120, amplitudeText);
        if (adcOk) drawTextRow(112, y - 120, triggered ? "TRIG" : "FREE");
        display::writeRow(row);
    }
    display::endFrame();
}
}

int main() {
    // The display's reset delays use board::delay, so initialize SysTick first.
    board::init();
    display::init();
    // Capture one block, draw its frame, then repeat. TIM2 is stopped while the
    // display is being updated, leaving a gap between consecutive captures.
    for (;;) {
        draw(board::capture(samples, scope::sampleCount));
    }
}
