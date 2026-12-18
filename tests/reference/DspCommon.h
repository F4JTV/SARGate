// SPDX-License-Identifier: GPL-3.0-or-later
// Common DSP helpers shared by all signal generators.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sargen::dsp {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

// Interleaved 8-bit I/Q samples, the native HackRF format (cs8).
using IqBuffer = std::vector<int8_t>;

inline int8_t toInt8(double v)
{
    const double s = std::lround(v * 127.0);
    if (s > 127.0)
        return 127;
    if (s < -127.0)
        return -127;
    return static_cast<int8_t>(s);
}

// A piecewise-constant level that starts at time t0 (seconds).
struct LevelSegment {
    double t0 = 0.0;
    double level = 0.0;
};

// Renders a sequence of level segments at sample rate fs.
// Each step between two segments is smoothed with a raised-cosine
// transition of duration riseTime centred on the step instant.
// endTime is the time at which the last segment stops.
// Requirement: riseTime is shorter than the shortest segment.
std::vector<float> renderShapedLevels(const std::vector<LevelSegment> &segments,
                                      double endTime, double fs, double riseTime);

// Phase-continuous FM of a baseband signal: instantaneous frequency is
// deviationHz * baseband[n]. Output is constant-envelope cs8 at full scale.
IqBuffer frequencyModulate(const std::vector<float> &baseband, double fs, double deviationHz,
                           double amplitude = 1.0);

// Phase modulation: phase is phaseRad * baseband[n].
IqBuffer phaseModulate(const std::vector<float> &baseband, double phaseRad,
                       double amplitude = 1.0);

// 16-bit PCM mono WAV image (header + data). Samples are clipped to [-1, 1].
std::vector<uint8_t> encodeWav16(const std::vector<float> &samples, int sampleRate);
bool writeWav16(const char *path, const std::vector<float> &samples, int sampleRate);

// Writes raw interleaved cs8 IQ (hackrf_transfer -t format).
bool writeCs8(const char *path, const IqBuffer &iq);

// Fast sine look-up table with linear interpolation; phase in cycles.
class SineTable
{
public:
    SineTable();
    float sinCycles(double phaseCycles) const
    {
        double x = phaseCycles - std::floor(phaseCycles);
        const double pos = x * kSize;
        const int i = static_cast<int>(pos);
        const float frac = static_cast<float>(pos - i);
        return m_table[i] + (m_table[i + 1] - m_table[i]) * frac;
    }

private:
    static constexpr int kSize = 8192;
    float m_table[kSize + 1];
};

const SineTable &sineTable();

} // namespace sargen::dsp
