// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes a WAV recording (8/16/24/32-bit PCM or float, mono or stereo) with
// the SARGate demodulator and prints every frame, with the position as
// SARGate reads it and as the SARGen reference decoder reads it.
//
//   sargate_decode_wav recording.wav
#include "../src/core/Demod406.h"
#include "../src/core/Message406.h"
#include "reference/Cospas406.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace sargate::core;

namespace {

uint32_t le32(const unsigned char *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
uint16_t le16(const unsigned char *p)
{
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

bool readWav(const char *path, std::vector<float> &out, int &rate)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
        return false;
    int format = 0, channels = 0, bits = 0;
    size_t pos = 12;
    while (pos + 8 <= d.size()) {
        const uint32_t len = le32(&d[pos + 4]);
        const unsigned char *body = &d[pos + 8];
        if (std::memcmp(&d[pos], "fmt ", 4) == 0 && len >= 16) {
            format = le16(body);
            channels = le16(body + 2);
            rate = static_cast<int>(le32(body + 4));
            bits = le16(body + 14);
            if (format == 0xFFFE && len >= 26)
                format = le16(body + 24); // WAVE_FORMAT_EXTENSIBLE sub-format
        } else if (std::memcmp(&d[pos], "data", 4) == 0 && channels > 0 && bits > 0) {
            const size_t bytes = std::min<size_t>(len, d.size() - pos - 8);
            const int bps = bits / 8;
            const size_t frames = bytes / static_cast<size_t>(bps * channels);
            out.resize(frames);
            for (size_t i = 0; i < frames; ++i) {
                const unsigned char *s = body + i * static_cast<size_t>(bps * channels); // first channel
                float v = 0.0f;
                if (format == 3 && bits == 32) {
                    std::memcpy(&v, s, 4);
                } else if (bits == 8) {
                    v = (s[0] - 128) / 128.0f;
                } else if (bits == 16) {
                    v = static_cast<int16_t>(le16(s)) / 32768.0f;
                } else if (bits == 24) {
                    int32_t x = s[0] | (s[1] << 8) | (s[2] << 16);
                    if (x & 0x800000)
                        x -= 0x1000000;
                    v = x / 8388608.0f;
                } else if (bits == 32) {
                    v = static_cast<int32_t>(le32(s)) / 2147483648.0f;
                }
                out[i] = v;
            }
            return true;
        }
        pos += 8 + len + (len & 1);
    }
    return false;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s recording.wav\n", argv[0]);
        return 2;
    }
    std::vector<float> audio;
    int rate = 0;
    if (!readWav(argv[1], audio, rate) || rate < 8000) {
        std::fprintf(stderr, "cannot read %s (PCM or float WAV, >= 8 kHz)\n", argv[1]);
        return 2;
    }
    std::printf("%s: %d Hz, %.2f s\n", argv[1], rate, audio.size() / static_cast<double>(rate));

    Demodulator406 demod(rate);
    demod.process(audio.data(), audio.size());
    demod.flush();
    const auto frames = demod.takeFrames();
    for (const DecodedFrame &f : frames) {
        const Beacon406 b = parse406(f.bits, f.selfTest);
        std::printf("\n%.3f s  %s  BCH %d+%d  chains 0x%X%s\n", f.time, chainName(f.chain), f.bch1Corrected,
                    f.bch2Corrected, f.chainMask, f.selfTest ? "  SELF-TEST" : "");
        std::printf("  message  %s\n  hex id   %s\n  %s - %s\n", b.hexMessage.c_str(), b.hexId15.c_str(),
                    b.protocolName.c_str(), b.identification.c_str());
        if (b.hasPosition) {
            std::array<uint8_t, 144> raw{};
            for (size_t i = 0; i < 144; ++i)
                raw[i] = f.bits[i];
            double rlat = 0.0, rlon = 0.0;
            sargen::dsp::decode406Position(raw, rlat, rlon);
            std::printf("  SARGate  %.6f %.6f   %s %s\n", b.latitude, b.longitude, formatLatitude(b.latitude).c_str(),
                        formatLongitude(b.longitude).c_str());
            std::printf("  SARGen   %.6f %.6f   %s %s\n", rlat, rlon, sargen::dsp::formatDms(rlat, true).c_str(),
                        sargen::dsp::formatDms(rlon, false).c_str());
        } else {
            std::printf("  no encoded position\n");
        }
    }
    std::printf("\n%zu frame(s)\n", frames.size());
    return frames.empty() ? 1 : 0;
}
