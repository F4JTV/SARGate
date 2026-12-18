// SPDX-License-Identifier: GPL-3.0-or-later
// APRS encoding tests.
#include "../src/core/Aprs.h"
#include "../src/core/Message406.h"
#include "reference/Cospas406.h"

#include <cstdio>
#include <string>

using namespace sargate::core;
namespace ref = sargen::dsp;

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

Beacon406 beaconFor(ref::Protocol406 p, double lat, double lon, bool homing = true)
{
    ref::Beacon406Params bp;
    bp.latitude = lat;
    bp.longitude = lon;
    bp.countryCode = 227;
    bp.protocol = p;
    bp.mmsi = 227006789;
    bp.homing121 = homing;
    const ref::Frame406 f = ref::build406Frame(bp);
    Frame144 bits;
    for (size_t i = 0; i < 144; ++i)
        bits[i] = f.bits[i];
    return parse406(bits, false);
}

} // namespace

int main()
{
    std::printf("Callsigns and passcode\n");
    aprs::Callsign c;
    check(aprs::parseCallsign("f4abc-10", c) && c.base == "F4ABC" && c.ssid == 10, "parse F4ABC-10");
    check(!aprs::parseCallsign("F4ABC-16", c), "SSID 16 refused");
    check(!aprs::parseCallsign("TOOLONGX", c), "7-character call refused");
    check(aprs::passcode("N0CALL") == 13023, "N0CALL passcode 13023");
    check(aprs::passcode("n0call-9") == 13023, "passcode ignores SSID and case");

    std::printf("Object report\n");
    const Beacon406 b = beaconFor(ref::Protocol406::EpirbMmsi, 43.753472, 7.425056);
    check(aprs::objectName(b) == "227006789", "object name is the MMSI");
    const std::time_t t = 1797249600; // 2026-12-14 12:00:00 UTC
    const std::string comment = aprs::objectComment(b, false);
    const std::string info = aprs::objectInfo(aprs::objectName(b), b.latitude, b.longitude,
                                              aprs::symbolFor(b.kind, aprs::SymbolMode::ByBeaconType),
                                              comment, t);
    std::printf("  %s\n", info.c_str());
    check(info.rfind(";227006789*141200z4345.2", 0) == 0, "object header and latitude");
    check(info.find("N/00725.5") != std::string::npos && info.find("Es406 EPIRB ") != std::string::npos, "longitude and symbol");
    check(comment.size() <= 43, "comment <= 43 chars");
    check(comment == "406 EPIRB " + b.hexId15 + " FR 121.5", "comment content: " + comment);

    const std::string ex = aprs::objectComment(b, true);
    check(ex.rfind("[EXERCISE] 406 EPIRB ", 0) == 0 && ex.size() <= 43, "exercise comment: " + ex);

    const Beacon406 tst = beaconFor(ref::Protocol406::StandardTest, -33.5, -70.25);
    const std::string tc = aprs::objectComment(tst, true);
    check(tc.rfind("[EXERCISE] [TEST] 406 ", 0) == 0 && tc.size() <= 43, "test + exercise comment: " + tc);
    const std::string ti = aprs::objectInfo(aprs::objectName(tst), tst.latitude, tst.longitude,
                                            aprs::symbolFor(tst.kind, aprs::SymbolMode::ByBeaconType), tc, t);
    check(ti.find("3330.00S\\07015.00W!") != std::string::npos, "southern/western hemisphere and emergency symbol: " + ti);
    const Beacon406 plb = beaconFor(ref::Protocol406::PlbSerial, 0.0, 0.0);
    check(aprs::objectName(plb) == plb.hexId15.substr(2, 9), "PLB object name: identity digits of the 15 Hex ID");
    const Beacon406 elt = beaconFor(ref::Protocol406::EltAircraftAddress, 1.0, 1.0);
    check(aprs::objectName(elt).find("FFBFF") == std::string::npos && aprs::objectName(elt) != aprs::objectName(plb),
          "names do not end with the default-position digits: " + aprs::objectName(elt) + " / " + aprs::objectName(plb));
    check(aprs::objectInfo("X", 45.99999, 6.0, {'/', '['}, "", t).find("4600.00N") != std::string::npos,
          "minute rounding carries into degrees");

    std::printf("TNC2, AX.25, KISS, AGWPE\n");
    const auto path = aprs::splitPath("wide1-1, WIDE2-1");
    check(path.size() == 2 && path[0] == "WIDE1-1" && aprs::validRfPath(path), "path parsing");
    check(aprs::tnc2("F4ABC-10", "APZ406", {"TCPIP*"}, "x") == "F4ABC-10>APZ406,TCPIP*:x", "TNC2 line");

    const auto ax = aprs::ax25UiFrame("F4ABC-10", "APZ406", path, "A");
    check(ax.size() == 7 * 4 + 2 + 1, "AX.25 length");
    check(ax[0] == ('A' << 1) && ax[5] == ('6' << 1) && ax[6] == 0xE0, "destination address + C bit");
    check(ax[13] == (0x60 | (10 << 1)), "source SSID byte");
    check(ax[27] == (0x60 | (1 << 1) | 1), "last digipeater has the end bit");
    check(ax[28] == 0x03 && ax[29] == 0xF0 && ax[30] == 'A', "control, PID, info");

    const auto k = aprs::kissFrame({0x01, 0xC0, 0xDB, 0x02}, 1);
    const std::vector<uint8_t> expectK = {0xC0, 0x10, 0x01, 0xDB, 0xDC, 0xDB, 0xDD, 0x02, 0xC0};
    check(k == expectK, "KISS escaping and port nibble");

    const auto ag = aprs::agwpeUnproto(0, "F4ABC-10", "APZ406", path, "hi");
    check(ag.size() == 36 + 1 + 20 + 2 && ag[4] == 'V' && ag[6] == 0xF0, "AGWPE 'V' frame");
    check(ag[28] == 23 && ag[36] == 2 && ag[37] == 'W', "AGWPE data length and via list");
    check(aprs::agwpeRegister("F4ABC-10")[4] == 'X', "AGWPE register");

    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
