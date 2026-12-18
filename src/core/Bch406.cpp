// SPDX-License-Identifier: GPL-3.0-or-later
#include "Bch406.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace sargate::core::bch406 {

namespace {

// Generators with their leading term (C/S T.001 Annex B).
// g1(x) = x^21+x^18+x^17+x^15+x^14+x^12+x^11+x^8+x^7+x^6+x^5+x+1
constexpr uint32_t kGen1 = 0b1001101101100111100011u;
constexpr int kDeg1 = 21;
// g2(x) = x^12+x^10+x^8+x^5+x^4+x^3+1
constexpr uint32_t kGen2 = 0b1010100111001u;
constexpr int kDeg2 = 12;

struct Code {
    int first;    // first bit of the codeword (1-based)
    int length;   // codeword length in bits
    uint32_t gen;
    int deg;
    int capability;
};

constexpr Code kCode1{25, 82, kGen1, kDeg1, 3};
constexpr Code kCode2{107, 38, kGen2, kDeg2, 2};

uint32_t remainder(const Frame144 &bits, const Code &c)
{
    uint32_t reg = 0;
    const uint32_t top = 1u << c.deg;
    for (int i = 0; i < c.length; ++i) {
        reg = (reg << 1) | (bits[static_cast<size_t>(c.first - 1 + i)] & 1u);
        if (reg & top)
            reg ^= c.gen;
    }
    return reg;
}

// Error patterns indexed by syndrome; positions are offsets in the codeword.
struct Pattern {
    uint8_t weight = 0;
    uint8_t pos[3] = {0, 0, 0};
};

class SyndromeTable
{
public:
    explicit SyndromeTable(const Code &c) : m_code(c)
    {
        // Syndrome of a single error at codeword offset i: x^(n-1-i) mod g.
        std::vector<uint32_t> single(static_cast<size_t>(c.length));
        for (int i = 0; i < c.length; ++i) {
            uint32_t reg = 0;
            const uint32_t top = 1u << c.deg;
            for (int k = 0; k < c.length; ++k) {
                reg = (reg << 1) | (k == i ? 1u : 0u);
                if (reg & top)
                    reg ^= c.gen;
            }
            single[static_cast<size_t>(i)] = reg;
        }
        const int n = c.length;
        size_t expected = static_cast<size_t>(n);
        expected += static_cast<size_t>(n) * static_cast<size_t>(n - 1) / 2;
        if (c.capability >= 3)
            expected += static_cast<size_t>(n) * (n - 1) * (n - 2) / 6;
        m_map.reserve(expected * 2);
        for (int a = 0; a < n; ++a) {
            const uint32_t sa = single[static_cast<size_t>(a)];
            add(sa, Pattern{1, {static_cast<uint8_t>(a), 0, 0}});
            for (int b = a + 1; b < n; ++b) {
                const uint32_t sab = sa ^ single[static_cast<size_t>(b)];
                add(sab, Pattern{2, {static_cast<uint8_t>(a), static_cast<uint8_t>(b), 0}});
                if (c.capability < 3)
                    continue;
                for (int d = b + 1; d < n; ++d)
                    add(sab ^ single[static_cast<size_t>(d)],
                        Pattern{3, {static_cast<uint8_t>(a), static_cast<uint8_t>(b),
                                    static_cast<uint8_t>(d)}});
            }
        }
    }

    const Pattern *find(uint32_t syndrome) const
    {
        const auto it = m_map.find(syndrome);
        return it == m_map.end() ? nullptr : &it->second;
    }

private:
    void add(uint32_t s, const Pattern &p)
    {
        // A t-error-correcting code has distinct syndromes for every pattern
        // of weight <= t; keep the lightest one anyway.
        auto it = m_map.find(s);
        if (it == m_map.end() || it->second.weight > p.weight)
            m_map[s] = p;
    }

    Code m_code;
    std::unordered_map<uint32_t, Pattern> m_map;
};

const SyndromeTable &table1()
{
    static const SyndromeTable t(kCode1);
    return t;
}

const SyndromeTable &table2()
{
    static const SyndromeTable t(kCode2);
    return t;
}

BchResult correct(Frame144 &bits, int maxErrors, const Code &c, const SyndromeTable &table)
{
    BchResult r;
    const uint32_t s = remainder(bits, c);
    if (s == 0) {
        r.ok = true;
        return r;
    }
    const int limit = std::clamp(maxErrors, 0, c.capability);
    if (limit == 0)
        return r;
    const Pattern *p = table.find(s);
    if (!p || p->weight > limit)
        return r;
    for (int i = 0; i < p->weight; ++i)
        bits[static_cast<size_t>(c.first - 1 + p->pos[i])] ^= 1u;
    r.ok = remainder(bits, c) == 0;
    r.corrected = p->weight;
    return r;
}

void encodeCode(Frame144 &bits, const Code &c)
{
    const int nData = c.length - c.deg;
    uint32_t reg = 0;
    const uint32_t top = 1u << c.deg;
    for (int i = 0; i < nData + c.deg; ++i) {
        const uint32_t in = i < nData ? (bits[static_cast<size_t>(c.first - 1 + i)] & 1u) : 0u;
        reg = (reg << 1) | in;
        if (reg & top)
            reg ^= c.gen;
    }
    for (int i = 0; i < c.deg; ++i)
        bits[static_cast<size_t>(c.first - 1 + nData + i)] =
            static_cast<uint8_t>((reg >> (c.deg - 1 - i)) & 1u);
}

} // namespace

uint32_t syndrome1(const Frame144 &bits)
{
    return remainder(bits, kCode1);
}

uint32_t syndrome2(const Frame144 &bits)
{
    return remainder(bits, kCode2);
}

BchResult correct1(Frame144 &bits, int maxErrors)
{
    return correct(bits, maxErrors, kCode1, table1());
}

BchResult correct2(Frame144 &bits, int maxErrors)
{
    return correct(bits, maxErrors, kCode2, table2());
}

void encode(Frame144 &bits, bool longMessage)
{
    encodeCode(bits, kCode1);
    if (longMessage)
        encodeCode(bits, kCode2);
}

} // namespace sargate::core::bch406
