// SPDX-License-Identifier: GPL-3.0-or-later
// Audio capture and demodulation. The QAudioSource and the demodulator live
// in a worker thread; AudioEngine is the GUI-thread facade exposed to QML as
// "Audio".
#pragma once

#include "Types.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QElapsedTimer>
#include <QObject>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QVariantList>

#include <memory>
#include <vector>

class QAudioSource;
class QIODevice;
class QMediaDevices;

namespace sargate {

class AppLog;

class AudioWorker : public QObject
{
    Q_OBJECT

public:
    AudioWorker();
    ~AudioWorker() override;

public slots:
    void start(const QAudioDevice &device, int channelMode, unsigned chainMask);
    void stop();
    void setChannelMode(int mode);
    void setChainMask(unsigned mask);

signals:
    void started(int sampleRate, int channels, const QString &formatText);
    void stopped(const QString &error); // empty when stopped on request
    void level(double peakDb, bool clipping);
    void syncStats(const QVariantList &syncs, qint64 rejected);
    void frameDecoded(const sargate::FrameEvent &event);

private slots:
    void readAvailable();
    void stateChanged();

private:
    void process(const char *data, qint64 bytes);
    void release();

    QAudioSource *m_source = nullptr;
    QIODevice *m_io = nullptr;
    std::unique_ptr<core::Demodulator406> m_demod;
    QAudioFormat m_format;
    int m_channelMode = 0; // 0 mix, 1 left, 2 right
    unsigned m_chainMask = 0x7;
    std::vector<float> m_mono;
    double m_peak = 0.0;
    qint64 m_clipUntilMs = 0;
    QElapsedTimer m_clock;
    qint64 m_lastLevelMs = 0;
    qint64 m_lastStatsMs = 0;
    bool m_stopping = false;
};

class AudioEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList deviceNames READ deviceNames NOTIFY devicesChanged)
    Q_PROPERTY(int deviceIndex READ deviceIndex WRITE setDeviceIndex NOTIFY deviceChanged)
    Q_PROPERTY(int channelMode READ channelMode WRITE setChannelMode NOTIFY channelModeChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool starting READ starting NOTIFY runningChanged)
    Q_PROPERTY(QString formatText READ formatText NOTIFY runningChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY runningChanged)
    Q_PROPERTY(double levelDb READ levelDb NOTIFY levelChanged)
    Q_PROPERTY(bool clipping READ clipping NOTIFY levelChanged)
    Q_PROPERTY(bool autoStart READ autoStart WRITE setAutoStart NOTIFY autoStartChanged)
    Q_PROPERTY(bool allChains READ allChains WRITE setAllChains NOTIFY chainsChanged)
    Q_PROPERTY(int chainMask READ chainMask NOTIFY chainsChanged)
    Q_PROPERTY(QStringList chainNames READ chainNames CONSTANT)
    Q_PROPERTY(QVariantList chainSyncs READ chainSyncs NOTIFY statsChanged)
    Q_PROPERTY(qint64 rejectedFrames READ rejectedFrames NOTIFY statsChanged)

public:
    explicit AudioEngine(AppLog *log, QObject *parent = nullptr);
    ~AudioEngine() override;

    QStringList deviceNames() const;
    int deviceIndex() const { return m_deviceIndex; }
    void setDeviceIndex(int index);
    int channelMode() const { return m_channelMode; }
    void setChannelMode(int mode);
    bool running() const { return m_running; }
    bool starting() const { return m_starting; }
    QString formatText() const { return m_formatText; }
    QString lastError() const { return m_lastError; }
    double levelDb() const { return m_levelDb; }
    bool clipping() const { return m_clipping; }
    bool autoStart() const { return m_autoStart; }
    void setAutoStart(bool on);
    bool allChains() const { return m_allChains; }
    void setAllChains(bool on);
    int chainMask() const { return static_cast<int>(effectiveChainMask()); }
    QStringList chainNames() const;
    QVariantList chainSyncs() const { return m_chainSyncs; }
    qint64 rejectedFrames() const { return m_rejected; }

    Q_INVOKABLE bool chainOn(int chain) const;
    Q_INVOKABLE void setChainOn(int chain, bool on);
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void refreshDevices();

    // Called once the QML engine is up.
    void startIfWanted();

signals:
    void devicesChanged();
    void deviceChanged();
    void channelModeChanged();
    void runningChanged();
    void levelChanged();
    void autoStartChanged();
    void chainsChanged();
    void statsChanged();
    void frameDecoded(const sargate::FrameEvent &event);

private:
    QAudioDevice selectedDevice() const;
    unsigned effectiveChainMask() const;
    void startNow();
    void onStarted(int rate, int channels, const QString &text);
    void onStopped(const QString &error);
    void pushChains();

    AppLog *m_log;
    QSettings m_settings;
    QMediaDevices *m_mediaDevices = nullptr;
    QList<QAudioDevice> m_devices; // index 0 of the UI list is "system default"
    int m_deviceIndex = 0;
    int m_channelMode = 0;
    bool m_running = false;
    bool m_starting = false;
    bool m_wantRunning = false;
    QString m_formatText;
    QString m_lastError;
    double m_levelDb = -120.0;
    bool m_clipping = false;
    bool m_autoStart = true;
    bool m_allChains = true;
    unsigned m_chainSelection = 0x7;
    QVariantList m_chainSyncs;
    qint64 m_rejected = 0;
    QTimer m_retry;

    QThread m_thread;
    AudioWorker *m_worker = nullptr;
};

} // namespace sargate
