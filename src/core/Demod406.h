// SPDX-License-Identifier: GPL-3.0-or-later
// 406 MHz first-generation beacon demodulator working on receiver audio.
//
// Three demodulation chains run in parallel on the same audio, so the user
// does not have to know how the receiver presents the signal:
//
//   FM Biphase-L, NFM audio   Biphase-L carried on frequency (SARGen "FM",
//                             dec406-style exercise signal) received with an
//                             NFM receiver: the audio is the Biphase-L wave.
//   PM +/-1.1 rad, NFM audio  Standard T.001 phase modulation received with an
//                             NFM receiver: the discriminator gives the
//                             derivative of the phase, which is integrated.
//   PM +/-1.1 rad, USB audio  Standard signal received in USB/SSB: the carrier
//                             is a tone in the audio, tracked by a PLL.
//
// (FM Biphase-L with its +/-2 kHz deviation does not fit in an SSB filter,
// so there is no "FM Biphase-L, USB audio" chain.)
//
// Each chain recovers the half-bit clock with a DPLL, slices the bits under
// both half-bit pairings and both polarities, looks for the 24-bit sync
// (normal and self-test), then checks and corrects BCH-1/BCH-2. Frames decoded
// by several chains are merged.
#pragma once

#include "Bits.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace sargate::core {

enum class Chain : int { FmBiphaseNfm = 0, PmNfm = 1, PmUsb = 2 };
constexpr int kChainCount = 3;

const char *chainName(int chain);

struct DecodedFrame {
    Frame144 bits{};        // corrected message; bits 113-144 are 0 for a short message
    bool longMessage = true;
    bool selfTest = false;
    double time = 0.0;      // stream time (s) at the end of the frame
    unsigned chainMask = 0; // chains that decoded this frame
    int chain = 0;          // chain with the best eye opening
    bool inverted = false;  // audio polarity was inverted
    int bch1Corrected = 0;
    int bch2Corrected = 0;
    double qualityDb = 0.0; // eye-opening estimate of the soft bits
};

struct DecoderLimits {
    // Corrections accepted. Above these values the false-decode rate on noise
    // becomes noticeable, so they are lower than the codes' capability.
    int bch1Long = 2;
    int bch2Long = 1;
    int totalLong = 2; // BCH-1 + BCH-2
    int bch1Short = 1;
};

class Demodulator406
{
public:
    explicit Demodulator406(double inputRate, DecoderLimits limits = {});
    ~Demodulator406();
    Demodulator406(const Demodulator406 &) = delete;
    Demodulator406 &operator=(const Demodulator406 &) = delete;

    double inputRate() const;
    double internalRate() const;

    void setChainEnabled(int chain, bool enabled);
    bool chainEnabled(int chain) const;

    void reset();
    // Mono samples, nominally in [-1, 1] (the level does not matter).
    void process(const float *samples, size_t count);
    // Releases frames still waiting for duplicates (end of a recording).
    void flush();
    std::vector<DecodedFrame> takeFrames();

    double streamTime() const;
    uint64_t syncCount(int chain) const;
    uint64_t rejectedCount() const;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace sargate::core
