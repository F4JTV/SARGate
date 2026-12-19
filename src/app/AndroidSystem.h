// SPDX-License-Identifier: GPL-3.0-or-later
// What SARGate asks of the Android system, through JNI: the foreground
// service (android/src/org/sargate/app/KeepAliveService.java, from
// AX25Chess) that keeps the 406 MHz receiver's audio capture, the
// integrated modem and the APRS-IS connection running with the screen off.
// No-ops on other platforms.
#pragma once

#include <QString>

namespace sargate::androidsystem {

// Idempotent: started once, when the receiver or the modem first runs.
void startKeepAlive();
void stopKeepAlive();
// "running, types N", "failed: ...", "not running".
QString keepAliveStatus();

} // namespace sargate::androidsystem
