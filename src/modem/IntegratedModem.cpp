// SPDX-License-Identifier: GPL-3.0-or-later
#include "IntegratedModem.h"

#include "AndroidPtt.h"
#include "AudioDevices.h"
#include "DirewolfEngine.h"
#include "../app/AppLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>

namespace sargate {

namespace {

constexpr int kMaxPending = 20;
constexpr int kApplyDelayMs = 1200;
constexpr int kStableRunMs = 120000;

QVariantList deviceList(const QList<AudioDevice> &devices, const QString &current)
{
    QVariantList list;
    bool present = false;
    for (const AudioDevice &d : devices) {
        list.append(QVariantMap{{QStringLiteral("value"), d.value}, {QStringLiteral("label"), d.label}});
        present = present || d.value == current;
    }
    // A card chosen earlier and unplugged now stays selectable, marked.
    if (!present && !current.isEmpty()) {
        list.append(QVariantMap{
            {QStringLiteral("value"), current},
            {QStringLiteral("label"),
             QCoreApplication::translate("IntegratedModem", "%1 (not connected)").arg(current)}});
    }
    return list;
}

} // namespace

IntegratedModem::IntegratedModem(AppLog *log, QObject *parent) : QObject(parent), m_log(log)
{
    m_cfg.load(m_settings);
    m_engine = new DirewolfEngine(this);
    // Android: the transmitter is keyed through the USB host API
    // (UsbPtt.java), the core cannot open a serial port or a HID device.
    androidptt::install();

    m_applyTimer.setSingleShot(true);
    m_applyTimer.setInterval(kApplyDelayMs);
    connect(&m_applyTimer, &QTimer::timeout, this, &IntegratedModem::applyNow);
    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, [this] {
        if (m_active)
            startCore();
    });

    connect(m_engine, &DirewolfEngine::started, this, &IntegratedModem::onStarted);
    connect(m_engine, &DirewolfEngine::startFailed, this, &IntegratedModem::onStartFailed);
    connect(m_engine, &DirewolfEngine::stopped, this, &IntegratedModem::onStopped);
    connect(m_engine, &DirewolfEngine::stateChanged, this, &IntegratedModem::stateChanged);
    connect(m_engine, &DirewolfEngine::faulted, this, [this](int, const QString &reason) { m_error = reason; });
    connect(m_engine, &DirewolfEngine::logMessage, this, [this](DirewolfEngine::LogLevel level, const QString &line) {
        const QString text = line.trimmed();
        if (text.isEmpty())
            return;
        // Dire Wolf follows "PTT not configured" with a dozen lines of
        // advice against VOX at every start; the first line says it, and
        // VOX is a choice offered here on purpose (interfaces such as the
        // SignaLink key the radio from the audio).
        if (m_skipVoxAdvice) {
            if (text.startsWith(QLatin1String("Read the User Guide 'Transmit Timing'")))
                m_skipVoxAdvice = false;
            return;
        }
        if (text.startsWith(QLatin1String("Note: PTT not configured for channel")))
            m_skipVoxAdvice = true;
        // Frames heard from other stations (and their APRS decoding) are
        // not the gateway's business: only the modem's own messages and
        // what it transmits go to the log.
        switch (level) {
        case DirewolfEngine::Error:
            m_log->warning(QStringLiteral("Dire Wolf: ") + text);
            break;
        case DirewolfEngine::Info:
        case DirewolfEngine::Xmit:
            m_log->info(QStringLiteral("Dire Wolf: ") + text);
            break;
        default:
            break;
        }
    });
    connect(m_engine, &DirewolfEngine::frameReceived, this, [this](const DwReceivedFrame &f) {
        if (f.chan != m_cfg.channel())
            return;
        ++m_heard;
        emit heardChanged();
    });
    connect(m_engine, &DirewolfEngine::dcdChanged, this, [this](int chan, bool on) {
        if (chan != m_cfg.channel() || on == m_dcd)
            return;
        m_dcd = on;
        emit dcdChanged();
    });
    connect(m_engine, &DirewolfEngine::pttChanged, this, [this](int chan, bool on) {
        if (chan != m_cfg.channel() || on == m_ptt)
            return;
        m_ptt = on;
        emit pttChanged();
    });
    refreshDevices();
}

IntegratedModem::~IntegratedModem()
{
    m_active = false;
    m_applyTimer.stop();
    m_retryTimer.stop();
    // The engine's destructor stops the core and waits for its thread.
}

// ---- settings ----

template <typename T>
void IntegratedModem::change(T ModemConfig::*field, const T &value)
{
    if (m_cfg.*field == value)
        return;
    m_cfg.*field = value;
    m_cfg.save(m_settings);
    emit settingsChanged();
    scheduleApply();
}

void IntegratedModem::setAudioOut(const QString &v) { change(&ModemConfig::audioOut, v.trimmed()); }
void IntegratedModem::setAudioIn(const QString &v) { change(&ModemConfig::audioIn, v.trimmed()); }
void IntegratedModem::setListen(bool v) { change(&ModemConfig::listen, v); }
void IntegratedModem::setSampleRate(int v) { change(&ModemConfig::sampleRate, v); }
void IntegratedModem::setBaud(int v) { change(&ModemConfig::baud, v == 300 ? 300 : 1200); }
void IntegratedModem::setPttMethod(int v)
{
    change(&ModemConfig::ptt, std::clamp(v, int(ModemConfig::PttVox), int(ModemConfig::PttCm108)));
}
void IntegratedModem::setPttDevice(const QString &v) { change(&ModemConfig::pttDevice, v.trimmed()); }
void IntegratedModem::setHidDevice(const QString &v) { change(&ModemConfig::hidDevice, v.trimmed()); }
void IntegratedModem::setCm108Gpio(int v) { change(&ModemConfig::gpio, std::clamp(v, 1, 8)); }
void IntegratedModem::setTxDelay(int v) { change(&ModemConfig::txDelayMs, std::clamp(v, 0, 2550)); }
void IntegratedModem::setTxTail(int v) { change(&ModemConfig::txTailMs, std::clamp(v, 0, 2550)); }
void IntegratedModem::setPersist(int v) { change(&ModemConfig::persist, std::clamp(v, 0, 255)); }
void IntegratedModem::setSlotTime(int v) { change(&ModemConfig::slotTimeMs, std::clamp(v, 0, 2550)); }
void IntegratedModem::setOwnConfig(bool v) { change(&ModemConfig::ownFile, v); }
void IntegratedModem::setOwnConfigFile(const QString &v) { change(&ModemConfig::ownFilePath, v.trimmed()); }
void IntegratedModem::setOwnChannel(int v) { change(&ModemConfig::ownChannel, std::clamp(v, 0, 15)); }

void IntegratedModem::refreshDevices()
{
    m_outputs = deviceList(audiodevices::outputs(), m_cfg.audioOut);
    m_inputs = deviceList(audiodevices::inputs(), m_cfg.audioIn);
    m_usb = androidptt::devices().join(QLatin1Char('\n'));
    emit devicesChanged();
}

QString IntegratedModem::generatedConfigPath() const
{
    return QDir::toNativeSeparators(generatedModemConfigPath());
}

QString IntegratedModem::direwolfVersion() const
{
    return DirewolfEngine::direwolfVersion();
}

QString IntegratedModem::configPath() const
{
    return m_cfg.ownFile ? m_cfg.ownFilePath : generatedModemConfigPath();
}

QString IntegratedModem::configText() const
{
    if (!m_cfg.ownFile)
        return m_cfg.generatedText(m_callsign);
    QFile file(m_cfg.ownFilePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return tr("Cannot read %1").arg(QDir::toNativeSeparators(m_cfg.ownFilePath));
    return QString::fromLocal8Bit(file.read(64 * 1024));
}

QString IntegratedModem::localPath(const QUrl &url) const
{
    return url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : url.toString();
}

void IntegratedModem::setCallsign(const QString &callsign)
{
    const QString call = callsign.trimmed().toUpper();
    if (call == m_callsign)
        return;
    m_callsign = call;
    // MYCALL is in the generated file only.
    if (!m_cfg.ownFile)
        scheduleApply();
}

// ---- lifecycle ----

int IntegratedModem::state() const
{
    if (!m_active)
        return Off;
    switch (m_engine->state()) {
    case DirewolfEngine::State::Running:
        return Running;
    case DirewolfEngine::State::Starting:
    case DirewolfEngine::State::Stopping:
        return Starting;
    case DirewolfEngine::State::Stopped:
        break;
    }
    return m_error.isEmpty() ? Starting : Error;
}

QString IntegratedModem::statusText() const
{
    switch (state()) {
    case Off:
        return tr("Off");
    case Starting:
        return tr("Starting Dire Wolf %1").arg(direwolfVersion());
    case Running:
        return m_cfg.listen || m_cfg.ownFile ? tr("Running, %1").arg(m_description)
                                             : tr("Running, %1, transmit only").arg(m_description);
    default:
        return m_error;
    }
}

void IntegratedModem::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    m_applyTimer.stop();
    m_retryTimer.stop();
    m_retryDelayS = 5;
    m_error.clear();
    if (active) {
        startCore();
    } else {
        m_restartWhenStopped = false;
        if (!m_pending.isEmpty())
            m_log->warning(tr("Integrated modem turned off: %n frame(s) not sent", nullptr, int(m_pending.size())));
        m_pending.clear();
        m_engine->stop();
    }
    emit stateChanged();
}

void IntegratedModem::scheduleApply()
{
    if (m_active)
        m_applyTimer.start();
}

void IntegratedModem::restart()
{
    if (!m_active)
        return;
    m_applyTimer.stop();
    applyNow();
}

void IntegratedModem::applyNow()
{
    if (!m_active)
        return;
    m_retryTimer.stop();
    m_retryDelayS = 5;
    m_error.clear();
    if (m_engine->state() == DirewolfEngine::State::Stopped) {
        startCore();
    } else {
        m_restartWhenStopped = true;
        m_engine->stop();
    }
    emit stateChanged();
}

void IntegratedModem::startCore()
{
    if (!m_active)
        return;
    if (m_engine->state() != DirewolfEngine::State::Stopped) {
        // Still stopping (turned off and on again quickly, say): start
        // once it has stopped.
        m_restartWhenStopped = true;
        return;
    }
    QString path;
    if (m_cfg.ownFile) {
        path = m_cfg.ownFilePath;
        if (path.isEmpty() || !QFileInfo(path).isFile()) {
            scheduleRetry(tr("The modem configuration file %1 does not exist")
                              .arg(QDir::toNativeSeparators(path)));
            return;
        }
        // A file without CHANNEL lines configures channel 0 only.
        QList<int> channels = channelsInConfig(path);
        if (channels.isEmpty())
            channels << 0;
        if (!channels.contains(m_cfg.ownChannel))
            m_log->warning(tr("Integrated modem: %1 declares no CHANNEL %2, the channel frames are sent on")
                               .arg(QDir::toNativeSeparators(path))
                               .arg(m_cfg.ownChannel));
    } else {
        path = generatedModemConfigPath();
        QStringList warnings;
        const QString text = m_cfg.generatedText(m_callsign, &warnings);
        for (const QString &w : std::as_const(warnings))
            m_log->warning(tr("Integrated modem: %1").arg(w));
        QString why;
        if (!writeModemConfig(path, text, &why)) {
            scheduleRetry(tr("The modem configuration could not be written: %1").arg(why));
            return;
        }
    }
    m_log->info(tr("Integrated modem: starting Dire Wolf %1 with %2")
                    .arg(direwolfVersion(), QDir::toNativeSeparators(path)));
    m_engine->start(path);
    emit stateChanged();
}

void IntegratedModem::scheduleRetry(const QString &reason)
{
    const int delay = m_retryDelayS;
    m_retryDelayS = std::min(60, m_retryDelayS * 2);
    m_error = tr("%1 - next attempt in %2 s").arg(reason).arg(delay);
    m_log->warning(tr("Integrated modem: %1").arg(m_error));
    m_retryTimer.start(delay * 1000);
    emit stateChanged();
}

void IntegratedModem::onStarted()
{
    m_startedAtMs = QDateTime::currentMSecsSinceEpoch();
    m_error.clear();
    const int chan = m_cfg.channel();
    m_description = m_engine->channelDescription(chan);
    if (!m_engine->channelIsRadio(chan)) {
        m_log->error(tr("Integrated modem: channel %1 is not a radio channel of the configuration, "
                        "nothing can be sent")
                         .arg(chan));
    } else {
        m_log->info(tr("Integrated modem running: %1, channel %2").arg(m_description).arg(chan));
    }
    emit stateChanged();
    flushPending();
}

void IntegratedModem::onStartFailed(const QString &reason)
{
    if (m_restartWhenStopped) {
        m_restartWhenStopped = false;
        QTimer::singleShot(200, this, &IntegratedModem::startCore);
        return;
    }
    if (m_active)
        scheduleRetry(tr("Dire Wolf could not start: %1").arg(reason));
    emit stateChanged();
}

void IntegratedModem::onStopped(bool afterFault)
{
    if (m_ptt) {
        m_ptt = false;
        emit pttChanged();
    }
    if (m_dcd) {
        m_dcd = false;
        emit dcdChanged();
    }
    if (m_restartWhenStopped) {
        m_restartWhenStopped = false;
        // The sound card is released a moment after the core stops.
        QTimer::singleShot(200, this, &IntegratedModem::startCore);
        emit stateChanged();
        return;
    }
    if (m_active && afterFault) {
        if (m_startedAtMs && QDateTime::currentMSecsSinceEpoch() - m_startedAtMs > kStableRunMs)
            m_retryDelayS = 5;
        scheduleRetry(tr("Dire Wolf stopped after a fault%1")
                          .arg(m_error.isEmpty() ? QString() : QStringLiteral(": %1").arg(m_error)));
    } else if (!m_active) {
        m_log->info(tr("Integrated modem stopped"));
    }
    emit stateChanged();
}

// ---- transmit ----

bool IntegratedModem::send(const QByteArray &frame)
{
    if (!m_active)
        return false;
    if (m_engine->isRunning()) {
        if (!m_engine->transmit(m_cfg.channel(), frame)) {
            m_log->error(tr("Integrated modem: the frame was refused (channel %1)").arg(m_cfg.channel()));
            return false;
        }
        ++m_sent;
        emit sentChanged();
        return true;
    }
    m_pending.append(frame);
    while (m_pending.size() > kMaxPending)
        m_pending.removeFirst();
    m_log->info(tr("Integrated modem not running yet: frame held (%n waiting)", nullptr, int(m_pending.size())));
    return true;
}

void IntegratedModem::flushPending()
{
    const QByteArrayList frames = m_pending;
    m_pending.clear();
    for (const QByteArray &f : frames)
        send(f);
}

} // namespace sargate
