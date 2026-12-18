// SPDX-License-Identifier: GPL-3.0-or-later
// Interpretation of a first-generation Cospas-Sarsat 406 MHz message
// (C/S T.001 Annex A): protocol, identification, country, 15 Hex ID and
// encoded position.
#pragma once

#include "Bits.h"

#include <string>
#include <vector>

namespace sargate::core {

enum class BeaconKind { Unknown, Epirb, Elt, Plb, ShipSecurity, Test, Orbitography, National };

enum class ProtocolFamily {
    User,             // user protocol, short message
    UserLocation,     // user protocol, long message with PDF-2 position
    StandardLocation,
    NationalLocation,
    RlsLocation,
    EltDtLocation,
    Unknown
};

struct Field406 {
    int first = 0; // 1-based, inclusive
    int last = 0;
    std::string name;
    std::string value;
    std::string group; // sync, pdf1, bch1, pdf2, bch2, open
};

struct Beacon406 {
    bool longMessage = false;
    bool selfTest = false;
    bool userProtocol = false;
    int protocolCode = 0; // bits 37-39 (user) or 37-40 (location)
    ProtocolFamily family = ProtocolFamily::Unknown;
    std::string protocolName;
    BeaconKind kind = BeaconKind::Unknown;
    bool testProtocol = false;
    bool cancellation = false; // ELT(DT) cancellation message

    int countryCode = 0;
    bool countryKnown = false;
    std::string countryName;
    std::string countryIso;

    std::string hexId15;    // bits 26-85 with location bits at their default
    std::string hexMessage; // bits 25-144 (30 hex) or 25-112 (22 hex)
    std::string identification;
    std::string mmsi; // 9 digits when the message carries an MMSI

    bool hasPosition = false;
    bool coarsePositionOnly = false;
    double latitude = 0.0;  // decimal degrees, + north
    double longitude = 0.0; // decimal degrees, + east
    std::string positionResolution;
    int positionSource = -1; // -1 unknown, 0 external, 1 internal
    int homing = -1;         // -1 unknown, 0 none, 1 121.5 MHz, 2 9 GHz SART, 3 other

    bool fixedBitsOk = true; // fixed PDF-2 pattern of the protocol, when there is one
    bool plausible = false;  // known country, known protocol, fixed bits correct

    std::vector<Field406> fields;
};

// bits must hold a frame whose BCH codes are valid. The message length is
// taken from the format flag (bit 25).
Beacon406 parse406(const Frame144 &bits, bool selfTest);

const char *beaconKindName(BeaconKind kind);
// Short, upper-case tag for APRS comments (EPIRB, ELT, PLB, SSAS, TEST...).
const char *beaconKindTag(BeaconKind kind);

// Modified-Baudot helpers (T.001 Table A3), exposed for the tests.
char baudot6(unsigned code);
char baudot5(unsigned code);

std::string formatLatitude(double lat);  // 43°45'12.0"N
std::string formatLongitude(double lon); // 7°25'32.0"E

} // namespace sargate::core
