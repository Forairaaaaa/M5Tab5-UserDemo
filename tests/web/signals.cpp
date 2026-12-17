#include <web/signals.h>
#include <cmath>
#include <cstdio>

using tab5::web::Signals;

static bool power()
{
    Signals signals(42);
    Signals::Power previous;
    float max_v = 0, min_v = 9, max_a = -1, min_a = 0;
    // Two minutes at full brightness, crossing the millisecond counter rollover.
    uint32_t now = 0xfffff000u;
    for (int i = 0; i < 1200; ++i, now += 100) {
        const auto sample = signals.power(now, 100);
        if (std::abs(sample.voltage - previous.voltage) > 0.003f ||
            std::abs(sample.current - previous.current) > 0.005f)
            return false;
        max_v    = std::max(max_v, sample.voltage);
        min_v    = std::min(min_v, sample.voltage);
        max_a    = std::max(max_a, sample.current);
        min_a    = std::min(min_a, sample.current);
        previous = sample;
    }
    std::printf("Full backlight %.3f to %.3f V, %.3f to %.3f A\n", min_v, max_v, min_a, max_a);
    if (min_v < 7.84f || max_v > 7.88f || max_v - min_v < 0.01f || min_a < -0.50f || max_a > -0.46f ||
        max_a - min_a < 0.02f)
        return false;

    // Opening a panel suspends sampling. A long pause must not turn a load change into a step.
    now += 60000;
    const auto first = signals.power(now, 20);
    if (std::abs(first.current - previous.current) > 0.025f) return false;
    auto dim = first;
    for (int i = 0; i < 60; ++i) dim = signals.power(now += 100, 20);
    return dim.current > -0.35f && dim.current < -0.29f && dim.voltage > previous.voltage;
}

static bool audio()
{
    Signals signals(42);
    std::vector<int16_t> samples;
    signals.capture(samples, 4, 80, false, 0);
    if (samples.size() != 192 * 4) return false;
    const auto first = samples;
    signals.capture(samples, 4, 80, false, 0);
    if (samples == first) return false;

    // Check continuity at the block boundary and the interleaved channel layout.
    Signals reference(42);
    std::vector<int16_t> joined;
    reference.capture(joined, 8, 80, false, 0);
    if (joined.size() != 2 * first.size() || !std::equal(first.begin(), first.end(), joined.begin()) ||
        !std::equal(samples.begin(), samples.end(), joined.begin() + first.size()))
        return false;

    int different = 0;
    for (size_t i = 0; i < joined.size(); i += 4) different += joined[i] != joined[i + 2];
    if (different < 350) return false;
    auto amplitude = [&](int channel) {
        double sum = 0;
        for (size_t i = channel; i < samples.size(); i += 4) sum += std::abs(int(samples[i]));
        return sum / (samples.size() / 4);
    };
    signals.capture(samples, 100, 80, false, 0);
    const double idle = amplitude(1), left = amplitude(0);
    if (idle < 300 || left < 1000 || amplitude(2) < 1000 || amplitude(3) < 1000) return false;
    signals.capture(samples, 100, 80, true, 60);
    if (amplitude(0) < 1.5 * left || amplitude(1) < 3 * idle) return false;
    const double playing = amplitude(1);
    signals.capture(samples, 100, 20, false, 100);
    return amplitude(1) > 1.3 * playing;
}

int main()
{
    if (!power()) return 1;
    if (!audio()) return 2;
}
