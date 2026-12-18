// SPDX-License-Identifier: GPL-3.0-or-later
// Coordinate display formats for beacon positions (WGS84):
// degrees-minutes-seconds, degrees and decimal minutes, decimal degrees,
// UTM and MGRS.
#pragma once

#include <string>

namespace sargate::core {

enum class CoordFormat { Dms = 0, Dm = 1, Dd = 2, Utm = 3, Mgrs = 4 };
constexpr int kCoordFormatCount = 5;

struct UtmCoord {
    bool valid = false; // false in the polar areas (UPS), above 84 N or below 80 S
    int zone = 0;       // 1..60, with the Norway and Svalbard exceptions
    char band = 'N';    // latitude band C..X
    double easting = 0.0;  // metres, false easting 500 000
    double northing = 0.0; // metres, false northing 10 000 000 in the south
};

UtmCoord toUtm(double lat, double lon);

// "32T LP 73247 45681" (1 m, digits truncated as MGRS requires).
// Empty outside the UTM area.
std::string toMgrs(double lat, double lon);

// Full position in the chosen format. decimalPoint is '.' or ','.
// UTM and MGRS fall back to DMS in the polar areas.
//   DMS   43°45'12.0"N  7°25'32.0"E
//   DM    43°45.200'N  7°25.533'E
//   DD    43.75333°N  7.42556°E
//   UTM   32T 373248mE 4845681mN
//   MGRS  32T LP 73247 45681
std::string formatPosition(double lat, double lon, CoordFormat format, char decimalPoint = '.');

// One axis, DMS: 43°45'12.0"N / 7°25'32.0"E.
std::string formatDmsAxis(double value, bool latitude, char decimalPoint = '.');

} // namespace sargate::core
