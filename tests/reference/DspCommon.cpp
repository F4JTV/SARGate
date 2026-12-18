// SPDX-License-Identifier: GPL-3.0-or-later
#include "DspCommon.h"

#include <algorithm>
#include <cstdio>

namespace sargen::dsp {

SineTable::SineTable()
{
    for (int i = 0; i <= kSize; ++i)
        m_table[i] = static_cast<float>(std::sin(kTwoPi * static_cast<double>(i) / kSize));
}

const SineTable &sineTable()
{
    static const SineTable table;
    return table;
}

std::vector<float> renderShapedLevels(const std::vector<LevelSegment> &segments,
                                      double endTime, double fs, double riseTime)
{
    std::vector<float> out;
    if (segments.empty() || endTime <= segments.front().t0 || fs <= 0.0)
        return out;

    const double start = segments.front().t0;
    const size_t total = static_cast<size_t>(std::llround((endTime - start) * fs));
    out.resize(total);

    const SineTable &tab = sineTable();
    const double halfRise = riseTime * 0.5;
    size_t seg = 0; // index of the segment that contains time t (ignoring smoothing)

    for (size_t n = 0; n < total; ++n) {
        const double t = start + static_cast<double>(n) / fs;
        while (seg + 1 < segments.size() && t >= segments[seg + 1].t0)
            ++seg;

        double v = segments[seg].level;

        if (halfRise > 0.0) {
            // Closest step: either the one at the start of this segment or the next one.
            if (seg > 0) {
                const double tb = segments[seg].t0;
                if (t - tb < halfRise) {
                    const double a = segments[seg - 1].level;
                    const double b = segments[seg].level;
                    const double x = (t - tb + halfRise) / riseTime; // 0..1
                    v = a + (b - a) * 0.5 * (1.0 - tab.sinCycles(0.5 * x + 0.25)); // cos(pi x)
                }
            }
            if (seg + 1 < segments.size()) {
                const double tb = segments[seg + 1].t0;
                if (tb - t < halfRise) {
                    const double a = segments[seg].level;
                    const double b = segments[seg + 1].level;
                    const double x = (t - tb + halfRise) / riseTime; // 0..1
                    v = a + (b - a) * 0.5 * (1.0 - tab.sinCycles(0.5 * x + 0.25)); // cos(pi x)
                }
            }
        }
        out[n] = static_cast<float>(v);
    }
    return out;
}

IqBuffer frequencyModulate(const std::vector<float> &baseband, double fs, double deviationHz,
                           double amplitude)
{
    // Phase kept in cycles; sine/cosine from the interpolated table (error
    // ~1e-7, far below the 8-bit output resolution) so that the hot loop does
    // not depend on libm performance.
    const SineTable &tab = sineTable();
    IqBuffer iq(baseband.size() * 2);
    double phase = 0.0;
    const double k = deviationHz / fs;
    for (size_t n = 0; n < baseband.size(); ++n) {
        iq[2 * n] = toInt8(amplitude * tab.sinCycles(phase + 0.25));
        iq[2 * n + 1] = toInt8(amplitude * tab.sinCycles(phase));
        phase += k * baseband[n];
        phase -= std::floor(phase);
    }
    return iq;
}

IqBuffer phaseModulate(const std::vector<float> &baseband, double phaseRad, double amplitude)
{
    const SineTable &tab = sineTable();
    const double k = phaseRad / kTwoPi;
    IqBuffer iq(baseband.size() * 2);
    for (size_t n = 0; n < baseband.size(); ++n) {
        const double ph = k * baseband[n];
        iq[2 * n] = toInt8(amplitude * tab.sinCycles(ph + 0.25));
        iq[2 * n + 1] = toInt8(amplitude * tab.sinCycles(ph));
    }
    return iq;
}

namespace {
void putLe16(std::vector<uint8_t> &v, uint16_t x)
{
    v.push_back(static_cast<uint8_t>(x & 0xff));
    v.push_back(static_cast<uint8_t>((x >> 8) & 0xff));
}
void putLe32(std::vector<uint8_t> &v, uint32_t x)
{
    for (int i = 0; i < 4; ++i)
        v.push_back(static_cast<uint8_t>((x >> (8 * i)) & 0xff));
}
void putTag(std::vector<uint8_t> &v, const char *tag)
{
    v.insert(v.end(), tag, tag + 4);
}
} // namespace

std::vector<uint8_t> encodeWav16(const std::vector<float> &samples, int sampleRate)
{
    std::vector<uint8_t> out;
    const uint32_t dataBytes = static_cast<uint32_t>(samples.size() * 2);
    out.reserve(44 + dataBytes);
    putTag(out, "RIFF");
    putLe32(out, 36 + dataBytes);
    putTag(out, "WAVE");
    putTag(out, "fmt ");
    putLe32(out, 16);
    putLe16(out, 1); // PCM
    putLe16(out, 1); // mono
    putLe32(out, static_cast<uint32_t>(sampleRate));
    putLe32(out, static_cast<uint32_t>(sampleRate) * 2);
    putLe16(out, 2);
    putLe16(out, 16);
    putTag(out, "data");
    putLe32(out, dataBytes);
    for (float f : samples) {
        const float s = std::clamp(f, -1.0f, 1.0f);
        putLe16(out, static_cast<uint16_t>(static_cast<int16_t>(std::lround(s * 32767.0f))));
    }
    return out;
}

bool writeWav16(const char *path, const std::vector<float> &samples, int sampleRate)
{
    const auto bytes = encodeWav16(samples, sampleRate);
    std::FILE *f = std::fopen(path, "wb");
    if (!f)
        return false;
    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return std::fclose(f) == 0 && ok;
}

bool writeCs8(const char *path, const IqBuffer &iq)
{
    std::FILE *f = std::fopen(path, "wb");
    if (!f)
        return false;
    const bool ok = std::fwrite(iq.data(), 1, iq.size(), f) == iq.size();
    return std::fclose(f) == 0 && ok;
}

} // namespace sargen::dsp
