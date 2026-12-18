// SPDX-License-Identifier: GPL-3.0-or-later
#include "Message406.h"

#include "Geo.h"
#include "MidTable.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace sargate::core {

namespace {

std::string fmt(const char *format, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, format);
    std::vsnprintf(buf, sizeof buf, format, ap);
    va_end(ap);
    return buf;
}

std::string groupOf(int first)
{
    if (first <= 24)
        return "sync";
    if (first <= 85)
        return "pdf1";
    if (first <= 106)
        return "bch1";
    if (first <= 132)
        return "pdf2";
    return "bch2";
}

class Parser
{
public:
    Parser(const Frame144 &bits, Beacon406 &out) : b(bits), m(out) {}

    void run();

private:
    uint32_t v(int first, int last) const { return bitsValue(b, first, last); }
    void add(int first, int last, const std::string &name, const std::string &value = {})
    {
        Field406 f;
        f.first = first;
        f.last = last;
        f.name = name;
        f.value = value.empty() ? bitsString(b, first, last) : value;
        f.group = (!m.longMessage && first >= 107) ? "open" : groupOf(first);
        m.fields.push_back(std::move(f));
    }
    std::string baudotString(int first, int count, int width) const
    {
        std::string s;
        for (int i = 0; i < count; ++i) {
            const unsigned code = v(first + i * width, first + (i + 1) * width - 1);
            s.push_back(width == 6 ? baudot6(code) : baudot5(code));
        }
        return s;
    }
    static std::string trim(const std::string &s)
    {
        const size_t a = s.find_first_not_of(' ');
        if (a == std::string::npos)
            return {};
        const size_t e = s.find_last_not_of(' ');
        return s.substr(a, e - a + 1);
    }
    void setMmsi(uint32_t last6)
    {
        m.mmsi = fmt("%03d%06u", m.countryCode % 1000, last6 % 1000000u);
    }
    void auxDevice(int first)
    {
        static const char *names[] = {"None", "121.5 MHz", "9 GHz SART", "Other"};
        m.homing = static_cast<int>(v(first, first + 1));
        add(first, first + 1, "Auxiliary radio-locating device", names[m.homing]);
    }
    void hexIds();

    void standardLocation();
    void nationalLocation();
    void rlsLocation(bool eltDt);
    void userProtocol();
    void userLocationPdf2();
    void openField();

    void setPosition(double lat, double lon, const char *resolution, bool coarse)
    {
        m.hasPosition = true;
        m.latitude = lat;
        m.longitude = lon;
        m.positionResolution = resolution;
        m.coarsePositionOnly = coarse;
    }

    const Frame144 &b;
    Beacon406 &m;
};

void Parser::run()
{
    m.longMessage = b[24] != 0;
    m.userProtocol = b[25] != 0;
    m.countryCode = static_cast<int>(v(27, 36));
    if (const MidEntry *e = findMid(m.countryCode)) {
        m.countryKnown = true;
        m.countryName = e->country;
        m.countryIso = e->iso2;
    } else {
        m.countryName = "Unknown";
    }

    add(1, 15, "Bit sync", "15 x 1");
    add(16, 24, "Frame sync", m.selfTest ? "Self-test (011010000)" : "Normal (000101111)");
    add(25, 25, "Format flag", m.longMessage ? "Long message" : "Short message");
    add(26, 26, "Protocol flag", m.userProtocol ? "User protocol" : "Location protocol");
    add(27, 36, "Country code",
        fmt("%d - %s", m.countryCode, m.countryName.c_str()));

    bool knownProtocol = true;
    if (m.userProtocol) {
        userProtocol();
        knownProtocol = m.protocolCode != 0b101;
    } else {
        m.protocolCode = static_cast<int>(v(37, 40));
        switch (m.protocolCode) {
        case 0b0010:
        case 0b0011:
        case 0b0100:
        case 0b0101:
        case 0b0110:
        case 0b0111:
        case 0b1100:
        case 0b1110:
            standardLocation();
            break;
        case 0b1000:
        case 0b1010:
        case 0b1011:
        case 0b1111:
            nationalLocation();
            break;
        case 0b1101:
            rlsLocation(false);
            break;
        case 0b1001:
            rlsLocation(true);
            break;
        default:
            knownProtocol = false;
            m.family = ProtocolFamily::Unknown;
            m.protocolName = "Unknown location protocol";
            add(37, 40, "Protocol code", fmt("%s (spare)", bitsString(b, 37, 40).c_str()));
            add(41, 85, "Data");
            break;
        }
        // Location protocols only exist as long messages.
        if (!m.longMessage)
            knownProtocol = false;
    }

    add(86, 106, "BCH-1", "Valid");
    if (m.longMessage) {
        if (m.family == ProtocolFamily::Unknown)
            add(107, 132, "PDF-2");
        add(133, 144, "BCH-2", "Valid");
    } else {
        openField();
    }

    m.testProtocol = m.kind == BeaconKind::Test;
    m.plausible = m.countryKnown && knownProtocol && m.fixedBitsOk;
    hexIds();
}

void Parser::hexIds()
{
    Frame144 id = b;
    switch (m.family) {
    case ProtocolFamily::StandardLocation:
        setBits(id, 65, 85, 0b0'111111111'0'1111111111ull);
        break;
    case ProtocolFamily::NationalLocation:
        setBits(id, 59, 85, 0b0'1111111'00000'0'11111111'00000ull);
        break;
    case ProtocolFamily::RlsLocation:
    case ProtocolFamily::EltDtLocation:
        setBits(id, 67, 85, 0b0'11111111'0'111111111ull);
        break;
    default:
        break;
    }
    m.hexId15 = bitsHex(id, 26, 85);
    m.hexMessage = bitsHex(b, 25, m.longMessage ? 144 : 112);
}

void Parser::standardLocation()
{
    m.family = ProtocolFamily::StandardLocation;
    const char *name = "";
    switch (m.protocolCode) {
    case 0b0010:
        name = "EPIRB - MMSI";
        m.kind = BeaconKind::Epirb;
        break;
    case 0b0011:
        name = "ELT - 24-bit aircraft address";
        m.kind = BeaconKind::Elt;
        break;
    case 0b0100:
        name = "ELT - serial";
        m.kind = BeaconKind::Elt;
        break;
    case 0b0101:
        name = "ELT - aircraft operator designator";
        m.kind = BeaconKind::Elt;
        break;
    case 0b0110:
        name = "EPIRB - serial";
        m.kind = BeaconKind::Epirb;
        break;
    case 0b0111:
        name = "PLB - serial";
        m.kind = BeaconKind::Plb;
        break;
    case 0b1100:
        name = "Ship security (SSAS)";
        m.kind = BeaconKind::ShipSecurity;
        break;
    case 0b1110:
        name = "Standard location test";
        m.kind = BeaconKind::Test;
        break;
    }
    m.protocolName = std::string("Standard location: ") + name;
    add(37, 40, "Protocol code", name);

    switch (m.protocolCode) {
    case 0b0010: {
        const uint32_t last6 = v(41, 60);
        setMmsi(last6);
        add(41, 60, "MMSI (last 6 digits)", fmt("%06u -> MMSI %s", last6, m.mmsi.c_str()));
        add(61, 64, "Specific beacon number", std::to_string(v(61, 64)));
        m.identification = fmt("MMSI %s, beacon %u", m.mmsi.c_str(), v(61, 64));
        break;
    }
    case 0b1100: {
        const uint32_t last6 = v(41, 60);
        setMmsi(last6);
        add(41, 60, "MMSI (last 6 digits)", fmt("%06u -> MMSI %s", last6, m.mmsi.c_str()));
        add(61, 64, "Spare");
        m.identification = fmt("MMSI %s", m.mmsi.c_str());
        break;
    }
    case 0b0011: {
        const uint32_t addr = v(41, 64);
        add(41, 64, "Aircraft 24-bit address", fmt("%06X (octal %08o)", addr, addr));
        m.identification = fmt("Aircraft address %06X", addr);
        break;
    }
    case 0b0101: {
        const std::string op = baudotString(41, 3, 5);
        add(41, 55, "Aircraft operator designator", op);
        add(56, 64, "Serial number", std::to_string(v(56, 64)));
        m.identification = fmt("Operator %s, S/N %u", op.c_str(), v(56, 64));
        break;
    }
    case 0b0100:
    case 0b0110:
    case 0b0111:
        add(41, 50, "C/S type approval certificate", std::to_string(v(41, 50)));
        add(51, 64, "Serial number", std::to_string(v(51, 64)));
        m.identification = fmt("TAC %u, S/N %u", v(41, 50), v(51, 64));
        break;
    default:
        add(41, 64, "Test data", fmt("%06X", v(41, 64)));
        m.identification = fmt("Test data %06X", v(41, 64));
        break;
    }

    // PDF-1 coarse position, 1/4 degree steps.
    const bool latS = b[64] != 0;
    const uint32_t latQ = v(66, 74);
    const bool lonW = b[74] != 0;
    const uint32_t lonQ = v(76, 85);
    const bool coarseDefault = !latS && latQ == 511 && !lonW && lonQ == 1023;
    const bool coarseValid = latQ <= 360 && lonQ <= 720;
    add(65, 74, "Latitude (coarse)",
        coarseDefault ? "Default (no position)"
                      : fmt("%c %.2f deg", latS ? 'S' : 'N', latQ / 4.0));
    add(75, 85, "Longitude (coarse)",
        coarseDefault ? "Default (no position)"
                      : fmt("%c %.2f deg", lonW ? 'W' : 'E', lonQ / 4.0));

    // PDF-2
    m.fixedBitsOk = v(107, 110) == 0b1101;
    add(107, 110, "Fixed (1101)", m.fixedBitsOk ? "1101" : bitsString(b, 107, 110) + " (expected 1101)");
    m.positionSource = b[110];
    add(111, 111, "Position data source", m.positionSource ? "Internal navigation device" : "External navigation device");
    m.homing = b[111] ? 1 : 0;
    add(112, 112, "121.5 MHz homing", m.homing ? "Yes" : "No");

    const double latSign = b[112] ? 1.0 : -1.0;
    const uint32_t latMin = v(114, 118), latSec4 = v(119, 122);
    const double lonSign = b[122] ? 1.0 : -1.0;
    const uint32_t lonMin = v(124, 128), lonSec4 = v(129, 132);
    const bool offsetValid = latMin <= 30 && latSec4 <= 14 && lonMin <= 30 && lonSec4 <= 14;
    add(113, 122, "Latitude offset",
        offsetValid ? fmt("%c%u' %u\"", b[112] ? '+' : '-', latMin, latSec4 * 4) : "Default (no offset)");
    add(123, 132, "Longitude offset",
        offsetValid ? fmt("%c%u' %u\"", b[122] ? '+' : '-', lonMin, lonSec4 * 4) : "Default (no offset)");

    if (!coarseDefault && coarseValid) {
        double lat = latQ / 4.0;
        double lon = lonQ / 4.0;
        if (offsetValid) {
            lat += latSign * (latMin / 60.0 + latSec4 * 4.0 / 3600.0);
            lon += lonSign * (lonMin / 60.0 + lonSec4 * 4.0 / 3600.0);
        }
        if (latS)
            lat = -lat;
        if (lonW)
            lon = -lon;
        if (std::fabs(lat) <= 90.0 && std::fabs(lon) <= 180.0)
            setPosition(lat, lon, offsetValid ? "4 seconds" : "15 minutes", !offsetValid);
    }
}

void Parser::nationalLocation()
{
    m.family = ProtocolFamily::NationalLocation;
    const char *name = "";
    switch (m.protocolCode) {
    case 0b1000:
        name = "National ELT";
        m.kind = BeaconKind::Elt;
        break;
    case 0b1010:
        name = "National EPIRB";
        m.kind = BeaconKind::Epirb;
        break;
    case 0b1011:
        name = "National PLB";
        m.kind = BeaconKind::Plb;
        break;
    default:
        name = "National location test";
        m.kind = BeaconKind::Test;
        break;
    }
    m.protocolName = std::string("National location: ") + name;
    add(37, 40, "Protocol code", name);
    add(41, 58, "National ID", std::to_string(v(41, 58)));
    m.identification = fmt("National ID %u", v(41, 58));

    const bool latS = b[58] != 0;
    const uint32_t latDeg = v(60, 66), latMin2 = v(67, 71);
    const bool lonW = b[71] != 0;
    const uint32_t lonDeg = v(73, 80), lonMin2 = v(81, 85);
    const bool coarseValid = latDeg <= 90 && lonDeg <= 180 && latMin2 <= 29 && lonMin2 <= 29;
    add(59, 71, "Latitude",
        coarseValid ? fmt("%c %u deg %u'", latS ? 'S' : 'N', latDeg, latMin2 * 2) : "Default (no position)");
    add(72, 85, "Longitude",
        coarseValid ? fmt("%c %u deg %u'", lonW ? 'W' : 'E', lonDeg, lonMin2 * 2) : "Default (no position)");

    m.fixedBitsOk = v(107, 109) == 0b110;
    add(107, 109, "Fixed (110)", m.fixedBitsOk ? "110" : bitsString(b, 107, 109) + " (expected 110)");
    const bool deltaFlag = b[109] != 0;
    add(110, 110, "Additional data flag", deltaFlag ? "Position offset" : "National use");
    m.positionSource = b[110];
    add(111, 111, "Position data source", m.positionSource ? "Internal navigation device" : "External navigation device");
    m.homing = b[111] ? 1 : 0;
    add(112, 112, "121.5 MHz homing", m.homing ? "Yes" : "No");

    bool offsetValid = false;
    double dLat = 0.0, dLon = 0.0;
    if (deltaFlag) {
        const uint32_t laMin = v(114, 115), laSec4 = v(116, 119);
        const uint32_t loMin = v(121, 122), loSec4 = v(123, 126);
        offsetValid = laSec4 <= 14 && loSec4 <= 14;
        dLat = (b[112] ? 1.0 : -1.0) * (laMin / 60.0 + laSec4 * 4.0 / 3600.0);
        dLon = (b[119] ? 1.0 : -1.0) * (loMin / 60.0 + loSec4 * 4.0 / 3600.0);
        add(113, 119, "Latitude offset",
            offsetValid ? fmt("%c%u' %u\"", b[112] ? '+' : '-', laMin, laSec4 * 4) : "Default (no offset)");
        add(120, 126, "Longitude offset",
            offsetValid ? fmt("%c%u' %u\"", b[119] ? '+' : '-', loMin, loSec4 * 4) : "Default (no offset)");
    } else {
        add(113, 126, "National use");
    }
    add(127, 132, "Additional beacon ID", std::to_string(v(127, 132)));

    if (coarseValid) {
        double lat = latDeg + latMin2 * 2.0 / 60.0 + (offsetValid ? dLat : 0.0);
        double lon = lonDeg + lonMin2 * 2.0 / 60.0 + (offsetValid ? dLon : 0.0);
        if (latS)
            lat = -lat;
        if (lonW)
            lon = -lon;
        if (std::fabs(lat) <= 90.0 && std::fabs(lon) <= 180.0)
            setPosition(lat, lon, offsetValid ? "4 seconds" : "2 minutes", !offsetValid);
    }
}

void Parser::rlsLocation(bool eltDt)
{
    m.family = eltDt ? ProtocolFamily::EltDtLocation : ProtocolFamily::RlsLocation;
    if (!eltDt) {
        static const char *types[] = {"ELT", "EPIRB", "PLB", "Test"};
        const uint32_t type = v(41, 42);
        static const BeaconKind kinds[] = {BeaconKind::Elt, BeaconKind::Epirb, BeaconKind::Plb,
                                           BeaconKind::Test};
        m.kind = kinds[type];
        m.protocolName = std::string("RLS location: ") + types[type];
        add(37, 40, "Protocol code", "Return-link service (RLS)");
        add(41, 42, "Beacon type", types[type]);
        if (v(43, 46) == 0b1111) {
            const uint32_t last6 = v(47, 66);
            setMmsi(last6);
            add(43, 46, "MMSI option", "1111");
            add(47, 66, "MMSI (last 6 digits)", fmt("%06u -> MMSI %s", last6, m.mmsi.c_str()));
            m.identification = fmt("MMSI %s", m.mmsi.c_str());
        } else {
            add(43, 52, "TAC or national RLS number", std::to_string(v(43, 52)));
            add(53, 66, "Serial number", std::to_string(v(53, 66)));
            m.identification = fmt("TAC %u, S/N %u", v(43, 52), v(53, 66));
        }
    } else {
        m.kind = BeaconKind::Elt;
        m.protocolName = "ELT(DT) location";
        add(37, 40, "Protocol code", "ELT(DT) - distress tracking");
        const uint32_t idType = v(41, 42);
        static const char *idTypes[] = {"24-bit aircraft address", "Operator designator and serial",
                                        "TAC and serial", "Reserved"};
        add(41, 42, "Identity type", idTypes[idType]);
        const uint32_t ident = v(43, 66);
        if (ident == 0 || ident == 0xFFFFFFu) {
            m.kind = BeaconKind::Test;
            m.protocolName = "ELT(DT) location test";
        }
        switch (idType) {
        case 0:
            add(43, 66, "Aircraft 24-bit address", fmt("%06X", ident));
            m.identification = fmt("Aircraft address %06X", ident);
            break;
        case 1: {
            const std::string op = baudotString(43, 3, 5);
            add(43, 57, "Aircraft operator designator", op);
            add(58, 66, "Serial number", std::to_string(v(58, 66)));
            m.identification = fmt("Operator %s, S/N %u", op.c_str(), v(58, 66));
            break;
        }
        case 2:
            add(43, 52, "C/S type approval certificate", std::to_string(v(43, 52)));
            add(53, 66, "Serial number", std::to_string(v(53, 66)));
            m.identification = fmt("TAC %u, S/N %u", v(43, 52), v(53, 66));
            break;
        default:
            add(43, 66, "Identity");
            m.identification = fmt("Identity %06X", ident);
            break;
        }
        m.cancellation = v(67, 75) == 0b1'11111010u && v(76, 85) == 0b1'111111010u
                         && v(107, 114) == 0b00111100u;
    }

    const bool latS = b[66] != 0;
    const uint32_t latH = v(68, 75);
    const bool lonW = b[75] != 0;
    const uint32_t lonH = v(77, 85);
    const bool coarseValid = latH <= 180 && lonH <= 360 && !m.cancellation;
    add(67, 75, "Latitude (coarse)",
        m.cancellation ? "Cancellation"
        : coarseValid  ? fmt("%c %.1f deg", latS ? 'S' : 'N', latH / 2.0)
                       : "Default (no position)");
    add(76, 85, "Longitude (coarse)",
        m.cancellation ? "Cancellation"
        : coarseValid  ? fmt("%c %.1f deg", lonW ? 'W' : 'E', lonH / 2.0)
                       : "Default (no position)");

    bool offsetsPresent = true;
    if (!eltDt) {
        m.positionSource = b[106];
        add(107, 107, "Position data source", m.positionSource ? "Internal navigation device" : "External navigation device");
        m.homing = b[107] ? 1 : 0;
        add(108, 108, "121.5 MHz homing", m.homing ? "Yes" : "No");
        add(109, 110, "RLM request capability");
        add(111, 112, "RLM feedback");
        static const char *providers[] = {"Spare", "Galileo", "GLONASS", "Spare"};
        add(113, 114, "RLS provider", providers[v(113, 114)]);
    } else {
        static const char *act[] = {"Manual", "Automatic (beacon)", "Automatic (external)", "Spare"};
        add(107, 108, "Means of activation", act[v(107, 108)]);
        const uint32_t alt = v(109, 112);
        add(109, 112, "Altitude", alt == 15 ? "Not available" : fmt("Code %u", alt));
        const uint32_t fresh = v(113, 114);
        add(113, 114, "Location freshness", fresh == 0 ? "Rotating field" : fmt("Code %u", fresh));
        if (fresh == 0) {
            offsetsPresent = false;
            add(115, 117, "Rotating field type");
            add(118, 132, "Operator designator", baudotString(118, 3, 5));
        }
    }

    bool offsetValid = false;
    double dLat = 0.0, dLon = 0.0;
    if (offsetsPresent) {
        const uint32_t laMin = v(116, 119), laSec4 = v(120, 123);
        const uint32_t loMin = v(125, 128), loSec4 = v(129, 132);
        offsetValid = laSec4 <= 14 && loSec4 <= 14;
        dLat = (b[114] ? 1.0 : -1.0) * (laMin / 60.0 + laSec4 * 4.0 / 3600.0);
        dLon = (b[123] ? 1.0 : -1.0) * (loMin / 60.0 + loSec4 * 4.0 / 3600.0);
        add(115, 123, "Latitude offset",
            offsetValid ? fmt("%c%u' %u\"", b[114] ? '+' : '-', laMin, laSec4 * 4) : "Default (no offset)");
        add(124, 132, "Longitude offset",
            offsetValid ? fmt("%c%u' %u\"", b[123] ? '+' : '-', loMin, loSec4 * 4) : "Default (no offset)");
    }

    if (coarseValid) {
        double lat = latH / 2.0 + (offsetValid ? dLat : 0.0);
        double lon = lonH / 2.0 + (offsetValid ? dLon : 0.0);
        if (latS)
            lat = -lat;
        if (lonW)
            lon = -lon;
        if (std::fabs(lat) <= 90.0 && std::fabs(lon) <= 180.0)
            setPosition(lat, lon, offsetValid ? "4 seconds" : "30 minutes", !offsetValid);
    }
}

void Parser::userProtocol()
{
    m.protocolCode = static_cast<int>(v(37, 39));
    const bool hasLocation = m.longMessage && m.protocolCode != 0b000 && m.protocolCode != 0b100
                             && m.protocolCode != 0b101;
    m.family = hasLocation ? ProtocolFamily::UserLocation : ProtocolFamily::User;
    const char *prefix = hasLocation ? "User-location: " : "User: ";

    switch (m.protocolCode) {
    case 0b010: { // maritime
        m.kind = BeaconKind::Epirb;
        m.protocolName = std::string(prefix) + "Maritime (MMSI / call sign)";
        add(37, 39, "Protocol code", "Maritime user");
        const std::string id = trim(baudotString(40, 6, 6));
        bool digits = !id.empty();
        for (char c : id)
            digits = digits && c >= '0' && c <= '9';
        if (digits) {
            setMmsi(static_cast<uint32_t>(std::stoul(id)));
            add(40, 75, "MMSI (last 6 digits)", id + " -> MMSI " + m.mmsi);
        } else {
            add(40, 75, "Radio call sign", id);
        }
        const char beaconNo = baudot6(v(76, 81));
        add(76, 81, "Specific beacon number", std::string(1, beaconNo));
        add(82, 83, "Spare");
        auxDevice(84);
        m.identification = digits ? fmt("MMSI %s, beacon %c", m.mmsi.c_str(), beaconNo)
                                  : fmt("Call sign %s, beacon %c", id.c_str(), beaconNo);
        break;
    }
    case 0b110: { // radio call sign
        m.kind = BeaconKind::Epirb;
        m.protocolName = std::string(prefix) + "Radio call sign";
        add(37, 39, "Protocol code", "Radio call sign user");
        std::string cs = baudotString(40, 4, 6);
        for (int i = 0; i < 3; ++i) {
            const uint32_t d = v(64 + 4 * i, 67 + 4 * i);
            cs.push_back(d <= 9 ? static_cast<char>('0' + d) : ' ');
        }
        cs = trim(cs);
        add(40, 75, "Radio call sign", cs);
        const char beaconNo = baudot6(v(76, 81));
        add(76, 81, "Specific beacon number", std::string(1, beaconNo));
        add(82, 83, "Spare");
        auxDevice(84);
        m.identification = fmt("Call sign %s, beacon %c", cs.c_str(), beaconNo);
        break;
    }
    case 0b001: { // aviation
        m.kind = BeaconKind::Elt;
        m.protocolName = std::string(prefix) + "Aviation (registration)";
        add(37, 39, "Protocol code", "Aviation user");
        const std::string reg = trim(baudotString(40, 7, 6));
        add(40, 81, "Aircraft registration", reg);
        add(82, 83, "ELT number", std::to_string(v(82, 83)));
        auxDevice(84);
        m.identification = fmt("Registration %s, ELT %u", reg.c_str(), v(82, 83));
        break;
    }
    case 0b011: { // serial
        add(37, 39, "Protocol code", "Serial user");
        const uint32_t type = v(40, 42);
        const char *typeName = "Spare";
        switch (type) {
        case 0b000:
            typeName = "ELT with serial number";
            m.kind = BeaconKind::Elt;
            break;
        case 0b001:
            typeName = "ELT with operator designator and serial";
            m.kind = BeaconKind::Elt;
            break;
        case 0b010:
            typeName = "Float-free EPIRB with serial number";
            m.kind = BeaconKind::Epirb;
            break;
        case 0b011:
            typeName = "ELT with 24-bit aircraft address";
            m.kind = BeaconKind::Elt;
            break;
        case 0b100:
            typeName = "Non float-free EPIRB with serial number";
            m.kind = BeaconKind::Epirb;
            break;
        case 0b110:
            typeName = "PLB with serial number";
            m.kind = BeaconKind::Plb;
            break;
        default:
            break;
        }
        m.protocolName = std::string(prefix) + "Serial - " + typeName;
        add(40, 42, "Beacon type", typeName);
        const bool tacFlag = b[42] != 0;
        add(43, 43, "C/S certificate flag", tacFlag ? "TAC in bits 74-83" : "National use");
        std::string ident;
        if (type == 0b011) {
            const uint32_t addr = v(44, 67);
            add(44, 67, "Aircraft 24-bit address", fmt("%06X", addr));
            add(68, 73, "Additional ELT number", std::to_string(v(68, 73)));
            ident = fmt("Aircraft address %06X", addr);
        } else if (type == 0b001) {
            const std::string op = trim(baudotString(44, 3, 6));
            add(44, 61, "Aircraft operator designator", op);
            add(62, 73, "Serial number", std::to_string(v(62, 73)));
            ident = fmt("Operator %s, S/N %u", op.c_str(), v(62, 73));
        } else {
            add(44, 63, "Serial number", std::to_string(v(44, 63)));
            add(64, 73, "National use");
            ident = fmt("S/N %u", v(44, 63));
        }
        if (tacFlag) {
            add(74, 83, "C/S type approval certificate", std::to_string(v(74, 83)));
            ident += fmt(", TAC %u", v(74, 83));
        } else {
            add(74, 83, "National use");
        }
        auxDevice(84);
        m.identification = ident;
        break;
    }
    case 0b111:
        m.kind = BeaconKind::Test;
        m.protocolName = std::string(prefix) + "Test";
        add(37, 39, "Protocol code", "Test user");
        add(40, 85, "Test data", bitsHex(b, 40, 85));
        m.identification = "Test data " + bitsHex(b, 40, 85);
        break;
    case 0b000:
        m.kind = BeaconKind::Orbitography;
        m.protocolName = "User: Orbitography";
        add(37, 39, "Protocol code", "Orbitography");
        add(40, 85, "Orbitography data", bitsHex(b, 40, 85));
        m.identification = "Orbitography beacon";
        break;
    case 0b100:
        m.kind = BeaconKind::National;
        m.protocolName = "User: National";
        add(37, 39, "Protocol code", "National user");
        add(40, 85, "National use", bitsHex(b, 40, 85));
        m.identification = "National data " + bitsHex(b, 40, 85);
        break;
    default:
        m.protocolName = "User: Spare protocol";
        add(37, 39, "Protocol code", "Spare (101)");
        add(40, 85, "Data", bitsHex(b, 40, 85));
        m.identification = "Unknown";
        break;
    }

    if (hasLocation)
        userLocationPdf2();
    else if (m.longMessage)
        add(107, 132, m.protocolCode == 0b100 ? "National use" : "PDF-2");
}

void Parser::userLocationPdf2()
{
    m.positionSource = b[106];
    add(107, 107, "Position data source", m.positionSource ? "Internal navigation device" : "External navigation device");
    const bool latS = b[107] != 0;
    const uint32_t latDeg = v(109, 115), latMin4 = v(116, 119);
    const bool lonW = b[119] != 0;
    const uint32_t lonDeg = v(121, 128), lonMin4 = v(129, 132);
    const bool valid = latDeg <= 90 && lonDeg <= 180 && latMin4 <= 14 && lonMin4 <= 14;
    add(108, 119, "Latitude",
        valid ? fmt("%c %u deg %u'", latS ? 'S' : 'N', latDeg, latMin4 * 4) : "Default (no position)");
    add(120, 132, "Longitude",
        valid ? fmt("%c %u deg %u'", lonW ? 'W' : 'E', lonDeg, lonMin4 * 4) : "Default (no position)");
    if (valid) {
        double lat = latDeg + latMin4 * 4.0 / 60.0;
        double lon = lonDeg + lonMin4 * 4.0 / 60.0;
        if (latS)
            lat = -lat;
        if (lonW)
            lon = -lon;
        if (std::fabs(lat) <= 90.0 && std::fabs(lon) <= 180.0)
            setPosition(lat, lon, "4 minutes", false);
    }
}

void Parser::openField()
{
    add(107, 112, "Non-protected data field");
}

} // namespace

char baudot6(unsigned code)
{
    switch (code & 0x3Fu) {
    case 0x38: return 'A';
    case 0x33: return 'B';
    case 0x2E: return 'C';
    case 0x32: return 'D';
    case 0x30: return 'E';
    case 0x36: return 'F';
    case 0x2B: return 'G';
    case 0x25: return 'H';
    case 0x2C: return 'I';
    case 0x3A: return 'J';
    case 0x3E: return 'K';
    case 0x29: return 'L';
    case 0x27: return 'M';
    case 0x26: return 'N';
    case 0x23: return 'O';
    case 0x2D: return 'P';
    case 0x3D: return 'Q';
    case 0x2A: return 'R';
    case 0x34: return 'S';
    case 0x21: return 'T';
    case 0x3C: return 'U';
    case 0x2F: return 'V';
    case 0x39: return 'W';
    case 0x37: return 'X';
    case 0x35: return 'Y';
    case 0x31: return 'Z';
    case 0x24: return ' ';
    case 0x18: return '-';
    case 0x17: return '/';
    case 0x0D: return '0';
    case 0x1D: return '1';
    case 0x19: return '2';
    case 0x10: return '3';
    case 0x0A: return '4';
    case 0x01: return '5';
    case 0x15: return '6';
    case 0x1C: return '7';
    case 0x0C: return '8';
    case 0x03: return '9';
    default: return '?';
    }
}

char baudot5(unsigned code)
{
    // Shortened form: letters without their leading 1.
    const char c = baudot6(0x20u | (code & 0x1Fu));
    return (c >= 'A' && c <= 'Z') ? c : '?';
}

const char *beaconKindName(BeaconKind kind)
{
    switch (kind) {
    case BeaconKind::Epirb: return "EPIRB";
    case BeaconKind::Elt: return "ELT";
    case BeaconKind::Plb: return "PLB";
    case BeaconKind::ShipSecurity: return "Ship security alert";
    case BeaconKind::Test: return "Test beacon";
    case BeaconKind::Orbitography: return "Orbitography";
    case BeaconKind::National: return "National";
    default: return "Unknown";
    }
}

const char *beaconKindTag(BeaconKind kind)
{
    switch (kind) {
    case BeaconKind::Epirb: return "EPIRB";
    case BeaconKind::Elt: return "ELT";
    case BeaconKind::Plb: return "PLB";
    case BeaconKind::ShipSecurity: return "SSAS";
    case BeaconKind::Test: return "TEST";
    case BeaconKind::Orbitography: return "ORBIT";
    case BeaconKind::National: return "NAT";
    default: return "BCN";
    }
}

std::string formatLatitude(double lat)
{
    return formatDmsAxis(lat, true);
}

std::string formatLongitude(double lon)
{
    return formatDmsAxis(lon, false);
}

Beacon406 parse406(const Frame144 &bits, bool selfTest)
{
    Beacon406 m;
    m.selfTest = selfTest;
    Parser(bits, m).run();
    return m;
}

} // namespace sargate::core
