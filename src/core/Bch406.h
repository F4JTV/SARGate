// SPDX-License-Identifier: GPL-3.0-or-later
// BCH error detection and correction of the first-generation 406 MHz message
// (C/S T.001 Annex B):
//   BCH-1: shortened BCH(82,61) over bits 25-106, corrects up to 3 errors.
//   BCH-2: shortened BCH(38,26) over bits 107-144, corrects up to 2 errors.
#pragma once

#include "Bits.h"

namespace sargate::core {

struct BchResult {
    bool ok = false;    // codeword valid after correction
    int corrected = 0;  // number of bits flipped
};

namespace bch406 {

// Remainder (syndrome) of the codeword; 0 means no detected error.
uint32_t syndrome1(const Frame144 &bits);
uint32_t syndrome2(const Frame144 &bits);

// Corrects in place when the error pattern has at most maxErrors bits.
// maxErrors is clamped to the code capability (3 for BCH-1, 2 for BCH-2).
// The frame is left untouched when the result is not ok.
BchResult correct1(Frame144 &bits, int maxErrors);
BchResult correct2(Frame144 &bits, int maxErrors);

// Computes the parity bits 86-106 (and 133-144 for a long message).
// Used by the tests to build reference frames.
void encode(Frame144 &bits, bool longMessage);

} // namespace bch406
} // namespace sargate::core
