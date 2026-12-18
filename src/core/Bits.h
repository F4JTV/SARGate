// SPDX-License-Identifier: GPL-3.0-or-later
// Bit helpers for the 144-bit first-generation Cospas-Sarsat message.
//
// Bit numbers follow C/S T.001 and are 1-based everywhere in this project:
// bit 1 is the first bit-sync bit, bit 25 the format flag, bit 144 the last
// BCH-2 bit. Frame144[0] holds bit 1.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace sargate::core {

using Frame144 = std::array<uint8_t, 144>;

inline uint32_t bitsValue(const Frame144 &b, int first, int last)
{
    uint32_t v = 0;
    for (int i = first; i <= last; ++i)
        v = (v << 1) | (b[static_cast<size_t>(i - 1)] & 1u);
    return v;
}

inline uint64_t bitsValue64(const Frame144 &b, int first, int last)
{
    uint64_t v = 0;
    for (int i = first; i <= last; ++i)
        v = (v << 1) | (b[static_cast<size_t>(i - 1)] & 1u);
    return v;
}

inline void setBits(Frame144 &b, int first, int last, uint64_t value)
{
    for (int i = last; i >= first; --i) {
        b[static_cast<size_t>(i - 1)] = static_cast<uint8_t>(value & 1u);
        value >>= 1;
    }
}

inline std::string bitsString(const Frame144 &b, int first, int last)
{
    std::string s;
    s.reserve(static_cast<size_t>(last - first + 1));
    for (int i = first; i <= last; ++i)
        s.push_back(b[static_cast<size_t>(i - 1)] ? '1' : '0');
    return s;
}

// Hex of bits first..last; the bit count is padded with zeros on the right
// to a multiple of 4.
inline std::string bitsHex(const Frame144 &b, int first, int last)
{
    static const char *digits = "0123456789ABCDEF";
    std::string s;
    for (int i = first; i <= last; i += 4) {
        unsigned nibble = 0;
        for (int j = 0; j < 4; ++j) {
            const int bit = i + j;
            nibble = (nibble << 1) | (bit <= last ? (b[static_cast<size_t>(bit - 1)] & 1u) : 0u);
        }
        s.push_back(digits[nibble]);
    }
    return s;
}

} // namespace sargate::core
