// SPDX-License-Identifier: GPL-3.0-or-later
// Decoder tests. Reference frames and modulated bursts come from the SARGen
// generator (tests/reference), then go through simple receiver models:
//   NFM: channel filter + quadrature discriminator (+ optional de-emphasis)
//   USB: 2.4 kHz SSB filter, carrier at 1500 Hz in the audio
// with white noise, frequency offset, bit-rate offset and polarity inversion.
//
// Usage:
//   sargate_test_decoder [noise-minutes]          all tests (default 10 min of noise)
//   sargate_test_decoder 0 stress                 low-CNR endurance, counts wrong frames
//   sargate_test_decoder 0 wav demo.wav           writes a 48 kHz NFM demo recording
//                                                 (7 bursts, several protocols) to play
//                                                 into SARGate through a virtual cable
#include "../src/core/Bch406.h"
#include "../src/core/Demod406.h"
#include "../src/core/Message406.h"
#include "reference/Cospas406.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

using namespace sargate::core;
namespace ref = sargen::dsp;
using cf = std::complex<double>;

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool ok, const std::string &what)
{
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

Frame144 toFrame(const std::array<uint8_t, 144> &b)
{
    Frame144 f;
    for (size_t i = 0; i < 144; ++i)
        f[i] = b[i];
    return f;
}

// ---------------------------------------------------------------------------
// Receiver models
// ---------------------------------------------------------------------------

struct OnePole {
    double a = 0, y = 0;
    OnePole(double fs, double fc) : a(1.0 - std::exp(-2.0 * M_PI * fc / fs)) {}
    double run(double x) { return y += a * (x - y); }
};

// 4th-order complex low-pass (two cascaded RBJ biquads applied to I and Q).
struct ComplexLpf {
    struct Bq {
        double b0, b1, b2, a1, a2;
        cf z1{0, 0}, z2{0, 0};
        cf run(cf x)
        {
            const cf y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    Bq s[2];
    ComplexLpf(double fs, double fc)
    {
        const double qs[2] = {0.5412, 1.3066};
        for (int k = 0; k < 2; ++k) {
            const double w = 2 * M_PI * fc / fs, al = std::sin(w) / (2 * qs[k]), c = std::cos(w);
            const double a0 = 1 + al;
            s[k] = {(1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0};
        }
    }
    cf run(cf x) { return s[1].run(s[0].run(x)); }
};

enum class Receiver { Nfm, NfmDeemph, Usb };

struct Scenario {
    ref::Modulation406 mod = ref::Modulation406::FmBiphase;
    Receiver rx = Receiver::Nfm;
    double cn0 = 60.0;       // carrier to noise density, dBHz
    double freqOffset = 0.0; // Hz
    double rateOffset = 0.0; // relative bit-rate error (0.01 = 1 % fast)
    bool invert = false;
    int sampleRate = 48000;
    int bursts = 5;
    unsigned seed = 1;
};

std::vector<float> renderAudio(const ref::Frame406 &frame, const Scenario &sc)
{
    // Generating at fs*(1+e) and playing at fs makes the bits (1+e) slower,
    // so generate at fs/(1+e) for a (1+e) faster beacon.
    const double fs = sc.sampleRate;
    const double fsGen = fs / (1.0 + sc.rateOffset);
    ref::Modulation406Params mp;
    mp.mode = sc.mod;
    mp.fmDeviationHz = 2000.0;
    const ref::IqBuffer iq = ref::burst406Iq(frame, fsGen, mp);
    const size_t burstLen = iq.size() / 2;

    std::mt19937 rng(sc.seed);
    std::normal_distribution<double> gauss(0.0, 1.0);
    std::uniform_real_distribution<double> gapDist(0.4, 1.2);
    // Signal power 1; noise power over fs gives the requested C/N0.
    const double noiseSigma = std::sqrt(fs / std::pow(10.0, sc.cn0 / 10.0) / 2.0);

    std::vector<cf> rf;
    for (int b = 0; b < sc.bursts; ++b) {
        const size_t gap = static_cast<size_t>(gapDist(rng) * fs);
        rf.insert(rf.end(), gap, cf(0, 0));
        for (size_t i = 0; i < burstLen; ++i)
            rf.emplace_back(iq[2 * i] / 127.0, iq[2 * i + 1] / 127.0);
    }
    rf.insert(rf.end(), static_cast<size_t>(0.5 * fs), cf(0, 0));

    std::vector<float> audio(rf.size());
    ComplexLpf chan(fs, sc.rx == Receiver::Usb ? 1200.0 : 6000.0);
    OnePole deemph(fs, 2122.0);
    cf prev(1, 0);
    double phase = 0.0;
    const double dph = 2 * M_PI * sc.freqOffset / fs;
    const double usbTone = 2 * M_PI * 1500.0 / fs;
    double tonePhase = 0.0;
    for (size_t n = 0; n < rf.size(); ++n) {
        cf x = rf[n] * std::polar(1.0, phase);
        phase += dph;
        x += cf(gauss(rng) * noiseSigma, gauss(rng) * noiseSigma);
        x = chan.run(x);
        double a = 0.0;
        if (sc.rx == Receiver::Usb) {
            a = (x * std::polar(1.0, tonePhase)).real() * 0.5;
            tonePhase += usbTone;
        } else {
            const cf p = x * std::conj(prev);
            prev = x;
            a = std::arg(p) * fs / (2 * M_PI) / 5000.0; // 5 kHz -> 1.0
            if (sc.rx == Receiver::NfmDeemph)
                a = deemph.run(a);
        }
        audio[n] = static_cast<float>(sc.invert ? -a : a);
    }
    return audio;
}

ref::Frame406 makeFrame(ref::Protocol406 p, double lat, double lon, bool selfTest = false)
{
    ref::Beacon406Params bp;
    bp.latitude = lat;
    bp.longitude = lon;
    bp.countryCode = 227;
    bp.protocol = p;
    bp.mmsi = 227006789;
    bp.beaconNumber = 3;
    bp.typeApproval = 123;
    bp.serialNumber = 4567;
    bp.aircraftAddress = 0x3A1B2C;
    bp.selfTest = selfTest;
    return ref::build406Frame(bp);
}

struct RunResult {
    int decoded = 0;
    int wrong = 0;
    unsigned chainMask = 0;
    int corrected = 0;
};

RunResult runScenario(const ref::Frame406 &frame, const Scenario &sc, bool selfTest = false)
{
    const auto audio = renderAudio(frame, sc);
    Demodulator406 demod(sc.sampleRate);
    // Feed in audio-sized blocks as the application does.
    for (size_t i = 0; i < audio.size(); i += 1024)
        demod.process(audio.data() + i, std::min<size_t>(1024, audio.size() - i));
    demod.flush();
    RunResult r;
    const Frame144 expected = toFrame(frame.bits);
    for (const DecodedFrame &f : demod.takeFrames()) {
        if (f.bits == expected && f.selfTest == selfTest) {
            ++r.decoded;
            r.chainMask |= f.chainMask;
            r.corrected += f.bch1Corrected + f.bch2Corrected;
        } else {
            ++r.wrong;
            std::string diff;
            for (int i = 0; i < 144; ++i)
                if (f.bits[static_cast<size_t>(i)] != expected[static_cast<size_t>(i)])
                    diff += " " + std::to_string(i + 1);
            std::printf("\n    WRONG frame: chain %d, corrected %d+%d, q %.1f dB, selfTest %d, differing bits:%s\n",
                        f.chain, f.bch1Corrected, f.bch2Corrected, f.qualityDb, f.selfTest ? 1 : 0, diff.c_str());
        }
    }
    return r;
}

const char *modName(ref::Modulation406 m)
{
    return m == ref::Modulation406::FmBiphase ? "FM" : "PM";
}
const char *rxName(Receiver r)
{
    return r == Receiver::Nfm ? "NFM" : r == Receiver::NfmDeemph ? "NFM+deemph" : "USB";
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

void testBch()
{
    std::printf("BCH\n");
    std::mt19937 rng(7);
    const auto rf = makeFrame(ref::Protocol406::EpirbMmsi, 43.7535, 7.4250);
    const Frame144 good = toFrame(rf.bits);
    check(bch406::syndrome1(good) == 0 && bch406::syndrome2(good) == 0, "reference frame has valid BCH");

    Frame144 enc = good;
    for (int i = 85; i < 106; ++i)
        enc[static_cast<size_t>(i)] = 0;
    for (int i = 132; i < 144; ++i)
        enc[static_cast<size_t>(i)] = 0;
    bch406::encode(enc, true);
    check(enc == good, "encoder matches SARGen parity");

    for (int errors = 1; errors <= 3; ++errors) {
        int ok = 0;
        for (int t = 0; t < 200; ++t) {
            Frame144 f = good;
            std::vector<int> pos;
            while (static_cast<int>(pos.size()) < errors) {
                const int p = 24 + static_cast<int>(rng() % 82);
                if (std::find(pos.begin(), pos.end(), p) == pos.end())
                    pos.push_back(p);
            }
            for (int p : pos)
                f[static_cast<size_t>(p)] ^= 1;
            const BchResult r = bch406::correct1(f, 3);
            ok += (r.ok && r.corrected == errors && f == good) ? 1 : 0;
        }
        check(ok == 200, "BCH-1 corrects " + std::to_string(errors) + " errors (" + std::to_string(ok) + "/200)");
    }
    for (int errors = 1; errors <= 2; ++errors) {
        int ok = 0;
        for (int t = 0; t < 200; ++t) {
            Frame144 f = good;
            std::vector<int> pos;
            while (static_cast<int>(pos.size()) < errors) {
                const int p = 106 + static_cast<int>(rng() % 38);
                if (std::find(pos.begin(), pos.end(), p) == pos.end())
                    pos.push_back(p);
            }
            for (int p : pos)
                f[static_cast<size_t>(p)] ^= 1;
            const BchResult r = bch406::correct2(f, 2);
            ok += (r.ok && r.corrected == errors && f == good) ? 1 : 0;
        }
        check(ok == 200, "BCH-2 corrects " + std::to_string(errors) + " errors (" + std::to_string(ok) + "/200)");
    }
    Frame144 f = good;
    f[30] ^= 1;
    f[40] ^= 1;
    f[50] ^= 1;
    check(!bch406::correct1(f, 2).ok && f[30] != good[30], "limit of 2 refuses a 3-error pattern and leaves the frame");
}

void testParserStandard()
{
    std::printf("Parser - standard location protocols (SARGen frames)\n");
    struct Case {
        ref::Protocol406 p;
        BeaconKind kind;
        const char *ident;
    };
    const Case cases[] = {
        {ref::Protocol406::EpirbMmsi, BeaconKind::Epirb, "MMSI 227006789, beacon 3"},
        {ref::Protocol406::EltAircraftAddress, BeaconKind::Elt, "Aircraft address 3A1B2C"},
        {ref::Protocol406::EltSerial, BeaconKind::Elt, "TAC 123, S/N 4567"},
        {ref::Protocol406::EpirbSerial, BeaconKind::Epirb, "TAC 123, S/N 4567"},
        {ref::Protocol406::PlbSerial, BeaconKind::Plb, "TAC 123, S/N 4567"},
        {ref::Protocol406::ShipSecurity, BeaconKind::ShipSecurity, "MMSI 227006789"},
        {ref::Protocol406::StandardTest, BeaconKind::Test, "Test data 000000"},
    };
    const double positions[][2] = {{43.7535, 7.4250}, {-33.8568, 151.2153}, {64.1466, -21.9426},
                                    {-0.0012, -0.0021}, {89.99, 179.99}};
    for (const Case &c : cases) {
        for (const auto &pos : positions) {
            const auto rf = makeFrame(c.p, pos[0], pos[1]);
            const Beacon406 m = parse406(toFrame(rf.bits), false);
            const std::string tag = std::string(ref::protocol406Name(c.p)) + " @" + std::to_string(pos[0]) + "," + std::to_string(pos[1]);
            check(m.family == ProtocolFamily::StandardLocation, tag + ": family");
            check(m.kind == c.kind, tag + ": kind");
            check(m.identification == c.ident, tag + ": identification '" + m.identification + "'");
            check(m.hexMessage == rf.hexMessage, tag + ": hex message");
            check(m.countryCode == 227 && m.countryIso == "FR", tag + ": country");
            check(m.hasPosition && !m.coarsePositionOnly, tag + ": has fine position");
            check(std::fabs(m.latitude - rf.encodedLatitude) < 1e-9
                      && std::fabs(m.longitude - rf.encodedLongitude) < 1e-9,
                  tag + ": position equals SARGen's decode");
            check(std::fabs(m.latitude - pos[0]) < 3.0 / 3600 && std::fabs(m.longitude - pos[1]) < 3.0 / 3600,
                  tag + ": position within 3 s of the encoded one");
            check(m.plausible, tag + ": plausible");
            check(m.homing == 1 && m.positionSource == 1, tag + ": PDF-2 flags");
        }
    }
    // 15 Hex ID: location bits at their default, so it does not move with the beacon.
    const auto a = parse406(toFrame(makeFrame(ref::Protocol406::EpirbMmsi, 43.7, 7.4).bits), false);
    const auto b = parse406(toFrame(makeFrame(ref::Protocol406::EpirbMmsi, -12.3, -45.6).bits), false);
    check(a.hexId15 == b.hexId15 && a.hexId15.size() == 15, "15 Hex ID independent of position: " + a.hexId15);
    check(a.mmsi == "227006789", "EPIRB-MMSI full MMSI");
    // Self-test flag
    const auto st = makeFrame(ref::Protocol406::PlbSerial, 43.7, 7.4, true);
    check(parse406(toFrame(st.bits), true).selfTest, "self-test flag");
}

// Builds a user-protocol frame by hand.
Frame144 userFrame(bool longMsg, int code, const std::vector<std::pair<std::pair<int, int>, uint64_t>> &fields)
{
    Frame144 f{};
    for (int i = 0; i < 15; ++i)
        f[static_cast<size_t>(i)] = 1;
    setBits(f, 16, 24, 0b000101111);
    f[24] = longMsg ? 1 : 0;
    f[25] = 1;
    setBits(f, 27, 36, 227);
    setBits(f, 37, 39, static_cast<uint64_t>(code));
    for (const auto &fv : fields)
        setBits(f, fv.first.first, fv.first.second, fv.second);
    bch406::encode(f, longMsg);
    return f;
}

uint64_t baudotEncode(const std::string &s)
{
    uint64_t v = 0;
    for (char ch : s) {
        unsigned code = 0;
        for (unsigned c = 0; c < 64; ++c)
            if (baudot6(c) == ch) {
                code = c;
                break;
            }
        v = (v << 6) | code;
    }
    return v;
}

void testParserUser()
{
    std::printf("Parser - user and user-location protocols\n");
    {
        const Frame144 f = userFrame(false, 0b010, {{{40, 75}, baudotEncode("123456")}, {{76, 81}, baudotEncode("0")}, {{84, 85}, 1}});
        const Beacon406 m = parse406(f, false);
        check(m.family == ProtocolFamily::User && m.kind == BeaconKind::Epirb, "maritime: family/kind");
        check(m.mmsi == "227123456", "maritime: MMSI " + m.mmsi);
        check(m.homing == 1 && !m.hasPosition, "maritime: aux 121.5, no position");
        check(m.hexMessage.size() == 22, "short message: 22 hex");
        check(m.plausible, "maritime: plausible");
    }
    {
        const Frame144 f = userFrame(true, 0b011,
                                     {{{40, 42}, 0b110}, {{43, 43}, 1}, {{44, 63}, 98765}, {{74, 83}, 321}, {{84, 85}, 1},
                                      {{107, 107}, 1}, {{108, 108}, 0}, {{109, 115}, 43}, {{116, 119}, 11},
                                      {{120, 120}, 0}, {{121, 128}, 7}, {{129, 132}, 6}});
        const Beacon406 m = parse406(f, false);
        check(m.family == ProtocolFamily::UserLocation && m.kind == BeaconKind::Plb, "serial PLB user-location: family/kind");
        check(m.identification == "S/N 98765, TAC 321", "serial PLB: identification '" + m.identification + "'");
        check(m.hasPosition && std::fabs(m.latitude - (43 + 44 / 60.0)) < 1e-9 && std::fabs(m.longitude - (7 + 24 / 60.0)) < 1e-9,
              "user-location position 43°44'N 7°24'E");
    }
    {
        const Frame144 f = userFrame(false, 0b001, {{{40, 81}, baudotEncode(" FGABCD")}, {{82, 83}, 1}});
        const Beacon406 m = parse406(f, false);
        check(m.kind == BeaconKind::Elt && m.identification == "Registration FGABCD, ELT 1",
              "aviation: '" + m.identification + "'");
    }
    {
        const Frame144 f = userFrame(false, 0b011, {{{40, 42}, 0b011}, {{44, 67}, 0x39A1F0}, {{68, 73}, 0}});
        const Beacon406 m = parse406(f, false);
        check(m.kind == BeaconKind::Elt && m.identification == "Aircraft address 39A1F0",
              "serial ELT 24-bit: '" + m.identification + "'");
    }
}

void testParserNational()
{
    std::printf("Parser - national location\n");
    Frame144 f{};
    for (int i = 0; i < 15; ++i)
        f[static_cast<size_t>(i)] = 1;
    setBits(f, 16, 24, 0b000101111);
    f[24] = 1;
    f[25] = 0;
    setBits(f, 27, 36, 227);
    setBits(f, 37, 40, 0b1010);
    setBits(f, 41, 58, 12345);
    setBits(f, 59, 59, 0);
    setBits(f, 60, 66, 43);
    setBits(f, 67, 71, 22); // 44'
    setBits(f, 72, 72, 0);
    setBits(f, 73, 80, 7);
    setBits(f, 81, 85, 12); // 24'
    setBits(f, 107, 109, 0b110);
    setBits(f, 110, 110, 1);
    setBits(f, 111, 112, 0b11);
    setBits(f, 113, 113, 1);
    setBits(f, 114, 115, 1);
    setBits(f, 116, 119, 5); // +1'20"
    setBits(f, 120, 120, 0);
    setBits(f, 121, 122, 0);
    setBits(f, 123, 126, 10); // -40"
    bch406::encode(f, true);
    const Beacon406 m = parse406(f, false);
    check(m.family == ProtocolFamily::NationalLocation && m.kind == BeaconKind::Epirb, "national EPIRB");
    const double lat = 43 + 44 / 60.0 + (1 / 60.0 + 20 / 3600.0);
    const double lon = 7 + 24 / 60.0 - 40 / 3600.0;
    check(m.hasPosition && std::fabs(m.latitude - lat) < 1e-9 && std::fabs(m.longitude - lon) < 1e-9,
          "national position with offsets");
    check(m.hexId15.size() == 15 && m.plausible, "national: hex id + plausible");
}

void testDemod()
{
    std::printf("Demodulator - 5 bursts per scenario\n");
    const auto frame = makeFrame(ref::Protocol406::EpirbMmsi, 43.7535, 7.4250);
    struct Mode {
        ref::Modulation406 mod;
        Receiver rx;
        int expectChain;
    };
    const Mode modes[] = {
        {ref::Modulation406::FmBiphase, Receiver::Nfm, 0},
        {ref::Modulation406::FmBiphase, Receiver::NfmDeemph, 0},
        {ref::Modulation406::PmStandard, Receiver::Nfm, 1},
        {ref::Modulation406::PmStandard, Receiver::NfmDeemph, 1},
        {ref::Modulation406::PmStandard, Receiver::Usb, 2},
    };
    for (const Mode &md : modes) {
        for (double rate : {0.0, -0.01, 0.01}) {
            for (bool inv : {false, true}) {
                Scenario sc;
                sc.mod = md.mod;
                sc.rx = md.rx;
                sc.cn0 = 60.0; // CNR 19 dB in 12 kHz, 26 dB in 2.4 kHz
                sc.rateOffset = rate;
                sc.invert = inv;
                sc.freqOffset = md.rx == Receiver::Usb ? 150.0 : 1500.0;
                sc.seed = static_cast<unsigned>(rate * 1000 + 50 + (inv ? 7 : 0));
                const RunResult r = runScenario(frame, sc);
                char tag[160];
                std::snprintf(tag, sizeof tag, "%s/%-10s rate %+.0f%% %s: %d/5 decoded, chains 0x%X",
                              modName(md.mod), rxName(md.rx), rate * 100, inv ? "inverted" : "normal  ",
                              r.decoded, r.chainMask);
                std::printf("  %s\n", tag);
                check(r.decoded == 5 && r.wrong == 0, tag);
                check((r.chainMask >> md.expectChain) & 1u, std::string(tag) + " (expected chain)");
            }
        }
    }

    std::printf("Demodulator - sensitivity, 20 bursts, CNR in the receiver bandwidth (NFM 12 kHz, USB 2.4 kHz)\n");
    for (const Mode &md : modes) {
        std::printf("  %s/%-10s", modName(md.mod), rxName(md.rx));
        const double bwDb = md.rx == Receiver::Usb ? 10.0 * std::log10(2400.0) : 10.0 * std::log10(12000.0);
        for (double cnr : {20.0, 15.0, 12.0, 10.0, 8.0, 6.0, 4.0}) {
            Scenario sc;
            sc.mod = md.mod;
            sc.rx = md.rx;
            sc.cn0 = cnr + bwDb;
            sc.bursts = 20;
            sc.rateOffset = 0.004;
            sc.freqOffset = md.rx == Receiver::Usb ? 100.0 : 800.0;
            sc.seed = static_cast<unsigned>(cnr * 10 + md.expectChain);
            const RunResult r = runScenario(frame, sc);
            std::printf(" %2.0fdB:%2d%s", cnr, r.decoded, r.wrong ? "(wrong!)" : "");
            check(r.wrong == 0, "no wrong frame at CNR " + std::to_string(cnr));
            if (cnr >= 12.0)
                check(r.decoded >= 19, std::string(modName(md.mod)) + "/" + rxName(md.rx) + " at CNR "
                                           + std::to_string(cnr) + " dB: " + std::to_string(r.decoded) + "/20");
        }
        std::printf("\n");
    }

    std::printf("Demodulator - self-test, short message, 44.1 kHz input\n");
    {
        const auto st = makeFrame(ref::Protocol406::PlbSerial, 43.7, 7.4, true);
        Scenario sc;
        sc.mod = ref::Modulation406::PmStandard;
        sc.rx = Receiver::Nfm;
        const RunResult r = runScenario(st, sc, true);
        check(r.decoded == 5, "self-test frames decoded with the self-test flag: " + std::to_string(r.decoded));
    }
    {
        // Short user message: build a SARGen-like frame from a hand-made one.
        const Frame144 f = userFrame(false, 0b010, {{{40, 75}, baudotEncode("123456")}, {{76, 81}, baudotEncode("0")}});
        ref::Frame406 rf;
        for (size_t i = 0; i < 144; ++i)
            rf.bits[i] = f[i];
        // A short message is 112 bits long on air; SARGen always sends 144,
        // the trailing bits are simply ignored by the decoder.
        Scenario sc;
        const RunResult r = runScenario(rf, sc);
        check(r.decoded == 5, "short message decoded: " + std::to_string(r.decoded));
    }
    {
        Scenario sc;
        sc.sampleRate = 44100;
        sc.mod = ref::Modulation406::PmStandard;
        sc.rx = Receiver::Usb;
        const RunResult r = runScenario(frame, sc);
        check(r.decoded == 5, "44.1 kHz input: " + std::to_string(r.decoded));
        sc.sampleRate = 22050;
        sc.rx = Receiver::Nfm;
        check(runScenario(frame, sc).decoded == 5, "22.05 kHz input");
        sc.sampleRate = 96000;
        check(runScenario(frame, sc).decoded == 5, "96 kHz input");
    }
}

void testNoise(double minutes)
{
    std::printf("False decodes on noise (%.0f min per receiver type)\n", minutes);
    for (Receiver rx : {Receiver::Nfm, Receiver::Usb}) {
        const double fs = 48000.0;
        const size_t total = static_cast<size_t>(minutes * 60.0 * fs);
        std::mt19937 rng(rx == Receiver::Nfm ? 11 : 12);
        std::normal_distribution<double> gauss(0.0, 1.0);
        ComplexLpf chan(fs, rx == Receiver::Usb ? 1200.0 : 6000.0);
        Demodulator406 demod(fs);
        std::vector<float> block(4800);
        cf prev(1, 0);
        double tonePhase = 0;
        size_t frames = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t done = 0; done < total; done += block.size()) {
            for (float &s : block) {
                const cf x = chan.run(cf(gauss(rng), gauss(rng)));
                if (rx == Receiver::Usb) {
                    s = static_cast<float>((x * std::polar(1.0, tonePhase)).real());
                    tonePhase += 2 * M_PI * 1500 / fs;
                } else {
                    s = static_cast<float>(std::arg(x * std::conj(prev)) * fs / (2 * M_PI) / 5000.0);
                    prev = x;
                }
            }
            demod.process(block.data(), block.size());
            frames += demod.takeFrames().size();
        }
        demod.flush();
        frames += demod.takeFrames().size();
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        uint64_t syncs = 0;
        for (int c = 0; c < kChainCount; ++c)
            syncs += demod.syncCount(c);
        std::printf("  %s noise: %zu frames, %llu sync candidates, %llu rejected by BCH, %.1fx real time\n",
                    rxName(rx), frames, static_cast<unsigned long long>(syncs),
                    static_cast<unsigned long long>(demod.rejectedCount()), minutes * 60.0 / secs);
        check(frames == 0, std::string("no frame decoded from ") + rxName(rx) + " noise");
    }
}

} // namespace

int main(int argc, char **argv)
{
    const double noiseMinutes = argc > 1 ? std::atof(argv[1]) : 10.0;
    if (argc > 3 && std::string(argv[2]) == "wav") {
        // Demo recording for integration tests: NFM receiver audio at 48 kHz,
        // several protocols, PM and FM, 2-3 s apart.
        struct Item { ref::Protocol406 p; ref::Modulation406 mod; double lat, lon; bool selfTest; };
        const Item items[] = {
            {ref::Protocol406::EpirbMmsi, ref::Modulation406::PmStandard, 43.6952, 7.2717, false},
            {ref::Protocol406::PlbSerial, ref::Modulation406::PmStandard, 43.7102, 7.2620, false},
            {ref::Protocol406::EltAircraftAddress, ref::Modulation406::FmBiphase, 43.6584, 7.2159, false},
            {ref::Protocol406::PlbSerial, ref::Modulation406::PmStandard, 43.7102, 7.2620, true},
            {ref::Protocol406::ShipSecurity, ref::Modulation406::PmStandard, 43.5528, 7.0174, false},
            {ref::Protocol406::StandardTest, ref::Modulation406::FmBiphase, 43.7000, 7.2500, false},
            {ref::Protocol406::EpirbMmsi, ref::Modulation406::PmStandard, 43.6952, 7.2717, false},
        };
        std::vector<float> all;
        unsigned seed = 5;
        for (const Item &it : items) {
            Scenario sc;
            sc.mod = it.mod;
            sc.rx = Receiver::Nfm;
            sc.cn0 = 62.0;
            sc.bursts = 1;
            sc.freqOffset = 600.0;
            sc.seed = seed++;
            const auto a = renderAudio(makeFrame(it.p, it.lat, it.lon, it.selfTest), sc);
            for (float v : a)
                all.push_back(0.25f * v);
            all.insert(all.end(), 48000 * 2, 0.0f);
        }
        return ref::writeWav16(argv[3], all, 48000) ? 0 : 1;
    }
    if (argc > 2 && std::string(argv[2]) == "stress") {
        // Low-CNR endurance: count wrong frames (miscorrections).
        const auto frame = makeFrame(ref::Protocol406::EpirbMmsi, 43.7535, 7.4250);
        struct M { ref::Modulation406 mod; Receiver rx; double bw; };
        const M ms[] = {{ref::Modulation406::FmBiphase, Receiver::Nfm, 12000},
                        {ref::Modulation406::PmStandard, Receiver::Nfm, 12000},
                        {ref::Modulation406::PmStandard, Receiver::Usb, 2400}};
        int totalWrong = 0, totalBursts = 0;
        for (const M &m : ms) {
            for (double cnr : {2.0, 4.0, 6.0, 8.0}) {
                int dec = 0, wrong = 0;
                for (int rep = 0; rep < 10; ++rep) {
                    Scenario sc;
                    sc.mod = m.mod;
                    sc.rx = m.rx;
                    sc.cn0 = cnr + 10.0 * std::log10(m.bw);
                    sc.bursts = 20;
                    sc.rateOffset = 0.003 * (rep % 3 - 1);
                    sc.invert = rep % 2;
                    sc.seed = 1000 + rep * 17 + static_cast<unsigned>(cnr);
                    const RunResult r = runScenario(frame, sc);
                    dec += r.decoded;
                    wrong += r.wrong;
                }
                totalWrong += wrong;
                totalBursts += 200;
                std::printf("%s/%s CNR %2.0f dB: %3d/200 decoded, %d wrong\n", modName(m.mod), rxName(m.rx), cnr, dec, wrong);
            }
        }
        std::printf("TOTAL wrong frames: %d over %d bursts\n", totalWrong, totalBursts);
        return totalWrong == 0 ? 0 : 1;
    }
    testBch();
    testParserStandard();
    testParserUser();
    testParserNational();
    testDemod();
    testNoise(noiseMinutes);
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
