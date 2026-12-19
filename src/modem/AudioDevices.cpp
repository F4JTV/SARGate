/*
 * AudioDevices.cpp - the sound cards the integrated modem can use.
 *
 * From AX25Chess, used by SARGate (Windows names instead of numbers).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "AudioDevices.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#ifndef DRVM_MAPPER_PREFERRED_GET
#define DRVM_MAPPER_PREFERRED_GET (0x2000 + 21)
#endif
#endif

namespace audiodevices {

static AudioDevice systemDefault()
{
    return {QStringLiteral("default"), QCoreApplication::translate("AudioDevices", "System default")};
}

QList<AudioDevice> parseAsoundCards(const QString &text)
{
    // " 1 [Device         ]: USB-Audio - USB Audio Device"
    static const QRegularExpression line(QStringLiteral("^\\s*(\\d+)\\s+\\[([^\\]]+)\\]\\s*:\\s*(.*)$"));
    QList<AudioDevice> out;
    for (const QString &l : text.split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch m = line.match(l);
        if (!m.hasMatch()) continue;
        const QString id = m.captured(2).trimmed();
        QString description = m.captured(3).trimmed();
        const int dash = description.indexOf(QStringLiteral(" - "));
        if (dash >= 0) description = description.mid(dash + 3).trimmed();
        const QString value = QStringLiteral("plughw:CARD=%1,DEV=0").arg(id);
        out << AudioDevice{value, QStringLiteral("%1  (%2)").arg(description, value)};
    }
    return out;
}

#ifdef Q_OS_WIN
// The names Dire Wolf compares with (waveInGetDevCaps, at most 31
// characters); it takes the first device whose name contains the word.
static QList<AudioDevice> windowsDevices(bool input)
{
    QList<AudioDevice> out;
    const UINT n = input ? waveInGetNumDevs() : waveOutGetNumDevs();
    for (UINT i = 0; i < n && i < 100; i++) {
        QString name;
        if (input) {
            WAVEINCAPSW caps;
            if (waveInGetDevCapsW(i, &caps, sizeof(caps)) != MMSYSERR_NOERROR) continue;
            name = QString::fromWCharArray(caps.szPname);
        } else {
            WAVEOUTCAPSW caps;
            if (waveOutGetDevCapsW(i, &caps, sizeof(caps)) != MMSYSERR_NOERROR) continue;
            name = QString::fromWCharArray(caps.szPname);
        }
        out << AudioDevice{name, name};
    }
    return out;
}

static int windowsPreferred(bool input)
{
    DWORD id = 0, status = 0;
    const MMRESULT r = input
        ? waveInMessage(reinterpret_cast<HWAVEIN>(static_cast<UINT_PTR>(WAVE_MAPPER)), DRVM_MAPPER_PREFERRED_GET,
                        reinterpret_cast<DWORD_PTR>(&id), reinterpret_cast<DWORD_PTR>(&status))
        : waveOutMessage(reinterpret_cast<HWAVEOUT>(static_cast<UINT_PTR>(WAVE_MAPPER)), DRVM_MAPPER_PREFERRED_GET,
                         reinterpret_cast<DWORD_PTR>(&id), reinterpret_cast<DWORD_PTR>(&status));
    const UINT count = input ? waveInGetNumDevs() : waveOutGetNumDevs();
    return (r == MMSYSERR_NOERROR && id < count) ? static_cast<int>(id) : 0;
}
#endif

static QList<AudioDevice> devices(bool input)
{
    QList<AudioDevice> out{systemDefault()};
#if defined(Q_OS_WIN)
    out << windowsDevices(input);
#elif defined(Q_OS_ANDROID)
    Q_UNUSED(input);
#elif defined(Q_OS_LINUX)
    Q_UNUSED(input);
    QFile cards(QStringLiteral("/proc/asound/cards"));
    if (cards.open(QIODevice::ReadOnly | QIODevice::Text)) out << parseAsoundCards(QString::fromUtf8(cards.readAll()));
#else
    Q_UNUSED(input);
#endif
    return out;
}

QList<AudioDevice> inputs()
{
    return devices(true);
}

QList<AudioDevice> outputs()
{
    return devices(false);
}

static QString quoted(const QString &word)
{
    if (!word.contains(QLatin1Char(' ')) && !word.contains(QLatin1Char('"'))) return word;
    QString inner = word;
    inner.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + inner + QLatin1Char('"');
}

QString direwolfToken(const QString &valueIn, bool input, bool *found)
{
    const QString value = valueIn.trimmed().isEmpty() ? QStringLiteral("default") : valueIn.trimmed();
    if (found) *found = true;
    if (value == QLatin1String("null")) return value;
#ifdef Q_OS_WIN
    if (value == QLatin1String("default")) return QString::number(windowsPreferred(input));
    bool present = false;
    for (const AudioDevice &d : windowsDevices(input)) {
        if (d.value == value) present = true;
    }
    if (found) *found = present;
    return quoted(value);
#else
    if (value != QLatin1String("default") && found) {
        bool present = false;
        for (const AudioDevice &d : devices(input)) {
            if (d.value == value) present = true;
        }
        // Names typed by hand ("pulse", "hw:1,0") are not in the list.
        *found = present || !value.startsWith(QLatin1String("plughw:CARD="));
    }
    return quoted(value);
#endif
}

} // namespace audiodevices
