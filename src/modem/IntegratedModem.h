// SPDX-License-Identifier: GPL-3.0-or-later
// The integrated modem of the APRS gateway: Dire Wolf 1.8.1 compiled into
// the program (the embedded core of AX25Chess, in this folder), the
// alternative to an external TNC over KISS or AGWPE.
//
// It writes the modem's direwolf.conf from the settings (or loads the
// operator's own), keeps the core running while the gateway uses it -
// started again after a fault or a failed start, 5 s then doubling to a
// minute, so an unattended gateway recovers from a USB sound card that went
// away - and hands it the AX.25 frames to send.  Channel access is Dire
// Wolf's own (carrier detect and p-persistence), exactly as with Dire Wolf
// run as a separate program.  Frames given while the core is (re)starting
// wait for it, like the TCP links' queue.  A settings change restarts the
// core after a short pause, so typing in a field does not restart it at
// every key.  Exposed to QML as "Modem".
#pragma once

#include "ModemConfig.h"

#include <QByteArrayList>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QVariantList>

class DirewolfEngine;

namespace sargate {

class AppLog;

class IntegratedModem : public QObject
{
    Q_OBJECT
    // Settings
    Q_PROPERTY(QString audioOut READ audioOut WRITE setAudioOut NOTIFY settingsChanged)
    Q_PROPERTY(QString audioIn READ audioIn WRITE setAudioIn NOTIFY settingsChanged)
    Q_PROPERTY(bool listen READ listen WRITE setListen NOTIFY settingsChanged)
    Q_PROPERTY(int sampleRate READ sampleRate WRITE setSampleRate NOTIFY settingsChanged)
    Q_PROPERTY(int baud READ baud WRITE setBaud NOTIFY settingsChanged)
    Q_PROPERTY(int pttMethod READ pttMethod WRITE setPttMethod NOTIFY settingsChanged)
    Q_PROPERTY(QString pttDevice READ pttDevice WRITE setPttDevice NOTIFY settingsChanged)
    Q_PROPERTY(QString hidDevice READ hidDevice WRITE setHidDevice NOTIFY settingsChanged)
    Q_PROPERTY(int cm108Gpio READ cm108Gpio WRITE setCm108Gpio NOTIFY settingsChanged)
    Q_PROPERTY(int txDelay READ txDelay WRITE setTxDelay NOTIFY settingsChanged)
    Q_PROPERTY(int txTail READ txTail WRITE setTxTail NOTIFY settingsChanged)
    Q_PROPERTY(int persist READ persist WRITE setPersist NOTIFY settingsChanged)
    Q_PROPERTY(int slotTime READ slotTime WRITE setSlotTime NOTIFY settingsChanged)
    Q_PROPERTY(bool ownConfig READ ownConfig WRITE setOwnConfig NOTIFY settingsChanged)
    Q_PROPERTY(QString ownConfigFile READ ownConfigFile WRITE setOwnConfigFile NOTIFY settingsChanged)
    Q_PROPERTY(int ownChannel READ ownChannel WRITE setOwnChannel NOTIFY settingsChanged)
    // Facts
    Q_PROPERTY(QVariantList outputDevices READ outputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList inputDevices READ inputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QString usbDevices READ usbDevices NOTIFY devicesChanged)
    Q_PROPERTY(QString generatedConfigPath READ generatedConfigPath CONSTANT)
    Q_PROPERTY(QString direwolfVersion READ direwolfVersion CONSTANT)
    Q_PROPERTY(QString defaultSerialPort READ defaultSerialPort CONSTANT)
    // Status
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(int state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString description READ description NOTIFY stateChanged)
    Q_PROPERTY(bool ptt READ ptt NOTIFY pttChanged)
    Q_PROPERTY(bool dcd READ dcd NOTIFY dcdChanged)
    Q_PROPERTY(int heardCount READ heardCount NOTIFY heardChanged)
    Q_PROPERTY(int sentCount READ sentCount NOTIFY sentChanged)

public:
    // Same values as TcpLink::State, so the gateway shows them alike.
    enum State { Off = 0, Starting = 1, Running = 2, Error = 3 };
    Q_ENUM(State)

    explicit IntegratedModem(AppLog *log, QObject *parent = nullptr);
    ~IntegratedModem() override;

    QString audioOut() const { return m_cfg.audioOut; }
    void setAudioOut(const QString &v);
    QString audioIn() const { return m_cfg.audioIn; }
    void setAudioIn(const QString &v);
    bool listen() const { return m_cfg.listen; }
    void setListen(bool v);
    int sampleRate() const { return m_cfg.sampleRate; }
    void setSampleRate(int v);
    int baud() const { return m_cfg.baud; }
    void setBaud(int v);
    int pttMethod() const { return m_cfg.ptt; }
    void setPttMethod(int v);
    QString pttDevice() const { return m_cfg.pttDevice; }
    void setPttDevice(const QString &v);
    QString hidDevice() const { return m_cfg.hidDevice; }
    void setHidDevice(const QString &v);
    int cm108Gpio() const { return m_cfg.gpio; }
    void setCm108Gpio(int v);
    int txDelay() const { return m_cfg.txDelayMs; }
    void setTxDelay(int v);
    int txTail() const { return m_cfg.txTailMs; }
    void setTxTail(int v);
    int persist() const { return m_cfg.persist; }
    void setPersist(int v);
    int slotTime() const { return m_cfg.slotTimeMs; }
    void setSlotTime(int v);
    bool ownConfig() const { return m_cfg.ownFile; }
    void setOwnConfig(bool v);
    QString ownConfigFile() const { return m_cfg.ownFilePath; }
    void setOwnConfigFile(const QString &v);
    int ownChannel() const { return m_cfg.ownChannel; }
    void setOwnChannel(int v);

    QVariantList outputDevices() const { return m_outputs; }
    QVariantList inputDevices() const { return m_inputs; }
    QString usbDevices() const { return m_usb; }
    QString generatedConfigPath() const;
    QString direwolfVersion() const;
    QString defaultSerialPort() const { return ModemConfig::defaultSerialPort(); }

    bool active() const { return m_active; }
    int state() const;
    QString statusText() const;
    QString description() const { return m_description; }
    bool ptt() const { return m_ptt; }
    bool dcd() const { return m_dcd; }
    int heardCount() const { return m_heard; }
    int sentCount() const { return m_sent; }

    const ModemConfig &config() const { return m_cfg; }

    // The gateway: whether the modem is the TNC in use, and the callsign
    // for MYCALL.
    void setActive(bool active);
    void setCallsign(const QString &callsign);

    // Queue a raw AX.25 frame (no FCS).  Held while the core starts; false
    // when the modem is not in use.
    bool send(const QByteArray &frame);

    // Stop and start the core now with the current settings.
    Q_INVOKABLE void restart();
    Q_INVOKABLE void refreshDevices();
    // The file the modem loads: the generated text, or the operator's file.
    Q_INVOKABLE QString configText() const;
    // A local path from a file dialog URL.
    Q_INVOKABLE QString localPath(const QUrl &url) const;

signals:
    void settingsChanged();
    void devicesChanged();
    void stateChanged();
    void pttChanged();
    void dcdChanged();
    void heardChanged();
    void sentChanged();

private:
    template <typename T>
    void change(T ModemConfig::*field, const T &value);
    void scheduleApply();
    void applyNow();
    void startCore();
    void scheduleRetry(const QString &reason);
    void onStarted();
    void onStartFailed(const QString &reason);
    void onStopped(bool afterFault);
    void flushPending();
    QString configPath() const;

    AppLog *m_log;
    QSettings m_settings;
    ModemConfig m_cfg;
    QString m_callsign;
    DirewolfEngine *m_engine = nullptr;

    bool m_active = false;
    bool m_restartWhenStopped = false;
    bool m_skipVoxAdvice = false;
    QTimer m_applyTimer;
    QTimer m_retryTimer;
    int m_retryDelayS = 5;
    qint64 m_startedAtMs = 0;
    QString m_error;
    QString m_description;
    QByteArrayList m_pending;

    bool m_ptt = false;
    bool m_dcd = false;
    int m_heard = 0;
    int m_sent = 0;

    QVariantList m_outputs;
    QVariantList m_inputs;
    QString m_usb;
};

} // namespace sargate
