// SPDX-License-Identifier: GPL-3.0-or-later
#include "AudioEngine.h"

#include "AppLog.h"

#include <QAudioSource>
#include <QCoreApplication>
#include <QMediaDevices>

#include <algorithm>
#include <cmath>
#include <cstring>

#if defined(Q_OS_ANDROID) && QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QPermissions>
#define SARGATE_MIC_PERMISSION 1
#endif

namespace sargate {

// ---------------------------------------------------------------------------
// Worker (audio thread)
// ---------------------------------------------------------------------------

AudioWorker::AudioWorker()
{
    m_clock.start();
}

AudioWorker::~AudioWorker()
{
    release();
}

void AudioWorker::release()
{
    m_stopping = true;
    if (m_source) {
        m_source->stop();
        delete m_source;
        m_source = nullptr;
    }
    m_io = nullptr;
    m_stopping = false;
}

void AudioWorker::start(const QAudioDevice &device, int channelMode, unsigned chainMask)
{
    release();
    m_channelMode = channelMode;
    m_chainMask = chainMask;

    if (device.isNull()) {
        emit stopped(tr("No audio input device"));
        return;
    }

    // 48 kHz 16-bit is what sound cards and virtual cables handle best; fall
    // back to the device's own format when it is refused (WASAPI shared mode).
    QAudioFormat fmt;
    fmt.setSampleRate(48000);
    fmt.setChannelCount(std::clamp(device.maximumChannelCount(), 1, 2));
    fmt.setSampleFormat(QAudioFormat::Int16);
    if (!device.isFormatSupported(fmt)) {
        fmt = device.preferredFormat();
        if (fmt.sampleFormat() == QAudioFormat::Unknown)
            fmt.setSampleFormat(QAudioFormat::Int16);
    }
    if (fmt.sampleRate() < 8000 || fmt.channelCount() < 1) {
        emit stopped(tr("Unsupported audio format on %1").arg(device.description()));
        return;
    }
    m_format = fmt;
    m_demod = std::make_unique<core::Demodulator406>(fmt.sampleRate());
    setChainMask(chainMask);

    m_source = new QAudioSource(device, fmt, this);
    // 200 ms of buffering: enough on loaded machines, still a lively level meter.
    m_source->setBufferSize(static_cast<qsizetype>(fmt.bytesForDuration(200000)));
    connect(m_source, &QAudioSource::stateChanged, this, &AudioWorker::stateChanged);
    m_io = m_source->start();
    if (!m_io || m_source->error() != QAudio::NoError) {
        const QString err = tr("Cannot open %1 (error %2)").arg(device.description()).arg(static_cast<int>(m_source->error()));
        release();
        emit stopped(err);
        return;
    }
    connect(m_io, &QIODevice::readyRead, this, &AudioWorker::readAvailable);

    static const char *formats[] = {"unknown", "8-bit", "16-bit", "32-bit", "float"};
    const int f = std::clamp(static_cast<int>(fmt.sampleFormat()), 0, 4);
    emit started(fmt.sampleRate(), fmt.channelCount(),
                 QStringLiteral("%1 Hz, %2, %3 ch").arg(fmt.sampleRate()).arg(QLatin1String(formats[f])).arg(fmt.channelCount()));
}

void AudioWorker::stop()
{
    release();
    m_demod.reset();
    emit stopped(QString());
}

void AudioWorker::setChannelMode(int mode)
{
    m_channelMode = std::clamp(mode, 0, 2);
}

void AudioWorker::setChainMask(unsigned mask)
{
    m_chainMask = mask;
    if (m_demod)
        for (int c = 0; c < core::kChainCount; ++c)
            m_demod->setChainEnabled(c, (mask >> c) & 1u);
}

void AudioWorker::stateChanged()
{
    if (!m_source || m_stopping)
        return;
    if (m_source->state() == QAudio::StoppedState && m_source->error() != QAudio::NoError) {
        const QString err = tr("Audio input stopped (error %1)").arg(static_cast<int>(m_source->error()));
        release();
        emit stopped(err);
    }
}

void AudioWorker::readAvailable()
{
    if (!m_io)
        return;
    const QByteArray data = m_io->readAll();
    if (!data.isEmpty())
        process(data.constData(), data.size());
}

void AudioWorker::process(const char *data, qint64 bytes)
{
    const int channels = m_format.channelCount();
    const int bps = m_format.bytesPerSample();
    if (channels <= 0 || bps <= 0)
        return;
    const qint64 frames = bytes / (channels * bps);
    m_mono.resize(static_cast<size_t>(frames));

    auto sampleAt = [&](qint64 frame, int ch) -> float {
        const char *p = data + (frame * channels + ch) * bps;
        switch (m_format.sampleFormat()) {
        case QAudioFormat::UInt8:
            return (static_cast<unsigned char>(*p) - 128) / 128.0f;
        case QAudioFormat::Int16: {
            int16_t v;
            std::memcpy(&v, p, 2);
            return v / 32768.0f;
        }
        case QAudioFormat::Int32: {
            int32_t v;
            std::memcpy(&v, p, 4);
            return static_cast<float>(v / 2147483648.0);
        }
        case QAudioFormat::Float: {
            float v;
            std::memcpy(&v, p, 4);
            return v;
        }
        default:
            return 0.0f;
        }
    };

    double peak = m_peak;
    for (qint64 i = 0; i < frames; ++i) {
        float s;
        if (channels == 1)
            s = sampleAt(i, 0);
        else if (m_channelMode == 1)
            s = sampleAt(i, 0);
        else if (m_channelMode == 2)
            s = sampleAt(i, 1);
        else
            s = 0.5f * (sampleAt(i, 0) + sampleAt(i, 1));
        m_mono[static_cast<size_t>(i)] = s;
        peak = std::max(peak, static_cast<double>(std::fabs(s)));
    }
    m_peak = peak;

    if (m_demod) {
        m_demod->process(m_mono.data(), m_mono.size());
        const QDateTime now = QDateTime::currentDateTimeUtc();
        for (const core::DecodedFrame &f : m_demod->takeFrames())
            emit frameDecoded(FrameEvent{f, now});
    }

    const qint64 ms = m_clock.elapsed();
    if (m_peak >= 0.98)
        m_clipUntilMs = ms + 1000;
    if (ms - m_lastLevelMs >= 100) {
        m_lastLevelMs = ms;
        const double db = m_peak > 1e-6 ? 20.0 * std::log10(m_peak) : -120.0;
        emit level(db, ms < m_clipUntilMs);
        m_peak = 0.0;
    }
    if (m_demod && ms - m_lastStatsMs >= 1000) {
        m_lastStatsMs = ms;
        QVariantList syncs;
        for (int c = 0; c < core::kChainCount; ++c)
            syncs.append(static_cast<qlonglong>(m_demod->syncCount(c)));
        emit syncStats(syncs, static_cast<qint64>(m_demod->rejectedCount()));
    }
}

// ---------------------------------------------------------------------------
// Engine (GUI thread)
// ---------------------------------------------------------------------------

AudioEngine::AudioEngine(AppLog *log, QObject *parent) : QObject(parent), m_log(log)
{
    qRegisterMetaType<sargate::FrameEvent>("sargate::FrameEvent");

    m_channelMode = std::clamp(m_settings.value(QStringLiteral("audio/channel"), 0).toInt(), 0, 2);
    m_autoStart = m_settings.value(QStringLiteral("audio/autoStart"), true).toBool();
    m_allChains = m_settings.value(QStringLiteral("audio/allChains"), true).toBool();
    m_chainSelection = m_settings.value(QStringLiteral("audio/chains"), 0x7u).toUInt() & 0x7u;
    if (m_chainSelection == 0)
        m_chainSelection = 0x7u;
    for (int c = 0; c < core::kChainCount; ++c)
        m_chainSyncs.append(0);

    m_mediaDevices = new QMediaDevices(this);
    connect(m_mediaDevices, &QMediaDevices::audioInputsChanged, this, &AudioEngine::refreshDevices);
    refreshDevices();

    m_worker = new AudioWorker;
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &AudioWorker::started, this, &AudioEngine::onStarted);
    connect(m_worker, &AudioWorker::stopped, this, &AudioEngine::onStopped);
    connect(m_worker, &AudioWorker::frameDecoded, this, &AudioEngine::frameDecoded);
    connect(m_worker, &AudioWorker::level, this, [this](double db, bool clip) {
        m_levelDb = db;
        m_clipping = clip;
        emit levelChanged();
    });
    connect(m_worker, &AudioWorker::syncStats, this, [this](const QVariantList &s, qint64 rejected) {
        m_chainSyncs = s;
        m_rejected = rejected;
        emit statsChanged();
    });
    m_thread.setObjectName(QStringLiteral("audio"));
    m_thread.start(QThread::HighPriority);

    m_retry.setSingleShot(true);
    m_retry.setInterval(3000);
    connect(&m_retry, &QTimer::timeout, this, [this] {
        if (m_wantRunning && !m_running && !m_starting)
            startNow();
    });
}

AudioEngine::~AudioEngine()
{
    if (m_worker) {
        AudioWorker *w = m_worker;
        QMetaObject::invokeMethod(w, [w] { w->stop(); }, Qt::BlockingQueuedConnection);
    }
    m_thread.quit();
    m_thread.wait();
}

QStringList AudioEngine::deviceNames() const
{
    QStringList names;
    names << tr("System default input");
    for (const QAudioDevice &d : m_devices)
        names << d.description();
    return names;
}

void AudioEngine::refreshDevices()
{
    const QByteArray savedId = m_settings.value(QStringLiteral("audio/deviceId")).toByteArray();
    const QString savedName = m_settings.value(QStringLiteral("audio/deviceName")).toString();
    m_devices = QMediaDevices::audioInputs();
    int index = 0;
    if (!savedId.isEmpty() || !savedName.isEmpty()) {
        for (int i = 0; i < m_devices.size(); ++i) {
            if (m_devices[i].id() == savedId) {
                index = i + 1;
                break;
            }
        }
        if (index == 0) {
            for (int i = 0; i < m_devices.size(); ++i) {
                if (m_devices[i].description() == savedName) {
                    index = i + 1;
                    break;
                }
            }
        }
    }
    const bool changed = index != m_deviceIndex;
    m_deviceIndex = index;
    emit devicesChanged();
    if (changed)
        emit deviceChanged();
}

void AudioEngine::setDeviceIndex(int index)
{
    if (index < 0 || index > m_devices.size() || index == m_deviceIndex)
        return;
    m_deviceIndex = index;
    if (index == 0) {
        m_settings.remove(QStringLiteral("audio/deviceId"));
        m_settings.remove(QStringLiteral("audio/deviceName"));
    } else {
        m_settings.setValue(QStringLiteral("audio/deviceId"), m_devices[index - 1].id());
        m_settings.setValue(QStringLiteral("audio/deviceName"), m_devices[index - 1].description());
    }
    emit deviceChanged();
    if (m_running || m_starting)
        startNow(); // switch to the new device
}

void AudioEngine::setChannelMode(int mode)
{
    mode = std::clamp(mode, 0, 2);
    if (mode == m_channelMode)
        return;
    m_channelMode = mode;
    m_settings.setValue(QStringLiteral("audio/channel"), mode);
    AudioWorker *w = m_worker;
    QMetaObject::invokeMethod(w, [w, mode] { w->setChannelMode(mode); }, Qt::QueuedConnection);
    emit channelModeChanged();
}

void AudioEngine::setAutoStart(bool on)
{
    if (on == m_autoStart)
        return;
    m_autoStart = on;
    m_settings.setValue(QStringLiteral("audio/autoStart"), on);
    emit autoStartChanged();
}

void AudioEngine::setAllChains(bool on)
{
    if (on == m_allChains)
        return;
    m_allChains = on;
    m_settings.setValue(QStringLiteral("audio/allChains"), on);
    pushChains();
}

QStringList AudioEngine::chainNames() const
{
    return {tr("FM Biphase-L, NFM audio"), tr("PM ±1.1 rad, NFM audio"), tr("PM ±1.1 rad, USB audio")};
}

bool AudioEngine::chainOn(int chain) const
{
    return chain >= 0 && chain < core::kChainCount && ((m_chainSelection >> chain) & 1u);
}

void AudioEngine::setChainOn(int chain, bool on)
{
    if (chain < 0 || chain >= core::kChainCount)
        return;
    unsigned sel = m_chainSelection;
    if (on)
        sel |= 1u << chain;
    else
        sel &= ~(1u << chain);
    if (sel == 0)
        return; // at least one chain
    m_chainSelection = sel;
    m_settings.setValue(QStringLiteral("audio/chains"), sel);
    pushChains();
}

unsigned AudioEngine::effectiveChainMask() const
{
    return m_allChains ? 0x7u : m_chainSelection;
}

void AudioEngine::pushChains()
{
    const unsigned mask = effectiveChainMask();
    AudioWorker *w = m_worker;
    QMetaObject::invokeMethod(w, [w, mask] { w->setChainMask(mask); }, Qt::QueuedConnection);
    emit chainsChanged();
}

QAudioDevice AudioEngine::selectedDevice() const
{
    if (m_deviceIndex > 0 && m_deviceIndex <= m_devices.size())
        return m_devices[m_deviceIndex - 1];
    return QMediaDevices::defaultAudioInput();
}

void AudioEngine::startIfWanted()
{
    if (m_autoStart)
        start();
}

void AudioEngine::start()
{
    m_wantRunning = true;
#ifdef SARGATE_MIC_PERMISSION
    QMicrophonePermission perm;
    switch (qApp->checkPermission(perm)) {
    case Qt::PermissionStatus::Granted:
        break;
    case Qt::PermissionStatus::Undetermined:
        m_starting = true;
        emit runningChanged();
        qApp->requestPermission(perm, this, [this](const QPermission &p) {
            m_starting = false;
            if (p.status() == Qt::PermissionStatus::Granted) {
                startNow();
            } else {
                m_wantRunning = false;
                m_lastError = tr("Microphone permission refused");
                m_log->error(m_lastError);
                emit runningChanged();
            }
        });
        return;
    case Qt::PermissionStatus::Denied:
        m_wantRunning = false;
        m_lastError = tr("Microphone permission refused: allow it in the Android settings");
        m_log->error(m_lastError);
        emit runningChanged();
        return;
    }
#endif
    startNow();
}

void AudioEngine::startNow()
{
    const QAudioDevice dev = selectedDevice();
    const int channel = m_channelMode;
    const unsigned mask = effectiveChainMask();
    m_starting = true;
    m_lastError.clear();
    emit runningChanged();
    AudioWorker *w = m_worker;
    QMetaObject::invokeMethod(w, [w, dev, channel, mask] { w->start(dev, channel, mask); }, Qt::QueuedConnection);
}

void AudioEngine::stop()
{
    m_wantRunning = false;
    m_retry.stop();
    AudioWorker *w = m_worker;
    QMetaObject::invokeMethod(w, [w] { w->stop(); }, Qt::QueuedConnection);
}

void AudioEngine::onStarted(int rate, int channels, const QString &text)
{
    Q_UNUSED(rate)
    Q_UNUSED(channels)
    m_starting = false;
    m_running = true;
    m_formatText = text;
    m_log->info(tr("Decoding %1 (%2)").arg(selectedDevice().description(), text));
    emit runningChanged();
}

void AudioEngine::onStopped(const QString &error)
{
    const bool wasRunning = m_running || m_starting;
    m_starting = false;
    m_running = false;
    m_levelDb = -120.0;
    m_clipping = false;
    emit levelChanged();
    if (!error.isEmpty()) {
        m_lastError = error;
        m_log->error(error);
        if (m_wantRunning)
            m_retry.start(); // device unplugged or busy: try again
    } else if (wasRunning) {
        m_log->info(tr("Decoding stopped"));
    }
    emit runningChanged();
}

} // namespace sargate
