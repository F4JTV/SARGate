// SPDX-License-Identifier: GPL-3.0-or-later
// Maritime Identification Digits (ITU-R), used as Cospas-Sarsat country codes.
#pragma once

namespace sargate::core {

struct MidEntry {
    int mid;
    const char *country; // English short name
    const char *iso2;    // ISO 3166-1 alpha-2 of the country or territory
};

// nullptr when the code is not allocated.
const MidEntry *findMid(int mid);

} // namespace sargate::core
