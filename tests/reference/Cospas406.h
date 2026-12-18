// SPDX-License-Identifier: GPL-3.0-or-later
// Cospas-Sarsat first-generation 406 MHz beacon message (long format,
// Standard Location Protocols) and its modulators.
#pragma once

#include "DspCommon.h"

#include <array>
#include <string>

namespace sargen::dsp {

// Standard Location Protocol codes (frame bits 37-40, 1-based).
enum class Protocol406 : int {
    EpirbMmsi = 0b0010,
    EltAircraftAddress = 0b0011,
    EltSerial = 0b0100,
    EpirbSerial = 0b0110,
    PlbSerial = 0b0111,
    ShipSecurity = 0b1100,
    StandardTest = 0b1110,
};

const char *protocol406Name(Protocol406 p);

struct Beacon406Params {
    double latitude = 0.0;   // decimal degrees, + north
    double longitude = 0.0;  // decimal degrees, + east
    int countryCode = 227;   // MID, 10 bits
    Protocol406 protocol = Protocol406::EpirbSerial;
    // Identification (24 bits, meaning depends on protocol)
    uint32_t mmsi = 0;            // EPIRB-MMSI / ship security: full MMSI, last 6 digits used
    int beaconNumber = 0;         // EPIRB-MMSI: 0..15
    int typeApproval = 123;       // serial protocols: C/S type approval certificate, 10 bits
    int serialNumber = 4567;      // serial protocols: 14 bits
    uint32_t aircraftAddress = 0; // ELT 24-bit address
    uint32_t testData = 0;        // standard test protocol: 24 free bits
    bool selfTest = false;        // self-test frame sync (011010000)
    bool homing121 = true;        // 121.5 MHz auxiliary radio-locating device fitted
    bool internalPosition = true; // position source: internal navigation device
};

struct Field406 {
    const char *name;
    int first; // 0-based bit index in the 144-bit frame
    int length;
    std::string value; // human-readable meaning
};

struct Frame406 {
    std::array<uint8_t, 144> bits{};
    std::string hexMessage; // bits 25-144 (1-based) as 30 hex digits
    std::vector<Field406> fields;
    bool bchOk = false;
    double encodedLatitude = 0.0;  // position a decoder will display
    double encodedLongitude = 0.0;
    double positionErrorMeters = 0.0;
};

Frame406 build406Frame(const Beacon406Params &params);

// Position as decoded from a frame (inverse of the encoder), for verification.
bool decode406Position(const std::array<uint8_t, 144> &bits, double &lat, double &lon);
bool check406Bch(const std::array<uint8_t, 144> &bits);

enum class Modulation406 {
    FmBiphase = 0, // Biphase-L on frequency (for NFM-discriminator decoders such as dec406)
    PmStandard = 1 // Cospas-Sarsat T.001: +/-1.1 rad phase modulation, Biphase-L
};

struct Modulation406Params {
    Modulation406 mode = Modulation406::FmBiphase;
    double fmDeviationHz = 2000.0;
    double phaseRad = 1.1;
    double riseTimeSec = 150e-6;
    double carrierSec = 0.160; // unmodulated carrier before the data
};

// One complete burst (carrier + 144 bits, 520 ms) as cs8 IQ.
IqBuffer burst406Iq(const Frame406 &frame, double fs, const Modulation406Params &mod);

// Biphase-L audio as seen at an NFM discriminator, for decoder tests (WAV).
std::vector<float> burst406Audio(const Frame406 &frame, int sampleRate, int repeats,
                                 double pauseSec, double carrierSec = 0.160);

// Parses "43°45'12.5\"N", "43 45 12.5 N", "43.7535", "-7.425", "43°45.2'N"...
// hemisphereLetters is "NS" for latitude, "EW" for longitude.
bool parseCoordinate(const std::string &text, const char *hemisphereLetters, double &value);
std::string formatDms(double value, bool latitude);

} // namespace sargen::dsp
