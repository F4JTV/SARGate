// SPDX-License-Identifier: GPL-3.0-or-later
#include "Aprs.h"

#include <cctype>
#include <cmath>
#include <cstdio>

namespace sargate::core::aprs {

namespace {

std::string upper(const std::string &s)
{
    std::string r;
    r.reserve(s.size());
    for (char c : s)
        r.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    return r;
}

std::string trim(const std::string &s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return {};
    const size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(a, e - a + 1);
}

// Latitude "DDMM.mmN", longitude "DDDMM.mmE" (APRS uncompressed position).
std::string aprsCoordinate(double value, bool latitude)
{
    const double a = std::fabs(value);
    int deg = static_cast<int>(a);
    // Hundredths of a minute, rounded once so 59.996' becomes the next degree.
    long hundredths = std::lround((a - deg) * 6000.0);
    if (hundredths >= 6000) {
        hundredths -= 6000;
        ++deg;
    }
    char buf[32];
    if (latitude)
        std::snprintf(buf, sizeof buf, "%02d%02ld.%02ld%c", deg, hundredths / 100, hundredths % 100,
                      value < 0 ? 'S' : 'N');
    else
        std::snprintf(buf, sizeof buf, "%03d%02ld.%02ld%c", deg, hundredths / 100, hundredths % 100,
                      value < 0 ? 'W' : 'E');
    return buf;
}

void appendAddress(std::vector<uint8_t> &out, const std::string &call, bool last, bool commandBit)
{
    Callsign c;
    if (!parseCallsign(call, c))
        c.base = upper(call).substr(0, 6);
    for (size_t i = 0; i < 6; ++i) {
        const char ch = i < c.base.size() ? c.base[i] : ' ';
        out.push_back(static_cast<uint8_t>(static_cast<uint8_t>(ch) << 1));
    }
    uint8_t ssid = static_cast<uint8_t>(0x60 | ((c.ssid & 0x0F) << 1));
    if (commandBit)
        ssid |= 0x80;
    if (last)
        ssid |= 0x01;
    out.push_back(ssid);
}

void putLe32(std::vector<uint8_t> &v, size_t at, uint32_t x)
{
    v[at] = static_cast<uint8_t>(x & 0xFF);
    v[at + 1] = static_cast<uint8_t>((x >> 8) & 0xFF);
    v[at + 2] = static_cast<uint8_t>((x >> 16) & 0xFF);
    v[at + 3] = static_cast<uint8_t>((x >> 24) & 0xFF);
}

void putCall10(std::vector<uint8_t> &v, size_t at, const std::string &call)
{
    const std::string c = upper(call);
    for (size_t i = 0; i < 10; ++i)
        v[at + i] = i < c.size() ? static_cast<uint8_t>(c[i]) : 0;
}

std::vector<uint8_t> agwHeader(int port, char kind, const std::string &from, const std::string &to,
                               size_t dataLen)
{
    std::vector<uint8_t> h(36, 0);
    h[0] = static_cast<uint8_t>(port & 0xFF);
    h[4] = static_cast<uint8_t>(kind);
    h[6] = 0xF0;
    putCall10(h, 8, from);
    putCall10(h, 18, to);
    putLe32(h, 28, static_cast<uint32_t>(dataLen));
    return h;
}

} // namespace

bool parseCallsign(const std::string &text, Callsign &out)
{
    const std::string t = upper(trim(text));
    const size_t dash = t.find('-');
    const std::string base = t.substr(0, dash);
    if (base.empty() || base.size() > 6)
        return false;
    for (char c : base)
        if (!std::isalnum(static_cast<unsigned char>(c)))
            return false;
    int ssid = 0;
    if (dash != std::string::npos) {
        const std::string s = t.substr(dash + 1);
        if (s.empty() || s.size() > 2)
            return false;
        for (char c : s)
            if (!std::isdigit(static_cast<unsigned char>(c)))
                return false;
        ssid = std::stoi(s);
        if (ssid > 15)
            return false;
    }
    out.base = base;
    out.ssid = ssid;
    return true;
}

std::string formatCallsign(const Callsign &c)
{
    return c.ssid ? c.base + "-" + std::to_string(c.ssid) : c.base;
}

int passcode(const std::string &callsign)
{
    std::string base = upper(trim(callsign));
    const size_t dash = base.find('-');
    if (dash != std::string::npos)
        base = base.substr(0, dash);
    int hash = 0x73e2;
    for (size_t i = 0; i < base.size(); i += 2) {
        hash ^= static_cast<unsigned char>(base[i]) << 8;
        if (i + 1 < base.size())
            hash ^= static_cast<unsigned char>(base[i + 1]);
    }
    return hash & 0x7fff;
}

Symbol symbolFor(BeaconKind kind, SymbolMode mode)
{
    if (mode == SymbolMode::ByBeaconType) {
        switch (kind) {
        case BeaconKind::Epirb:
            return {'/', 's'}; // ship
        case BeaconKind::Elt:
            return {'/', '\''}; // small aircraft
        case BeaconKind::Plb:
            return {'/', '['}; // person
        default:
            break;
        }
    }
    return {'\\', '!'}; // emergency
}

std::string objectName(const Beacon406 &beacon)
{
    std::string name;
    if (beacon.mmsi.size() == 9) {
        name = beacon.mmsi;
    } else if (beacon.hexId15.size() == 15) {
        // Hex digit k of the 15 Hex ID holds bits 26+4k .. 29+4k. The last
        // digits of a location-protocol ID are the default position bits
        // (always ...FFBFF), so take the 9 digits that carry the identity:
        //   location protocols: digits 2-10, bits 34-69 (identity in 41-66)
        //   user protocols:     digits 3-11, bits 38-73 (identity in 40-73)
        name = beacon.hexId15.substr(beacon.userProtocol ? 3 : 2, 9);
    } else {
        name = beacon.hexId15;
    }
    name.resize(9, ' ');
    return name;
}

std::string objectComment(const Beacon406 &beacon, bool exercise)
{
    std::string c;
    if (exercise)
        c += "[EXERCISE] ";
    if (beacon.testProtocol)
        c += "[TEST] ";
    c += "406 ";
    if (beacon.kind != BeaconKind::Test)
        c += std::string(beaconKindTag(beacon.kind)) + " ";
    c += beacon.hexId15;
    const size_t kMax = 43;
    if (c.size() > kMax)
        c.resize(kMax);
    for (const std::string &extra :
         {beacon.countryIso.empty() ? std::string() : " " + beacon.countryIso,
          beacon.homing == 1 ? std::string(" 121.5") : std::string()}) {
        if (!extra.empty() && c.size() + extra.size() <= kMax)
            c += extra;
    }
    return c;
}

std::string objectInfo(const std::string &name, double lat, double lon, Symbol symbol,
                       const std::string &comment, std::time_t utc)
{
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &utc);
#else
    gmtime_r(&utc, &tm);
#endif
    char ts[8];
    std::snprintf(ts, sizeof ts, "%02d%02d%02dz", tm.tm_mday, tm.tm_hour, tm.tm_min);
    std::string n = name;
    n.resize(9, ' ');
    std::string info = ";" + n + "*" + ts + aprsCoordinate(lat, true);
    info.push_back(symbol.table);
    info += aprsCoordinate(lon, false);
    info.push_back(symbol.code);
    info += comment;
    return info;
}

std::string tnc2(const std::string &source, const std::string &destination,
                 const std::vector<std::string> &path, const std::string &info)
{
    std::string s = upper(source) + ">" + upper(destination);
    for (const std::string &p : path)
        s += "," + upper(p);
    return s + ":" + info;
}

std::vector<std::string> splitPath(const std::string &text)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : text) {
        if (c == ',' || c == ' ') {
            if (!trim(cur).empty())
                out.push_back(upper(trim(cur)));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!trim(cur).empty())
        out.push_back(upper(trim(cur)));
    return out;
}

bool validRfPath(const std::vector<std::string> &path)
{
    if (path.size() > 8)
        return false;
    Callsign c;
    for (const std::string &p : path)
        if (!parseCallsign(p, c))
            return false;
    return true;
}

std::vector<uint8_t> ax25UiFrame(const std::string &source, const std::string &destination,
                                 const std::vector<std::string> &path, const std::string &info)
{
    std::vector<uint8_t> f;
    f.reserve(14 + 7 * path.size() + 2 + info.size());
    appendAddress(f, destination, false, true);
    appendAddress(f, source, path.empty(), false);
    for (size_t i = 0; i < path.size(); ++i)
        appendAddress(f, path[i], i + 1 == path.size(), false);
    f.push_back(0x03); // UI
    f.push_back(0xF0); // no layer 3
    f.insert(f.end(), info.begin(), info.end());
    return f;
}

std::vector<uint8_t> kissFrame(const std::vector<uint8_t> &ax25, int port)
{
    constexpr uint8_t FEND = 0xC0, FESC = 0xDB, TFEND = 0xDC, TFESC = 0xDD;
    std::vector<uint8_t> k;
    k.reserve(ax25.size() + 8);
    k.push_back(FEND);
    k.push_back(static_cast<uint8_t>((port & 0x0F) << 4)); // data frame
    for (uint8_t b : ax25) {
        if (b == FEND) {
            k.push_back(FESC);
            k.push_back(TFEND);
        } else if (b == FESC) {
            k.push_back(FESC);
            k.push_back(TFESC);
        } else {
            k.push_back(b);
        }
    }
    k.push_back(FEND);
    return k;
}

std::vector<uint8_t> agwpeRegister(const std::string &callsign)
{
    return agwHeader(0, 'X', callsign, std::string(), 0);
}

std::vector<uint8_t> agwpeUnproto(int port, const std::string &source, const std::string &destination,
                                  const std::vector<std::string> &path, const std::string &info)
{
    std::vector<uint8_t> data;
    if (!path.empty()) {
        data.push_back(static_cast<uint8_t>(path.size()));
        for (const std::string &p : path) {
            std::vector<uint8_t> call(10, 0);
            putCall10(call, 0, p);
            data.insert(data.end(), call.begin(), call.end());
        }
    }
    data.insert(data.end(), info.begin(), info.end());
    std::vector<uint8_t> frame = agwHeader(port, path.empty() ? 'M' : 'V', source, destination, data.size());
    frame.insert(frame.end(), data.begin(), data.end());
    return frame;
}

} // namespace sargate::core::aprs
