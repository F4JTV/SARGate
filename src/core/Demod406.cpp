// SPDX-License-Identifier: GPL-3.0-or-later
#include "Demod406.h"

#include "Bch406.h"
#include "Message406.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>

namespace sargate::core {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kBitRate = 400.0;

// ---------------------------------------------------------------------------
// Filters
// ---------------------------------------------------------------------------

struct Biquad {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    static Biquad lowpass(double fs, double fc, double q)
    {
        // RBJ audio EQ cookbook.
        Biquad f;
        const double w = 2.0 * kPi * fc / fs;
        const double alpha = std::sin(w) / (2.0 * q);
        const double c = std::cos(w);
        const double a0 = 1.0 + alpha;
        f.b0 = (1.0 - c) / 2.0 / a0;
        f.b1 = (1.0 - c) / a0;
        f.b2 = f.b0;
        f.a1 = -2.0 * c / a0;
        f.a2 = (1.0 - alpha) / a0;
        return f;
    }
    double run(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void clear() { z1 = z2 = 0.0; }
};

// Butterworth low-pass of order 2 * N.
template <int N>
struct Butterworth {
    std::array<Biquad, N> s;
    void init(double fs, double fc)
    {
        for (int k = 0; k < N; ++k) {
            const double theta = kPi * (2.0 * k + 1.0) / (4.0 * N);
            s[static_cast<size_t>(k)] = Biquad::lowpass(fs, fc, 1.0 / (2.0 * std::cos(theta)));
        }
    }
    double run(double x)
    {
        for (auto &b : s)
            x = b.run(x);
        return x;
    }
    void clear()
    {
        for (auto &b : s)
            b.clear();
    }
};

struct DcBlock {
    double r = 0.999, x1 = 0.0, y1 = 0.0;
    void init(double fs, double fc) { r = std::exp(-2.0 * kPi * fc / fs); }
    double run(double x)
    {
        const double y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
    void clear() { x1 = y1 = 0.0; }
};

struct LeakyIntegrator {
    double a = 0.99, y = 0.0;
    void init(double fs, double tau) { a = std::exp(-1.0 / (fs * tau)); }
    double run(double x)
    {
        y = a * y + x;
        return y;
    }
    void clear() { y = 0.0; }
};

// Analytic signal through a Blackman-windowed Hilbert FIR.
class Hilbert
{
public:
    void init(double fs)
    {
        // About 250 Hz transition at the low end.
        m_half = std::max(16, static_cast<int>(std::lround(fs / 125.0)));
        const int n = 2 * m_half + 1;
        m_taps.assign(static_cast<size_t>(n), 0.0);
        for (int k = -m_half; k <= m_half; ++k) {
            if (k % 2 == 0)
                continue;
            const double w = 0.42 + 0.5 * std::cos(kPi * k / (m_half + 1))
                             + 0.08 * std::cos(2.0 * kPi * k / (m_half + 1));
            m_taps[static_cast<size_t>(k + m_half)] = 2.0 / (kPi * k) * w;
        }
        m_buf.assign(static_cast<size_t>(2 * n), 0.0);
        m_pos = 0;
        m_len = n;
    }
    void clear()
    {
        std::fill(m_buf.begin(), m_buf.end(), 0.0);
        m_pos = 0;
    }
    // Returns the analytic sample delayed by m_half.
    void run(double x, double &re, double &im)
    {
        // Doubled ring buffer: the last m_len samples are contiguous.
        m_buf[static_cast<size_t>(m_pos)] = x;
        m_buf[static_cast<size_t>(m_pos + m_len)] = x;
        m_pos = (m_pos + 1) % m_len;
        const double *w = &m_buf[static_cast<size_t>(m_pos)]; // oldest .. newest
        double acc = 0.0;
        // w[j] is x[n - (m_len - 1 - j)]; its tap is m_taps[m_len - 1 - j],
        // i.e. lag k = m_half - j, non-zero for odd k only.
        for (int j = (m_half % 2 == 0) ? 1 : 0; j < m_len; j += 2)
            acc += m_taps[static_cast<size_t>(m_len - 1 - j)] * w[j];
        re = w[m_half];
        im = acc;
    }

private:
    std::vector<double> m_taps;
    std::vector<double> m_buf;
    int m_half = 16;
    int m_len = 33;
    int m_pos = 0;
};

// Residual-carrier PLL for PM received in USB: the beacon carrier (cos 1.1 =
// 45 % of the power) appears as a tone somewhere in the audio passband, and
// the phase error against it is the +/-1.1 rad modulation.
//
// Acquisition: a frequency-locked loop on the vector-averaged phase increment
// finds the tone during the 160 ms unmodulated carrier. Tracking: a type-2
// PLL (about 10 Hz natural frequency, well below the 200-800 Hz Biphase-L
// spectrum). The FLL alone is not enough during the data: when the receiver
// passband is not centred on the carrier the sidebands are unbalanced and
// bias it by tens of Hz, which the PLL integrator absorbs.
class CarrierPll
{
public:
    void init(double fs)
    {
        m_hilbert.init(fs);
        m_fllAlpha = 1.0 - std::exp(-1.0 / (fs * 0.020));
        m_lockAlpha = 1.0 - std::exp(-1.0 / (fs * 0.015));
        const double wn = 2.0 * kPi * 10.0 / fs;
        const double zeta = 0.707;
        m_kp = 2.0 * zeta * wn;
        m_ki = wn * wn;
        clear();
    }
    void clear()
    {
        m_hilbert.clear();
        m_prevRe = m_prevIm = 0.0;
        m_avgRe = m_avgIm = 0.0;
        m_theta = 0.0;
        m_w = 0.0;
        m_lock = 0.0;
        m_locked = false;
    }
    double run(double x)
    {
        double re = 0.0, im = 0.0;
        m_hilbert.run(x, re, im);
        // FLL estimate: average of z[n] * conj(z[n-1]), amplitude weighted.
        const double cr = re * m_prevRe + im * m_prevIm;
        const double ci = im * m_prevRe - re * m_prevIm;
        m_prevRe = re;
        m_prevIm = im;
        m_avgRe += m_fllAlpha * (cr - m_avgRe);
        m_avgIm += m_fllAlpha * (ci - m_avgIm);
        const double wFll = (m_avgRe == 0.0 && m_avgIm == 0.0) ? 0.0 : std::atan2(m_avgIm, m_avgRe);

        // Phase error against the NCO.
        const double c = std::cos(m_theta), s = std::sin(m_theta);
        const double er = re * c + im * s;
        const double ei = im * c - re * s;
        const double e = (er == 0.0 && ei == 0.0) ? 0.0 : std::atan2(ei, er);

        // Lock detector: cos(e) is 1 on the bare carrier, cos(1.1) = 0.45
        // during the data and about 0 when unlocked or on noise.
        m_lock += m_lockAlpha * (std::cos(e) - m_lock);
        if (m_locked && m_lock < 0.15)
            m_locked = false;
        else if (!m_locked && m_lock > 0.55)
            m_locked = true;

        if (m_locked)
            m_w += m_ki * e;
        else
            m_w += 0.02 * (wFll - m_w); // follow the FLL until locked
        m_theta += m_w + m_kp * e;
        m_theta = std::remainder(m_theta, 2.0 * kPi);
        return e;
    }

private:
    Hilbert m_hilbert;
    double m_prevRe = 0.0, m_prevIm = 0.0;
    double m_avgRe = 0.0, m_avgIm = 0.0;
    double m_fllAlpha = 0.01;
    double m_lockAlpha = 0.01;
    double m_kp = 0.01;
    double m_ki = 1e-4;
    double m_theta = 0.0;
    double m_w = 0.0;
    double m_lock = 0.0;
    bool m_locked = false;
};

// ---------------------------------------------------------------------------
// Biphase-L bit slicer with half-bit DPLL and sync search
// ---------------------------------------------------------------------------

// 15 x 1 bit sync followed by the frame sync, as a 24-bit word.
constexpr uint32_t kSyncNormal = (0x7FFFu << 9) | 0b000101111u;
constexpr uint32_t kSyncSelfTest = (0x7FFFu << 9) | 0b011010000u;
// Checked part: last 8 bit-sync bits + the 9 frame-sync bits. The first
// bit-sync bits are used by the DPLL to lock and may come out wrong.
constexpr uint32_t kSyncMask = 0x1FFFFu;
constexpr int kCaptureBits = 120; // bits 25..144

struct Candidate {
    Frame144 bits{};
    bool selfTest = false;
    bool inverted = false;
    double endTime = 0.0;
    double qualityDb = 0.0;
};

class BiphaseSlicer
{
public:
    void init(double fs)
    {
        m_fs = fs;
        m_p0 = fs / (2.0 * kBitRate);
        m_envAlpha = 1.0 - std::exp(-1.0 / (fs * 0.010));
        reset();
    }

    void reset()
    {
        m_period = m_p0;
        m_tl = 0.0;
        m_tn = m_p0;
        m_acc = 0.0;
        m_accN = 0;
        m_prev = 0.0;
        m_tz = 0.0;
        m_state = 0;
        m_env = 0.0;
        m_hPrev = 0.0;
        m_hPrevValid = false;
        m_k = 0;
        for (auto &s : m_streams) {
            s.sr = 0;
            s.filled = 0;
            s.caps.clear();
        }
    }

    // n: sample index at the slicer rate.
    void push(double s, double n, std::vector<Candidate> &out, uint64_t &syncs)
    {
        // ---- half-bit grid: dump the integrator at each grid point ----
        while (n >= m_tn) {
            const double h = m_accN > 0 ? m_acc / m_accN : 0.0;
            m_acc = 0.0;
            m_accN = 0;
            m_tl = m_tn;
            m_tn = m_tl + m_period;
            halfBit(h, m_tl, out, syncs);
        }
        // Integrate the centre of each half-bit only (transitions are smoothed).
        const double u = (n - m_tl) / m_period;
        if (u >= 0.2 && u <= 0.8) {
            m_acc += s;
            ++m_accN;
        }

        // ---- transitions: Schmitt trigger, timed at the last zero crossing ----
        m_env += m_envAlpha * (std::fabs(s) - m_env);
        if ((m_prev <= 0.0 && s > 0.0) || (m_prev >= 0.0 && s < 0.0)) {
            const double denom = m_prev - s;
            m_tz = (n - 1.0) + (denom != 0.0 ? m_prev / denom : 1.0);
        }
        m_prev = s;
        const double hyst = 0.3 * m_env;
        int event = 0;
        if (m_state >= 0 && s < -hyst) {
            event = m_state == 0 ? 0 : 1;
            m_state = -1;
        } else if (m_state <= 0 && s > hyst) {
            event = m_state == 0 ? 0 : 1;
            m_state = 1;
        }
        if (event)
            transition(m_tz);
    }

private:
    struct Capture {
        Frame144 bits{};
        int count = 0;
        bool inverted = false;
        bool selfTest = false;
        double sum = 0.0;
        double sumSq = 0.0;
    };
    struct Stream {
        uint32_t sr = 0;
        int filled = 0;
        std::vector<Capture> caps;
    };

    void transition(double te)
    {
        double e = te - m_tl;
        while (e >= 0.5 * m_period)
            e -= m_period;
        while (e < -0.5 * m_period)
            e += m_period;
        const double kp = 0.30;
        const double ki = 0.015;
        m_tl += kp * e;
        m_tn += kp * e;
        m_period += ki * e;
        m_period = std::clamp(m_period, 0.98 * m_p0, 1.02 * m_p0);
    }

    void halfBit(double h, double t, std::vector<Candidate> &out, uint64_t &syncs)
    {
        if (m_hPrevValid) {
            // Biphase-L: a "1" is high then low.
            const double soft = m_hPrev - h;
            bit(m_streams[m_k & 1u], soft, t, out, syncs);
        }
        m_hPrev = h;
        m_hPrevValid = true;
        ++m_k;
    }

    void bit(Stream &st, double soft, double t, std::vector<Candidate> &out, uint64_t &syncs)
    {
        const uint8_t hard = soft > 0.0 ? 1 : 0;
        const double mag = std::fabs(soft);

        for (size_t i = 0; i < st.caps.size();) {
            Capture &c = st.caps[i];
            c.bits[static_cast<size_t>(24 + c.count)] = static_cast<uint8_t>(hard ^ (c.inverted ? 1 : 0));
            c.sum += mag;
            c.sumSq += mag * mag;
            if (++c.count == kCaptureBits) {
                Candidate cand;
                cand.bits = c.bits;
                cand.selfTest = c.selfTest;
                cand.inverted = c.inverted;
                cand.endTime = t / m_fs;
                const double mean = c.sum / kCaptureBits;
                const double var = std::max(1e-12, c.sumSq / kCaptureBits - mean * mean);
                cand.qualityDb = std::clamp(10.0 * std::log10(mean * mean / var), 0.0, 40.0);
                out.push_back(cand);
                st.caps.erase(st.caps.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }

        st.sr = ((st.sr << 1) | hard) & 0xFFFFFFu;
        if (st.filled < 24)
            ++st.filled;
        if (st.filled < 17 || st.caps.size() >= 4)
            return;

        const uint32_t inv = ~st.sr & 0xFFFFFFu;
        struct Option {
            uint32_t word;
            bool inverted;
            bool selfTest;
        };
        const Option options[] = {
            {st.sr, false, false}, {inv, true, false}, {st.sr, false, true}, {inv, true, true}};
        for (const Option &o : options) {
            const uint32_t ref = o.selfTest ? kSyncSelfTest : kSyncNormal;
            if (((o.word ^ ref) & kSyncMask) != 0)
                continue;
            Capture c;
            c.inverted = o.inverted;
            c.selfTest = o.selfTest;
            for (int b = 0; b < 24; ++b)
                c.bits[static_cast<size_t>(b)] = static_cast<uint8_t>((ref >> (23 - b)) & 1u);
            st.caps.push_back(c);
            ++syncs;
            break;
        }
    }

    double m_fs = 8000.0;
    double m_p0 = 10.0;
    double m_period = 10.0;
    double m_tl = 0.0, m_tn = 10.0;
    double m_acc = 0.0;
    int m_accN = 0;
    double m_prev = 0.0;
    double m_tz = 0.0;
    int m_state = 0;
    double m_env = 0.0;
    double m_envAlpha = 0.01;
    double m_hPrev = 0.0;
    bool m_hPrevValid = false;
    uint64_t m_k = 0;
    std::array<Stream, 2> m_streams;
};

} // namespace

const char *chainName(int chain)
{
    switch (chain) {
    case 0: return "FM Biphase-L (NFM audio)";
    case 1: return "PM \xC2\xB1" "1.1 rad (NFM audio)";
    case 2: return "PM \xC2\xB1" "1.1 rad (USB audio)";
    default: return "?";
    }
}

struct Demodulator406::Impl {
    double fsIn = 48000.0;
    double fsI = 8000.0;
    int decim = 6;
    int phase = 0;
    uint64_t inCount = 0;
    double n = 0.0; // internal sample index
    DecoderLimits limits;

    Butterworth<3> antiAlias;
    // Chain front-ends
    Butterworth<2> lpfA, lpfB, lpfC;
    DcBlock dcA, dcB1, dcB2, dcC;
    LeakyIntegrator intB;
    CarrierPll pll;

    std::array<bool, kChainCount> enabled{{true, true, true}};
    std::array<BiphaseSlicer, kChainCount> slicers;
    std::array<uint64_t, kChainCount> syncs{};
    uint64_t rejected = 0;

    std::array<std::vector<Candidate>, kChainCount> scratch;
    std::deque<DecodedFrame> pending;
    std::deque<DecodedFrame> recent; // already released, kept to drop late duplicates
    std::vector<DecodedFrame> ready;

    void init(double rate)
    {
        fsIn = rate;
        decim = std::max(1, static_cast<int>(std::floor(rate / 8000.0 + 1e-9)));
        fsI = rate / decim;
        antiAlias.init(fsIn, std::min(3300.0, 0.41 * fsI));
        for (auto *f : {&lpfA, &lpfB, &lpfC})
            f->init(fsI, 1800.0);
        dcA.init(fsI, 5.0);
        dcB1.init(fsI, 20.0);
        dcB2.init(fsI, 5.0);
        dcC.init(fsI, 5.0);
        intB.init(fsI, 0.015);
        pll.init(fsI);
        for (auto &s : slicers)
            s.init(fsI);
        clear();
    }

    void clear()
    {
        phase = 0;
        inCount = 0;
        n = 0.0;
        antiAlias.clear();
        for (auto *f : {&lpfA, &lpfB, &lpfC})
            f->clear();
        for (auto *f : {&dcA, &dcB1, &dcB2, &dcC})
            f->clear();
        intB.clear();
        pll.clear();
        for (auto &s : slicers)
            s.reset();
        syncs.fill(0);
        rejected = 0;
        for (auto &v : scratch)
            v.clear();
        pending.clear();
        recent.clear();
        ready.clear();
    }

    void sample(double x)
    {
        ++n;
        // NFM chains: the audio is the demodulated signal.
        if (enabled[0])
            slicers[0].push(dcA.run(lpfA.run(x)), n, scratch[0], syncs[0]);
        if (enabled[1]) {
            const double ph = intB.run(dcB1.run(x));
            slicers[1].push(lpfB.run(dcB2.run(ph)), n, scratch[1], syncs[1]);
        }
        // USB chain: the carrier is a tone in the audio, tracked by a PLL
        // whose phase error is the modulation.
        if (enabled[2])
            slicers[2].push(lpfC.run(dcC.run(pll.run(x))), n, scratch[2], syncs[2]);
    }

    void handleCandidates(int chain)
    {
        for (Candidate &c : scratch[static_cast<size_t>(chain)]) {
            DecodedFrame f;
            f.bits = c.bits;
            const BchResult r1 = bch406::correct1(f.bits, limits.bch1Long);
            if (!r1.ok) {
                ++rejected;
                continue;
            }
            f.longMessage = f.bits[24] != 0;
            BchResult r2;
            r2.ok = true;
            if (f.longMessage) {
                r2 = bch406::correct2(f.bits, limits.bch2Long);
                if (r2.ok && r1.corrected + r2.corrected > limits.totalLong)
                    r2.ok = false;
            } else {
                r2.ok = r1.corrected <= limits.bch1Short;
                for (size_t i = 112; i < 144; ++i)
                    f.bits[i] = 0;
            }
            if (!r2.ok) {
                ++rejected;
                continue;
            }
            f.selfTest = c.selfTest;
            f.bch1Corrected = r1.corrected;
            f.bch2Corrected = r2.corrected;
            if (r1.corrected + r2.corrected > 0 && !parse406(f.bits, f.selfTest).plausible) {
                ++rejected;
                continue;
            }
            f.time = c.endTime;
            f.inverted = c.inverted;
            f.qualityDb = c.qualityDb;
            f.chain = chain;
            f.chainMask = 1u << chain;
            merge(f);
        }
        scratch[static_cast<size_t>(chain)].clear();
    }

    // Chains finish the same burst within a few ms of each other (filter
    // delays) and bursts are at least 520 ms apart.
    static bool sameBurst(const DecodedFrame &a, const DecodedFrame &b)
    {
        return std::fabs(a.time - b.time) < 0.25;
    }
    static bool better(const DecodedFrame &a, const DecodedFrame &b)
    {
        const int ea = a.bch1Corrected + a.bch2Corrected;
        const int eb = b.bch1Corrected + b.bch2Corrected;
        return ea < eb || (ea == eb && a.qualityDb > b.qualityDb);
    }

    // One burst gives one message. When chains disagree, the one that needed
    // the fewest corrections wins: a chain fed with the wrong kind of audio
    // produces many bit errors, which BCH can occasionally "correct" into a
    // different, valid-looking message.
    void merge(const DecodedFrame &f)
    {
        for (const DecodedFrame &r : recent) {
            if (sameBurst(r, f)) {
                if (!(r.bits == f.bits && r.selfTest == f.selfTest))
                    ++rejected;
                return;
            }
        }
        for (DecodedFrame &p : pending) {
            if (!sameBurst(p, f))
                continue;
            const bool same = p.bits == f.bits && p.selfTest == f.selfTest;
            if (!same)
                ++rejected;
            if (better(f, p)) {
                const unsigned mask = same ? (p.chainMask | f.chainMask) : f.chainMask;
                p = f;
                p.chainMask = mask;
            } else if (same) {
                p.chainMask |= f.chainMask;
            }
            return;
        }
        pending.push_back(f);
    }

    void release(double now, bool all)
    {
        while (!pending.empty() && (all || now - pending.front().time > 0.15)) {
            ready.push_back(pending.front());
            recent.push_back(pending.front());
            pending.pop_front();
        }
        while (!recent.empty() && now - recent.front().time > 1.0)
            recent.pop_front();
    }
};

Demodulator406::Demodulator406(double inputRate, DecoderLimits limits) : d(new Impl)
{
    d->limits = limits;
    d->init(inputRate > 1000.0 ? inputRate : 48000.0);
}

Demodulator406::~Demodulator406() = default;

double Demodulator406::inputRate() const
{
    return d->fsIn;
}

double Demodulator406::internalRate() const
{
    return d->fsI;
}

void Demodulator406::setChainEnabled(int chain, bool enabled)
{
    if (chain < 0 || chain >= kChainCount || d->enabled[static_cast<size_t>(chain)] == enabled)
        return;
    d->enabled[static_cast<size_t>(chain)] = enabled;
    d->slicers[static_cast<size_t>(chain)].reset();
}

bool Demodulator406::chainEnabled(int chain) const
{
    return chain >= 0 && chain < kChainCount && d->enabled[static_cast<size_t>(chain)];
}

void Demodulator406::reset()
{
    d->clear();
}

void Demodulator406::process(const float *samples, size_t count)
{
    Impl &m = *d;
    for (size_t i = 0; i < count; ++i) {
        const double y = m.antiAlias.run(static_cast<double>(samples[i]));
        ++m.inCount;
        if (++m.phase < m.decim)
            continue;
        m.phase = 0;
        m.sample(y);
        for (int c = 0; c < kChainCount; ++c)
            if (!m.scratch[static_cast<size_t>(c)].empty())
                m.handleCandidates(c);
    }
    m.release(streamTime(), false);
}

void Demodulator406::flush()
{
    d->release(streamTime(), true);
}

std::vector<DecodedFrame> Demodulator406::takeFrames()
{
    std::vector<DecodedFrame> out;
    out.swap(d->ready);
    return out;
}

double Demodulator406::streamTime() const
{
    return static_cast<double>(d->inCount) / d->fsIn;
}

uint64_t Demodulator406::syncCount(int chain) const
{
    if (chain < 0 || chain >= kChainCount)
        return 0;
    return d->syncs[static_cast<size_t>(chain)];
}

uint64_t Demodulator406::rejectedCount() const
{
    return d->rejected;
}

} // namespace sargate::core
