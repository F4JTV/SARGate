/*
 * AudioDevices.h - the sound cards the integrated modem can use, for the
 * settings.
 *
 * Each entry pairs a label for the operator with the value stored in the
 * settings: an ALSA name on Linux (by card id, stable across reboots,
 * unlike card numbers), the device name on Windows (stable when USB cards
 * are plugged in another order, unlike Dire Wolf's device numbers),
 * "default" on Android, where the system routes audio to a USB sound card
 * on its own.  direwolfToken() turns a stored value into what ADEVICE
 * expects on this platform.
 *
 * From AX25Chess, used by SARGate (Windows names instead of numbers).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QList>
#include <QString>

struct AudioDevice
{
    QString value;      // stored in the settings
    QString label;      // what the operator sees
};

namespace audiodevices {

QList<AudioDevice> inputs();
QList<AudioDevice> outputs();

// Linux: the cards of /proc/asound/cards, given its text (tests).
QList<AudioDevice> parseAsoundCards(const QString &text);

// The ADEVICE word for a stored value, quoted when it holds spaces.
// "default" on Windows becomes the number of the device Windows prefers
// right now (Dire Wolf would look for a device named "default").  found is
// false when the value names a device that is not there.
QString direwolfToken(const QString &value, bool input, bool *found = nullptr);

} // namespace audiodevices
