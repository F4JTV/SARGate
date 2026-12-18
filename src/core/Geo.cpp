// SPDX-License-Identifier: GPL-3.0-or-later
#include "Geo.h"

#include <cmath>
#include <cstdio>

namespace sargate::core {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;

// snprintf follows the C locale (Qt sets it from the environment), so the
// decimal separator is normalised here.
std::string withDecimal(std::string s, char decimalPoint)
{
    for (char &c : s)
        if (c == '.' || c == ',')
            c = decimalPoint;
    return s;
}

// Value rounded to `decimals`, split into whole and fractional units of 60
// (for minutes and seconds), with the carry handled.
std::string dmsAxis(double value, bool latitude)
{
    const char h = latitude ? (value < 0 ? 'S' : 'N') : (value < 0 ? 'W' : 'E');
    // Tenths of a second, rounded once.
    long long tenths = std::llround(std::fabs(value) * 36000.0);
    const long long deg = tenths / 36000;
    tenths %= 36000;
    const long long min = tenths / 600;
    tenths %= 600;
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld\xC2\xB0%02lld'%02lld.%lld\"%c", deg, min, tenths / 10, tenths % 10, h);
    return buf;
}

std::string dmAxis(double value, bool latitude)
{
    const char h = latitude ? (value < 0 ? 'S' : 'N') : (value < 0 ? 'W' : 'E');
    // Thousandths of a minute.
    long long thou = std::llround(std::fabs(value) * 60000.0);
    const long long deg = thou / 60000;
    thou %= 60000;
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld\xC2\xB0%02lld.%03lld'%c", deg, thou / 1000, thou % 1000, h);
    return buf;
}

std::string ddAxis(double value, bool latitude)
{
    const char h = latitude ? (value < 0 ? 'S' : 'N') : (value < 0 ? 'W' : 'E');
    const long long units = std::llround(std::fabs(value) * 100000.0);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld.%05lld\xC2\xB0%c", units / 100000, units % 100000, h);
    return buf;
}

int utmZone(double lat, double lon)
{
    int zone = static_cast<int>(std::floor((lon + 180.0) / 6.0)) + 1;
    if (zone > 60)
        zone = 60;
    // Norway
    if (lat >= 56.0 && lat < 64.0 && lon >= 3.0 && lon < 12.0)
        zone = 32;
    // Svalbard
    if (lat >= 72.0 && lat < 84.0) {
        if (lon >= 0.0 && lon < 9.0)
            zone = 31;
        else if (lon >= 9.0 && lon < 21.0)
            zone = 33;
        else if (lon >= 21.0 && lon < 33.0)
            zone = 35;
        else if (lon >= 33.0 && lon < 42.0)
            zone = 37;
    }
    return zone;
}

char utmBand(double lat)
{
    static const char *bands = "CDEFGHJKLMNPQRSTUVWX";
    int i = static_cast<int>(std::floor((lat + 80.0) / 8.0));
    if (i < 0)
        i = 0;
    if (i > 19)
        i = 19; // X covers 72..84
    return bands[i];
}

} // namespace

UtmCoord toUtm(double lat, double lon)
{
    UtmCoord u;
    if (!(lat >= -80.0 && lat < 84.0) || !std::isfinite(lon))
        return u;
    // Longitude in [-180, 180)
    lon = std::fmod(lon + 180.0, 360.0);
    if (lon < 0.0)
        lon += 360.0;
    lon -= 180.0;

    u.zone = utmZone(lat, lon);
    u.band = utmBand(lat);

    // Transverse Mercator, Krüger series to n^4 (sub-millimetre in a zone).
    constexpr double a = 6378137.0;
    constexpr double f = 1.0 / 298.257223563;
    constexpr double k0 = 0.9996;
    const double n = f / (2.0 - f);
    const double n2 = n * n, n3 = n2 * n, n4 = n3 * n;
    const double A = a / (1.0 + n) * (1.0 + n2 / 4.0 + n4 / 64.0);
    const double alpha[4] = {
        n / 2.0 - 2.0 / 3.0 * n2 + 5.0 / 16.0 * n3 + 41.0 / 180.0 * n4,
        13.0 / 48.0 * n2 - 3.0 / 5.0 * n3 + 557.0 / 1440.0 * n4,
        61.0 / 240.0 * n3 - 103.0 / 140.0 * n4,
        49561.0 / 161280.0 * n4,
    };

    const double phi = lat * kDeg;
    const double lambda0 = ((u.zone - 1) * 6.0 - 180.0 + 3.0) * kDeg;
    const double dl = lon * kDeg - lambda0;
    const double c = 2.0 * std::sqrt(n) / (1.0 + n);
    const double t = std::sinh(std::atanh(std::sin(phi)) - c * std::atanh(c * std::sin(phi)));
    const double xiP = std::atan2(t, std::cos(dl));
    const double etaP = std::atanh(std::sin(dl) / std::sqrt(1.0 + t * t));

    double xi = xiP, eta = etaP;
    for (int j = 1; j <= 4; ++j) {
        xi += alpha[j - 1] * std::sin(2.0 * j * xiP) * std::cosh(2.0 * j * etaP);
        eta += alpha[j - 1] * std::cos(2.0 * j * xiP) * std::sinh(2.0 * j * etaP);
    }
    u.easting = 500000.0 + k0 * A * eta;
    u.northing = k0 * A * xi + (lat < 0.0 ? 10000000.0 : 0.0);
    u.valid = true;
    return u;
}

std::string toMgrs(double lat, double lon)
{
    const UtmCoord u = toUtm(lat, lon);
    if (!u.valid)
        return {};
    static const char *colSets[3] = {"ABCDEFGH", "JKLMNPQR", "STUVWXYZ"};
    static const char *rows = "ABCDEFGHJKLMNPQRSTUV";

    // MGRS truncates (a reference designates the square it falls in).
    const long long e = static_cast<long long>(std::floor(u.easting));
    const long long nn = static_cast<long long>(std::floor(u.northing));
    const int col = static_cast<int>(e / 100000) - 1;
    if (col < 0 || col > 7)
        return {};
    const char colLetter = colSets[(u.zone - 1) % 3][col];
    const int rowIndex = static_cast<int>((nn / 100000 + (u.zone % 2 == 0 ? 5 : 0)) % 20);
    const char rowLetter = rows[rowIndex];

    char buf[48];
    std::snprintf(buf, sizeof buf, "%02d%c %c%c %05lld %05lld", u.zone, u.band, colLetter, rowLetter, e % 100000,
                  nn % 100000);
    return buf;
}

std::string formatDmsAxis(double value, bool latitude, char decimalPoint)
{
    return withDecimal(dmsAxis(value, latitude), decimalPoint);
}

std::string formatPosition(double lat, double lon, CoordFormat format, char decimalPoint)
{
    switch (format) {
    case CoordFormat::Dm:
        return withDecimal(dmAxis(lat, true) + "  " + dmAxis(lon, false), decimalPoint);
    case CoordFormat::Dd:
        return withDecimal(ddAxis(lat, true) + "  " + ddAxis(lon, false), decimalPoint);
    case CoordFormat::Utm: {
        const UtmCoord u = toUtm(lat, lon);
        if (!u.valid)
            break;
        char buf[64];
        std::snprintf(buf, sizeof buf, "%02d%c %06lldmE %07lldmN", u.zone, u.band,
                      static_cast<long long>(std::llround(u.easting)),
                      static_cast<long long>(std::llround(u.northing)));
        return buf;
    }
    case CoordFormat::Mgrs: {
        const std::string m = toMgrs(lat, lon);
        if (m.empty())
            break;
        return m;
    }
    case CoordFormat::Dms:
        break;
    }
    return withDecimal(dmsAxis(lat, true) + "  " + dmsAxis(lon, false), decimalPoint);
}

} // namespace sargate::core
