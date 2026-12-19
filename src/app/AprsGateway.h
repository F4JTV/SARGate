// SPDX-License-Identifier: GPL-3.0-or-later
// APRS gateway: turns decoded beacons into APRS objects and sends them to a
// TNC - an external one over KISS TCP or AGWPE (e.g. Direwolf), or the
// integrated modem (Dire Wolf compiled in) - and/or APRS-IS.
// Exposed to QML as "Gateway".
#pragma once

#include "TcpLinks.h"
#include "Types.h"

#include <QHash>
#include <QObject>
#include <QSettings>
#include <QStringList>

#include <string>
#include <vector>

namespace sargate {

class AppLog;
class IntegratedModem;

class AprsGateway : public QObject
{
    Q_OBJECT
    // Station
    Q_PROPERTY(QString callsign READ callsign WRITE setCallsign NOTIFY settingsChanged)
    Q_PROPERTY(bool callsignValid READ callsignValid NOTIFY settingsChanged)
    Q_PROPERTY(bool exerciseMode READ exerciseMode WRITE setExerciseMode NOTIFY settingsChanged)
    Q_PROPERTY(int symbolMode READ symbolMode WRITE setSymbolMode NOTIFY settingsChanged)
    Q_PROPERTY(int reminderMinutes READ reminderMinutes WRITE setReminderMinutes NOTIFY settingsChanged)
    // TNC: 0 off, 1 KISS TCP, 2 AGWPE TCP, 3 integrated modem
    Q_PROPERTY(int tncMode READ tncMode WRITE setTncMode NOTIFY settingsChanged)
    Q_PROPERTY(QString kissHost READ kissHost WRITE setKissHost NOTIFY settingsChanged)
    Q_PROPERTY(int kissPort READ kissPort WRITE setKissPort NOTIFY settingsChanged)
    Q_PROPERTY(int kissChannel READ kissChannel WRITE setKissChannel NOTIFY settingsChanged)
    Q_PROPERTY(QString agwHost READ agwHost WRITE setAgwHost NOTIFY settingsChanged)
    Q_PROPERTY(int agwPort READ agwPort WRITE setAgwPort NOTIFY settingsChanged)
    Q_PROPERTY(int agwRadioPort READ agwRadioPort WRITE setAgwRadioPort NOTIFY settingsChanged)
    Q_PROPERTY(QString rfPath READ rfPath WRITE setRfPath NOTIFY settingsChanged)
    Q_PROPERTY(bool rfPathValid READ rfPathValid NOTIFY settingsChanged)
    // APRS-IS
    Q_PROPERTY(bool aprsIsEnabled READ aprsIsEnabled WRITE setAprsIsEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString aprsIsServer READ aprsIsServer WRITE setAprsIsServer NOTIFY settingsChanged)
    Q_PROPERTY(int aprsIsPort READ aprsIsPort WRITE setAprsIsPort NOTIFY settingsChanged)
    Q_PROPERTY(bool passcodeAuto READ passcodeAuto WRITE setPasscodeAuto NOTIFY settingsChanged)
    Q_PROPERTY(int passcode READ passcode WRITE setPasscode NOTIFY settingsChanged)
    Q_PROPERTY(int effectivePasscode READ effectivePasscode NOTIFY settingsChanged)
    // Status
    Q_PROPERTY(int tncState READ tncState NOTIFY statusChanged)
    Q_PROPERTY(QString tncStatus READ tncStatus NOTIFY statusChanged)
    Q_PROPERTY(int aprsIsState READ aprsIsState NOTIFY statusChanged)
    Q_PROPERTY(QString aprsIsStatus READ aprsIsStatus NOTIFY statusChanged)
    Q_PROPERTY(bool anyOutput READ anyOutput NOTIFY settingsChanged)
    Q_PROPERTY(int sentCount READ sentCount NOTIFY packetsChanged)
    Q_PROPERTY(QStringList packets READ packets NOTIFY packetsChanged)
    Q_PROPERTY(QString destination READ destination CONSTANT)

public:
    enum TncMode { TncOff = 0, TncKiss = 1, TncAgwpe = 2, TncModem = 3 };
    Q_ENUM(TncMode)

    AprsGateway(AppLog *log, IntegratedModem *modem, QObject *parent = nullptr);

    QString callsign() const { return m_callsign; }
    void setCallsign(const QString &v);
    bool callsignValid() const;
    bool exerciseMode() const { return m_exercise; }
    void setExerciseMode(bool v);
    int symbolMode() const { return m_symbolMode; }
    void setSymbolMode(int v);
    int reminderMinutes() const { return m_reminderMin; }
    void setReminderMinutes(int v);

    int tncMode() const { return m_tncMode; }
    void setTncMode(int v);
    QString kissHost() const { return m_kissHost; }
    void setKissHost(const QString &v);
    int kissPort() const { return m_kissPort; }
    void setKissPort(int v);
    int kissChannel() const { return m_kissChannel; }
    void setKissChannel(int v);
    QString agwHost() const { return m_agwHost; }
    void setAgwHost(const QString &v);
    int agwPort() const { return m_agwPort; }
    void setAgwPort(int v);
    int agwRadioPort() const { return m_agwRadioPort; }
    void setAgwRadioPort(int v);
    QString rfPath() const { return m_rfPath; }
    void setRfPath(const QString &v);
    bool rfPathValid() const;

    bool aprsIsEnabled() const { return m_isEnabled; }
    void setAprsIsEnabled(bool v);
    QString aprsIsServer() const { return m_isServer; }
    void setAprsIsServer(const QString &v);
    int aprsIsPort() const { return m_isPort; }
    void setAprsIsPort(int v);
    bool passcodeAuto() const { return m_passAuto; }
    void setPasscodeAuto(bool v);
    int passcode() const { return m_pass; }
    void setPasscode(int v);
    int effectivePasscode() const;

    int tncState() const;
    QString tncStatus() const;
    int aprsIsState() const { return m_aprsIs.state(); }
    QString aprsIsStatus() const { return m_aprsIs.statusText(); }
    bool anyOutput() const { return m_tncMode != 0 || m_isEnabled; }
    int sentCount() const { return m_sent; }
    QStringList packets() const { return m_packets; }
    QString destination() const;

    // Decides whether the beacon is relayed now, sends it, and says why.
    RelayResult relay(const BeaconEvent &event);

    Q_INVOKABLE void reconnect();
    Q_INVOKABLE void clearPackets();
    // An APRS status packet on the air through the TNC in use, to check the
    // audio level and the PTT.  Returns what happened, for the page.
    Q_INVOKABLE QString sendTestPacket();

signals:
    void settingsChanged();
    void statusChanged();
    void packetsChanged();

private:
    struct Sent {
        QDateTime at;
        double lat = 0.0;
        double lon = 0.0;
    };
    void applyLinks();
    void save(const char *key, const QVariant &value);
    void transmit(const BeaconEvent &event, const QString &objectName, QStringList &via);
    // Through the TNC in use; returns its name for "via", empty when none.
    QString sendRf(const std::string &src, const std::string &dst, const std::vector<std::string> &path,
                   const std::string &info, const QString &stamp);

    AppLog *m_log;
    IntegratedModem *m_modem;
    QSettings m_settings;
    QString m_callsign;
    bool m_exercise = false;
    int m_symbolMode = 0;
    int m_reminderMin = 5;
    int m_tncMode = 1;
    QString m_kissHost;
    int m_kissPort = 8001;
    int m_kissChannel = 0;
    QString m_agwHost;
    int m_agwPort = 8000;
    int m_agwRadioPort = 0;
    QString m_rfPath;
    bool m_isEnabled = false;
    QString m_isServer;
    int m_isPort = 14580;
    bool m_passAuto = true;
    int m_pass = -1;

    KissTcpLink m_kiss;
    AgwpeLink m_agw;
    AprsIsLink m_aprsIs;

    QHash<QString, Sent> m_lastSent; // by 15 Hex ID
    int m_sent = 0;
    QStringList m_packets;
};

} // namespace sargate
