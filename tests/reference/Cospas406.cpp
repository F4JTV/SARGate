// SPDX-License-Identifier: GPL-3.0-or-later
#include "Cospas406.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace sargen::dsp {

namespace {

constexpr double kSymbolRate = 400.0; // bit/s

// BCH generators (MSB first) as specified for the first-generation message.
// BCH-1 (82,61): 21 parity bits.  BCH-2 (38,26): 12 parity bits.
const uint8_t kBch1[22] = {1, 0, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0, 1, 1};
const uint8_t kBch2[13] = {1, 0, 1, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1};

const uint8_t kFrameSyncNormal[9] = {0, 0, 0, 1, 0, 1, 1, 1, 1};
const uint8_t kFrameSyncSelfTest[9] = {0, 1, 1, 0, 1, 0, 0, 0, 0};

std::vector<uint8_t> bchParity(const std::vector<uint8_t> &data, const uint8_t *gen, int genLen)
{
    const int nParity = genLen - 1;
    std::vector<uint8_t> reg(data);
    reg.resize(data.size() + static_cast<size_t>(nParity), 0);
    for (size_t i = 0; i < data.size(); ++i) {
        if (reg[i])
            for (int j = 0; j < genLen; ++j)
                reg[i + static_cast<size_t>(j)] ^= gen[j];
    }
    return std::vector<uint8_t>(reg.end() - nParity, reg.end());
}

bool bchRemainderZero(const uint8_t *bits, int nData, const uint8_t *gen, int genLen)
{
    const int nParity = genLen - 1;
    std::vector<uint8_t> reg(bits, bits + nData + nParity);
    for (int i = 0; i < nData; ++i) {
        if (reg[static_cast<size_t>(i)])
            for (int j = 0; j < genLen; ++j)
                reg[static_cast<size_t>(i + j)] ^= gen[j];
    }
    return std::all_of(reg.end() - nParity, reg.end(), [](uint8_t b) { return b == 0; });
}

void putBits(std::vector<uint8_t> &v, uint32_t value, int count)
{
    for (int i = count - 1; i >= 0; --i)
        v.push_back(static_cast<uint8_t>((value >> i) & 1u));
}

std::string bitsToString(const std::array<uint8_t, 144> &bits, int first, int len)
{
    std::string s;
    for (int i = 0; i < len; ++i)
        s.push_back(bits[static_cast<size_t>(first + i)] ? '1' : '0');
    return s;
}

uint32_t bitsValue(const std::array<uint8_t, 144> &bits, int first, int len)
{
    uint32_t v = 0;
    for (int i = 0; i < len; ++i)
        v = (v << 1) | bits[static_cast<size_t>(first + i)];
    return v;
}

struct EncodedPosition {
    int latSign = 0; // 0 = N, 1 = S
    int latDeg = 0;
    int latQuarter = 0; // 15-minute steps
    int latOffMin = 0;
    int latOffSec4 = 0; // seconds / 4
    int lonSign = 0;    // 0 = E, 1 = W
    int lonDeg = 0;
    int lonQuarter = 0;
    int lonOffMin = 0;
    int lonOffSec4 = 0;
};

void encodeAxis(double absValue, int &deg, int &quarter, int &offMin, int &offSec4, int maxDeg)
{
    // Coarse position: whole degrees + 15-minute steps (PDF-1).
    // Offset: positive minutes and 4-second steps from the coarse point (PDF-2).
    const double totalSec = absValue * 3600.0;
    long coarseSec = static_cast<long>(std::floor(totalSec / 900.0)) * 900; // 15 min = 900 s
    long off4 = std::lround((totalSec - static_cast<double>(coarseSec)) / 4.0);
    // Rounding can only push the offset to exactly 15 minutes (225 x 4 s),
    // which is still a valid offset (0..30 minutes), so no clamp is needed.
    deg = static_cast<int>(coarseSec / 3600);
    quarter = static_cast<int>((coarseSec % 3600) / 900);
    if (deg > maxDeg) {
        deg = maxDeg;
        quarter = 0;
        off4 = 0;
    }
    const long offSec = off4 * 4;
    offMin = static_cast<int>(offSec / 60);
    offSec4 = static_cast<int>((offSec % 60) / 4);
}

} // namespace

const char *protocol406Name(Protocol406 p)
{
    switch (p) {
    case Protocol406::EpirbMmsi:
        return "EPIRB - MMSI";
    case Protocol406::EltAircraftAddress:
        return "ELT - 24-bit address";
    case Protocol406::EltSerial:
        return "ELT - serial";
    case Protocol406::EpirbSerial:
        return "EPIRB - serial";
    case Protocol406::PlbSerial:
        return "PLB - serial";
    case Protocol406::ShipSecurity:
        return "Ship security (SSAS)";
    case Protocol406::StandardTest:
        return "Standard location test";
    }
    return "Unknown";
}

Frame406 build406Frame(const Beacon406Params &p)
{
    Frame406 f;

    const double lat = std::clamp(p.latitude, -90.0, 90.0);
    const double lon = std::clamp(p.longitude, -180.0, 180.0);
    EncodedPosition pos;
    pos.latSign = lat < 0.0 ? 1 : 0;
    pos.lonSign = lon < 0.0 ? 1 : 0;
    encodeAxis(std::fabs(lat), pos.latDeg, pos.latQuarter, pos.latOffMin, pos.latOffSec4, 90);
    encodeAxis(std::fabs(lon), pos.lonDeg, pos.lonQuarter, pos.lonOffMin, pos.lonOffSec4, 180);

    // ---- PDF-1 (61 bits, frame bits 24..84) ----
    std::vector<uint8_t> pdf1;
    pdf1.push_back(1); // format flag: long message
    pdf1.push_back(0); // protocol flag: location protocols
    putBits(pdf1, static_cast<uint32_t>(std::clamp(p.countryCode, 0, 1023)), 10);
    putBits(pdf1, static_cast<uint32_t>(p.protocol), 4);

    uint32_t ident = 0;
    std::string identText;
    switch (p.protocol) {
    case Protocol406::EpirbMmsi:
    case Protocol406::ShipSecurity: {
        const uint32_t last6 = p.mmsi % 1000000u;
        const uint32_t beaconNo =
            p.protocol == Protocol406::EpirbMmsi ? static_cast<uint32_t>(p.beaconNumber & 0xF) : 0u;
        ident = (last6 << 4) | beaconNo;
        char buf[64];
        std::snprintf(buf, sizeof buf, "MMSI ...%06u, beacon %u", last6, beaconNo);
        identText = buf;
        break;
    }
    case Protocol406::EltAircraftAddress: {
        ident = p.aircraftAddress & 0xFFFFFFu;
        char buf[64];
        std::snprintf(buf, sizeof buf, "Aircraft address %06X", ident);
        identText = buf;
        break;
    }
    case Protocol406::EltSerial:
    case Protocol406::EpirbSerial:
    case Protocol406::PlbSerial: {
        const uint32_t ta = static_cast<uint32_t>(p.typeApproval) & 0x3FFu;
        const uint32_t sn = static_cast<uint32_t>(p.serialNumber) & 0x3FFFu;
        ident = (ta << 14) | sn;
        char buf[64];
        std::snprintf(buf, sizeof buf, "TAC %u, serial %u", ta, sn);
        identText = buf;
        break;
    }
    case Protocol406::StandardTest: {
        ident = p.testData & 0xFFFFFFu;
        char buf[64];
        std::snprintf(buf, sizeof buf, "Test data %06X", ident);
        identText = buf;
        break;
    }
    }
    putBits(pdf1, ident, 24);

    pdf1.push_back(static_cast<uint8_t>(pos.latSign));
    putBits(pdf1, static_cast<uint32_t>(pos.latDeg), 7);
    putBits(pdf1, static_cast<uint32_t>(pos.latQuarter), 2);
    pdf1.push_back(static_cast<uint8_t>(pos.lonSign));
    putBits(pdf1, static_cast<uint32_t>(pos.lonDeg), 8);
    putBits(pdf1, static_cast<uint32_t>(pos.lonQuarter), 2);

    const auto bch1 = bchParity(pdf1, kBch1, 22);

    // ---- PDF-2 (26 bits, frame bits 106..131) ----
    std::vector<uint8_t> pdf2 = {1, 1, 0, 1};
    pdf2.push_back(p.internalPosition ? 1 : 0);
    pdf2.push_back(p.homing121 ? 1 : 0);
    pdf2.push_back(1); // latitude offset sign: plus
    putBits(pdf2, static_cast<uint32_t>(pos.latOffMin), 5);
    putBits(pdf2, static_cast<uint32_t>(pos.latOffSec4), 4);
    pdf2.push_back(1); // longitude offset sign: plus
    putBits(pdf2, static_cast<uint32_t>(pos.lonOffMin), 5);
    putBits(pdf2, static_cast<uint32_t>(pos.lonOffSec4), 4);

    const auto bch2 = bchParity(pdf2, kBch2, 13);

    // ---- Assemble 144-bit frame ----
    size_t k = 0;
    for (int i = 0; i < 15; ++i)
        f.bits[k++] = 1;
    const uint8_t *sync = p.selfTest ? kFrameSyncSelfTest : kFrameSyncNormal;
    for (int i = 0; i < 9; ++i)
        f.bits[k++] = sync[i];
    for (uint8_t b : pdf1)
        f.bits[k++] = b;
    for (uint8_t b : bch1)
        f.bits[k++] = b;
    for (uint8_t b : pdf2)
        f.bits[k++] = b;
    for (uint8_t b : bch2)
        f.bits[k++] = b;

    // ---- Hex message (bits 25-144, 1-based) ----
    static const char *hex = "0123456789ABCDEF";
    for (int i = 24; i < 144; i += 4)
        f.hexMessage.push_back(hex[bitsValue(f.bits, i, 4)]);

    f.bchOk = check406Bch(f.bits);
    decode406Position(f.bits, f.encodedLatitude, f.encodedLongitude);
    const double dLat = (f.encodedLatitude - lat) * 111320.0;
    const double dLon = (f.encodedLongitude - lon) * 111320.0 * std::cos(lat * kPi / 180.0);
    f.positionErrorMeters = std::sqrt(dLat * dLat + dLon * dLon);

    // ---- Field description for display ----
    char buf[96];
    f.fields.push_back({"Bit sync", 0, 15, "15 x 1"});
    f.fields.push_back({"Frame sync", 15, 9, p.selfTest ? "Self-test" : "Normal"});
    f.fields.push_back({"Format flag", 24, 1, "Long message"});
    f.fields.push_back({"Protocol flag", 25, 1, "Location protocol"});
    f.fields.push_back({"Country code", 26, 10, std::to_string(bitsValue(f.bits, 26, 10))});
    f.fields.push_back({"Protocol code", 36, 4, protocol406Name(p.protocol)});
    f.fields.push_back({"Identification", 40, 24, identText});
    std::snprintf(buf, sizeof buf, "%c %d\xC2\xB0%02d'", pos.latSign ? 'S' : 'N', pos.latDeg,
                  pos.latQuarter * 15);
    f.fields.push_back({"Latitude (coarse)", 64, 10, buf});
    std::snprintf(buf, sizeof buf, "%c %d\xC2\xB0%02d'", pos.lonSign ? 'W' : 'E', pos.lonDeg,
                  pos.lonQuarter * 15);
    f.fields.push_back({"Longitude (coarse)", 74, 11, buf});
    f.fields.push_back({"BCH-1", 85, 21, f.bchOk ? "Valid" : "Invalid"});
    f.fields.push_back({"Fixed", 106, 4, "1101"});
    f.fields.push_back({"Position source", 110, 1, p.internalPosition ? "Internal" : "External"});
    f.fields.push_back({"121.5 MHz homing", 111, 1, p.homing121 ? "Yes" : "No"});
    std::snprintf(buf, sizeof buf, "+%d' %d\"", pos.latOffMin, pos.latOffSec4 * 4);
    f.fields.push_back({"Latitude offset", 112, 10, buf});
    std::snprintf(buf, sizeof buf, "+%d' %d\"", pos.lonOffMin, pos.lonOffSec4 * 4);
    f.fields.push_back({"Longitude offset", 122, 10, buf});
    f.fields.push_back({"BCH-2", 132, 12, f.bchOk ? "Valid" : "Invalid"});
    for (auto &fd : f.fields)
        if (fd.value.empty())
            fd.value = bitsToString(f.bits, fd.first, fd.length);

    return f;
}

bool check406Bch(const std::array<uint8_t, 144> &bits)
{
    return bchRemainderZero(bits.data() + 24, 61, kBch1, 22)
           && bchRemainderZero(bits.data() + 106, 26, kBch2, 13);
}

bool decode406Position(const std::array<uint8_t, 144> &bits, double &lat, double &lon)
{
    const int latS = bits[64];
    const double latCoarse = bitsValue(bits, 65, 7) + bitsValue(bits, 72, 2) * 15.0 / 60.0;
    const int lonS = bits[74];
    const double lonCoarse = bitsValue(bits, 75, 8) + bitsValue(bits, 83, 2) * 15.0 / 60.0;

    const double latOffSign = bits[112] ? 1.0 : -1.0;
    const double latOff = bitsValue(bits, 113, 5) / 60.0 + bitsValue(bits, 118, 4) * 4.0 / 3600.0;
    const double lonOffSign = bits[122] ? 1.0 : -1.0;
    const double lonOff = bitsValue(bits, 123, 5) / 60.0 + bitsValue(bits, 128, 4) * 4.0 / 3600.0;

    lat = latCoarse + latOffSign * latOff;
    lon = lonCoarse + lonOffSign * lonOff;
    if (latS)
        lat = -lat;
    if (lonS)
        lon = -lon;
    return true;
}

namespace {
std::vector<LevelSegment> biphaseSegments(const Frame406 &frame, double t0, double carrierSec,
                                          double &endTime)
{
    std::vector<LevelSegment> segs;
    segs.reserve(2 + 2 * frame.bits.size());
    segs.push_back({t0, 0.0}); // unmodulated carrier
    const double tb = 1.0 / kSymbolRate;
    const double start = t0 + carrierSec;
    for (size_t i = 0; i < frame.bits.size(); ++i) {
        // Biphase-L: "1" = high then low, "0" = low then high.
        const double first = frame.bits[i] ? 1.0 : -1.0;
        const double ts = start + static_cast<double>(i) * tb;
        segs.push_back({ts, first});
        segs.push_back({ts + tb * 0.5, -first});
    }
    endTime = start + static_cast<double>(frame.bits.size()) * tb;
    return segs;
}
} // namespace

IqBuffer burst406Iq(const Frame406 &frame, double fs, const Modulation406Params &mod)
{
    double end = 0.0;
    const auto segs = biphaseSegments(frame, 0.0, mod.carrierSec, end);
    const auto baseband = renderShapedLevels(segs, end, fs, mod.riseTimeSec);
    if (mod.mode == Modulation406::PmStandard)
        return phaseModulate(baseband, mod.phaseRad);
    return frequencyModulate(baseband, fs, mod.fmDeviationHz);
}

std::vector<float> burst406Audio(const Frame406 &frame, int sampleRate, int repeats,
                                 double pauseSec, double carrierSec)
{
    std::vector<float> out;
    const size_t pause = static_cast<size_t>(pauseSec * sampleRate);
    out.insert(out.end(), pause, 0.0f);
    for (int r = 0; r < std::max(1, repeats); ++r) {
        double end = 0.0;
        const auto segs = biphaseSegments(frame, 0.0, carrierSec, end);
        auto audio = renderShapedLevels(segs, end, sampleRate, 150e-6);
        for (float s : audio)
            out.push_back(0.8f * s);
        out.insert(out.end(), pause, 0.0f);
    }
    return out;
}

bool parseCoordinate(const std::string &input, const char *hemi, double &value)
{
    // Normalise: uppercase ASCII, map degree/prime symbols to spaces.
    std::string s;
    for (size_t i = 0; i < input.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(input[i]);
        if (c >= 0x80) {
            s.push_back(' '); // any UTF-8 byte (°, ′, ″, º ...) is a separator
            continue;
        }
        s.push_back(static_cast<char>(std::toupper(c)));
    }
    // Trim
    const auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    if (s.empty())
        return false;

    int hemiSign = 0; // 0 = not given
    auto hemiOf = [&](char c) -> int {
        if (c == hemi[0])
            return 1;
        if (c == hemi[1])
            return -1;
        return 0;
    };
    if (int h = hemiOf(s.back()); h != 0) {
        hemiSign = h;
        s.pop_back();
    } else if (int h2 = hemiOf(s.front()); h2 != 0) {
        hemiSign = h2;
        s.erase(s.begin());
    }

    bool negative = false;
    std::string cleaned;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '-' && cleaned.find_first_not_of(' ') == std::string::npos) {
            negative = true;
            continue;
        }
        if (c == '+' && cleaned.find_first_not_of(' ') == std::string::npos)
            continue;
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.')
            cleaned.push_back(c);
        else if (c == ',') // decimal comma
            cleaned.push_back('.');
        else
            cleaned.push_back(' ');
    }

    std::istringstream iss(cleaned);
    iss.imbue(std::locale::classic());
    std::vector<double> nums;
    double x;
    while (iss >> x)
        nums.push_back(x);
    if (!iss.eof() || nums.empty() || nums.size() > 3)
        return false;

    double v = nums[0];
    if (nums.size() >= 2) {
        if (nums[1] < 0.0 || nums[1] >= 60.0 || std::floor(nums[0]) != nums[0])
            return false;
        v += nums[1] / 60.0;
    }
    if (nums.size() == 3) {
        if (nums[2] < 0.0 || nums[2] >= 60.0 || std::floor(nums[1]) != nums[1])
            return false;
        v += nums[2] / 3600.0;
    }
    if (negative && hemiSign != 0)
        return false; // ambiguous: "-43 N"
    if (negative || hemiSign < 0)
        v = -v;

    const double limit = hemi[0] == 'N' ? 90.0 : 180.0;
    if (std::fabs(v) > limit)
        return false;
    value = v;
    return true;
}

std::string formatDms(double value, bool latitude)
{
    const char h = latitude ? (value < 0 ? 'S' : 'N') : (value < 0 ? 'W' : 'E');
    double a = std::fabs(value);
    int d = static_cast<int>(a);
    double mTotal = (a - d) * 60.0;
    int m = static_cast<int>(mTotal);
    double s = (mTotal - m) * 60.0;
    if (s >= 59.95) {
        s = 0.0;
        if (++m == 60) {
            m = 0;
            ++d;
        }
    }
    char buf[48];
    std::snprintf(buf, sizeof buf, "%d\xC2\xB0%02d'%04.1f\"%c", d, m, s, h);
    return buf;
}

} // namespace sargen::dsp
