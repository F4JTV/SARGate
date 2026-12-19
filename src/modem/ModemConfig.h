// SPDX-License-Identifier: GPL-3.0-or-later
// Settings of the integrated modem, and the direwolf.conf they stand for.
// The generation follows AX25Chess's ModemConfigFile (Settings -> Modem
// there), reduced to what an APRS gateway transmitter needs.
#pragma once

#include <QSettings>
#include <QString>
#include <QStringList>

namespace sargate {

struct ModemConfig
{
    enum Ptt { PttVox = 0, PttRts = 1, PttDtr = 2, PttCm108 = 3 };

    QString audioOut = QStringLiteral("default");
    QString audioIn = QStringLiteral("default");
    // Receive audio from the radio, for the modem's carrier detect.  Off,
    // the modem's input is silence ("null"): it transmits without
    // listening, and the sound card input stays free for the 406 MHz
    // receiver.  Off by default on Android, where the phone has a single
    // input and the receiver uses it.
    bool listen = defaultListen();
    int sampleRate = 48000;
    int baud = 1200;                 // 1200 (VHF APRS) or 300 (HF APRS)
    int ptt = PttVox;
    QString pttDevice;               // serial port for RTS/DTR, empty = defaultSerialPort()
    QString hidDevice;               // CM108: HID device path, empty = found by Dire Wolf
    int gpio = 3;                    // CM108 GPIO pin
    int txDelayMs = 300;             // written in units of 10 ms
    int txTailMs = 100;
    int persist = 63;                // transmit probability (p + 1) / 256
    int slotTimeMs = 100;
    bool ownFile = false;            // load ownFilePath as it is
    QString ownFilePath;
    int ownChannel = 0;              // channel of the operator's file we send on

    static bool defaultListen();
    static QString defaultSerialPort();

    void load(QSettings &settings);  // group "modem"
    void save(QSettings &settings) const;

    // The channel frames are queued on.
    int channel() const { return ownFile ? ownChannel : 0; }

    // The generated file.  warnings receives what the operator should know
    // (a sound card that is not plugged in, an invalid callsign).
    QString generatedText(const QString &callsign, QStringList *warnings = nullptr) const;

    bool operator==(const ModemConfig &o) const;
    bool operator!=(const ModemConfig &o) const { return !(*this == o); }
};

// Where the generated direwolf.conf goes: beside the settings (the
// "settings" folder of a portable installation), else the application's
// configuration folder.
QString modemConfigDir();
QString generatedModemConfigPath();

// Write text to path atomically.  False with error set on failure.
bool writeModemConfig(const QString &path, const QString &text, QString *error);

// The CHANNEL numbers declared in a direwolf.conf, in file order.
QList<int> channelsInConfig(const QString &path);

} // namespace sargate
