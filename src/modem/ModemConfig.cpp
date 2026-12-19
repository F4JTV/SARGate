// SPDX-License-Identifier: GPL-3.0-or-later
#include "ModemConfig.h"

#include "AudioDevices.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>

#include <algorithm>

namespace sargate {

namespace {

int clampInt(int v, int lo, int hi)
{
    return std::clamp(v, lo, hi);
}

// Callsign with optional SSID, as AX.25 takes it.
bool validCall(const QString &call)
{
    static const QRegularExpression re(QStringLiteral("^[A-Z0-9]{1,6}(-([0-9]|1[0-5]))?$"));
    return re.match(call).hasMatch();
}

} // namespace

bool ModemConfig::defaultListen()
{
#ifdef Q_OS_ANDROID
    return false;
#else
    return true;
#endif
}

QString ModemConfig::defaultSerialPort()
{
#ifdef Q_OS_WIN
    return QStringLiteral("COM3");
#else
    return QStringLiteral("/dev/ttyUSB0");
#endif
}

void ModemConfig::load(QSettings &s)
{
    const ModemConfig d;
    s.beginGroup(QStringLiteral("modem"));
    audioOut = s.value(QStringLiteral("audioOut"), d.audioOut).toString();
    audioIn = s.value(QStringLiteral("audioIn"), d.audioIn).toString();
    listen = s.value(QStringLiteral("listen"), d.listen).toBool();
    sampleRate = s.value(QStringLiteral("sampleRate"), d.sampleRate).toInt();
    if (sampleRate != 44100 && sampleRate != 48000 && sampleRate != 22050 && sampleRate != 96000)
        sampleRate = d.sampleRate;
    baud = s.value(QStringLiteral("baud"), d.baud).toInt() == 300 ? 300 : 1200;
    ptt = clampInt(s.value(QStringLiteral("ptt"), d.ptt).toInt(), PttVox, PttCm108);
    pttDevice = s.value(QStringLiteral("pttDevice"), d.pttDevice).toString();
    hidDevice = s.value(QStringLiteral("hidDevice"), d.hidDevice).toString();
    gpio = clampInt(s.value(QStringLiteral("gpio"), d.gpio).toInt(), 1, 8);
    txDelayMs = clampInt(s.value(QStringLiteral("txDelayMs"), d.txDelayMs).toInt(), 0, 2550);
    txTailMs = clampInt(s.value(QStringLiteral("txTailMs"), d.txTailMs).toInt(), 0, 2550);
    persist = clampInt(s.value(QStringLiteral("persist"), d.persist).toInt(), 0, 255);
    slotTimeMs = clampInt(s.value(QStringLiteral("slotTimeMs"), d.slotTimeMs).toInt(), 0, 2550);
    ownFile = s.value(QStringLiteral("ownFile"), d.ownFile).toBool();
    ownFilePath = s.value(QStringLiteral("ownFilePath"), d.ownFilePath).toString();
    ownChannel = clampInt(s.value(QStringLiteral("ownChannel"), d.ownChannel).toInt(), 0, 15);
    s.endGroup();
}

void ModemConfig::save(QSettings &s) const
{
    s.beginGroup(QStringLiteral("modem"));
    s.setValue(QStringLiteral("audioOut"), audioOut);
    s.setValue(QStringLiteral("audioIn"), audioIn);
    s.setValue(QStringLiteral("listen"), listen);
    s.setValue(QStringLiteral("sampleRate"), sampleRate);
    s.setValue(QStringLiteral("baud"), baud);
    s.setValue(QStringLiteral("ptt"), ptt);
    s.setValue(QStringLiteral("pttDevice"), pttDevice);
    s.setValue(QStringLiteral("hidDevice"), hidDevice);
    s.setValue(QStringLiteral("gpio"), gpio);
    s.setValue(QStringLiteral("txDelayMs"), txDelayMs);
    s.setValue(QStringLiteral("txTailMs"), txTailMs);
    s.setValue(QStringLiteral("persist"), persist);
    s.setValue(QStringLiteral("slotTimeMs"), slotTimeMs);
    s.setValue(QStringLiteral("ownFile"), ownFile);
    s.setValue(QStringLiteral("ownFilePath"), ownFilePath);
    s.setValue(QStringLiteral("ownChannel"), ownChannel);
    s.endGroup();
}

bool ModemConfig::operator==(const ModemConfig &o) const
{
    return audioOut == o.audioOut && audioIn == o.audioIn && listen == o.listen && sampleRate == o.sampleRate
        && baud == o.baud && ptt == o.ptt && pttDevice == o.pttDevice && hidDevice == o.hidDevice && gpio == o.gpio
        && txDelayMs == o.txDelayMs && txTailMs == o.txTailMs && persist == o.persist
        && slotTimeMs == o.slotTimeMs && ownFile == o.ownFile && ownFilePath == o.ownFilePath
        && ownChannel == o.ownChannel;
}

QString ModemConfig::generatedText(const QString &callsignIn, QStringList *warnings) const
{
    const QString callsign = callsignIn.trimmed().toUpper();
    QString mycall = callsign;
    if (!validCall(callsign)) {
        mycall = QStringLiteral("N0CALL");
        if (warnings)
            warnings->append(QCoreApplication::translate("ModemConfig", "No valid callsign: the modem configuration says MYCALL N0CALL."));
    }

    bool outFound = true, inFound = true;
    const QString out = audiodevices::direwolfToken(audioOut, false, &outFound);
    const QString in = listen ? audiodevices::direwolfToken(audioIn, true, &inFound) : QStringLiteral("null");
    if (warnings && !outFound)
        warnings->append(QCoreApplication::translate("ModemConfig", "The output sound card \"%1\" is not connected.").arg(audioOut));
    if (warnings && !inFound)
        warnings->append(QCoreApplication::translate("ModemConfig", "The input sound card \"%1\" is not connected.").arg(audioIn));
    const QString adevice = in == out ? QStringLiteral("ADEVICE  %1").arg(in)
                                      : QStringLiteral("ADEVICE  %1 %2").arg(in, out);

    const QString serial = pttDevice.trimmed().isEmpty() ? defaultSerialPort() : pttDevice.trimmed();
    QString pttLine;
    switch (ptt) {
    case PttRts:
        pttLine = QStringLiteral("PTT      %1 RTS").arg(serial);
        break;
    case PttDtr:
        pttLine = QStringLiteral("PTT      %1 DTR").arg(serial);
        break;
    case PttCm108:
        pttLine = QStringLiteral("PTT      CM108 %1").arg(gpio);
        if (!hidDevice.trimmed().isEmpty())
            pttLine += QLatin1Char(' ') + hidDevice.trimmed();
        break;
    default:
        pttLine = QStringLiteral("# No PTT line: the radio's VOX keys the transmitter.");
        break;
    }

    // Units of 10 ms, rounded.
    const auto ten = [](int ms) { return (ms + 5) / 10; };

    return QStringLiteral(
               "# direwolf.conf generated by SARGate (APRS gateway, integrated modem).\n"
               "# Written again each time the modem starts: change the settings in\n"
               "# SARGate, or choose \"My own direwolf.conf\" there to keep a file of\n"
               "# your own.\n"
               "\n"
               "%1%2\n"
               "ARATE    %3\n"
               "ACHANNELS 1\n"
               "\n"
               "CHANNEL  0\n"
               "MYCALL   %4\n"
               "MODEM    %5\n"
               "%6\n"
               "\n"
               "# Channel access, in units of 10 ms except PERSIST (0-255).\n"
               "TXDELAY  %7\n"
               "TXTAIL   %8\n"
               "PERSIST  %9\n"
               "SLOTTIME %10\n"
               "FULLDUP  OFF\n")
        .arg(listen ? QString() : QStringLiteral("# Transmit only: the input is silence (no carrier detect).\n"), adevice)
        .arg(sampleRate)
        .arg(mycall)
        .arg(baud)
        .arg(pttLine)
        .arg(ten(txDelayMs))
        .arg(ten(txTailMs))
        .arg(persist)
        .arg(ten(slotTimeMs));
}

QString modemConfigDir()
{
    QSettings settings;
    if (settings.format() == QSettings::IniFormat)
        return QFileInfo(settings.fileName()).absolutePath();
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}

QString generatedModemConfigPath()
{
    return QDir(modemConfigDir()).filePath(QStringLiteral("direwolf.conf"));
}

bool writeModemConfig(const QString &path, const QString &text, QString *error)
{
    const QString directory = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(directory)) {
        if (error)
            *error = QStringLiteral("cannot create %1").arg(QDir::toNativeSeparators(directory));
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error)
            *error = file.errorString();
        return false;
    }
#ifdef Q_OS_WIN
    // Dire Wolf compares device names in the ANSI code page.
    file.write(text.toLocal8Bit());
#else
    file.write(text.toUtf8());
#endif
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

QList<int> channelsInConfig(const QString &path)
{
    QList<int> channels;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return channels;
    QTextStream in(&file);
    static const QRegularExpression ws(QStringLiteral("\\s+"));
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(QLatin1Char('#')))
            continue;
        const QStringList words = line.split(ws, Qt::SkipEmptyParts);
        if (words.size() >= 2 && words.at(0).compare(QStringLiteral("CHANNEL"), Qt::CaseInsensitive) == 0) {
            bool ok = false;
            const int n = words.at(1).toInt(&ok);
            if (ok && !channels.contains(n))
                channels << n;
        }
    }
    return channels;
}

} // namespace sargate
