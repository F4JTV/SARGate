// SPDX-License-Identifier: GPL-3.0-or-later
// APRS encoding for decoded beacons: object reports, APRS-IS lines and the
// AX.25 / KISS / AGWPE frames that carry them to a TNC.
#pragma once

#include "Message406.h"

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace sargate::core::aprs {

struct Callsign {
    std::string base; // up to 6 characters on RF
    int ssid = 0;     // 0..15
};

// Accepts "F4ABC", "F4ABC-10". Upper-cases the call.
bool parseCallsign(const std::string &text, Callsign &out);
std::string formatCallsign(const Callsign &c);

// APRS-IS passcode of a callsign (SSID ignored).
int passcode(const std::string &callsign);

enum class SymbolMode { ByBeaconType = 0, Emergency = 1 };

struct Symbol {
    char table = '\\';
    char code = '!';
};
Symbol symbolFor(BeaconKind kind, SymbolMode mode);

// Object name: the MMSI when the beacon carries one (9 digits), otherwise the
// 9 characters of the 15 Hex ID that carry the beacon identity.
std::string objectName(const Beacon406 &beacon);

// Comment of at most 43 characters:
//   [EXERCISE] [TEST] 406 EPIRB 9C6000000000001 FR 121.5
// Optional parts at the end are dropped when they do not fit.
std::string objectComment(const Beacon406 &beacon, bool exercise);

// ;NAME_____*DDHHMMzDDMM.mmN/DDDMM.mmE$comment
std::string objectInfo(const std::string &name, double lat, double lon, Symbol symbol,
                       const std::string &comment, std::time_t utc);

// TNC2 monitor format: SRC>DEST,PATH1,PATH2:info
std::string tnc2(const std::string &source, const std::string &destination,
                 const std::vector<std::string> &path, const std::string &info);

// "WIDE1-1,WIDE2-1" -> {"WIDE1-1", "WIDE2-1"}; empty entries removed.
std::vector<std::string> splitPath(const std::string &text);
// Every element must be a valid AX.25 address (6 characters, SSID 0-15).
bool validRfPath(const std::vector<std::string> &path);

// AX.25 UI frame (without FCS): addresses, control 0x03, PID 0xF0, info.
std::vector<uint8_t> ax25UiFrame(const std::string &source, const std::string &destination,
                                 const std::vector<std::string> &path, const std::string &info);

// KISS data frame for TNC port 0..15: FEND, command, escaped data, FEND.
std::vector<uint8_t> kissFrame(const std::vector<uint8_t> &ax25, int port);

// AGWPE frames (36-byte header + data).
std::vector<uint8_t> agwpeRegister(const std::string &callsign);
std::vector<uint8_t> agwpeUnproto(int port, const std::string &source, const std::string &destination,
                                  const std::vector<std::string> &path, const std::string &info);

} // namespace sargate::core::aprs
