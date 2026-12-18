// SPDX-License-Identifier: GPL-3.0-or-later
#include "AprsGateway.h"

#include "../core/Aprs.h"
#include "AppLog.h"

#include <algorithm>
#include <cmath>

namespace sargate {

namespace {

// Experimental APRS destination block (APZxxx).
const char *kDestination = "APZ406";
constexpr int kMaxPackets = 100;

QString qs(const std::string &s)
{
    return QString::fromStdString(s);
}

} // namespace

AprsGateway::AprsGateway(AppLog *log, QObject *parent) : QObject(parent), m_log(log)
{
    m_settings.beginGroup(QStringLiteral("aprs"));
    m_callsign = m_settings.value(QStringLiteral("callsign")).toString().trimmed().toUpper();
    m_exercise = m_settings.value(QStringLiteral("exercise"), false).toBool();
    m_symbolMode = std::clamp(m_settings.value(QStringLiteral("symbolMode"), 0).toInt(), 0, 1);
    m_reminderMin = std::clamp(m_settings.value(QStringLiteral("reminderMinutes"), 5).toInt(), 1, 60);
    m_tncMode = std::clamp(m_settings.value(QStringLiteral("tncMode"), 1).toInt(), 0, 2);
    m_kissHost = m_settings.value(QStringLiteral("kissHost"), QStringLiteral("127.0.0.1")).toString();
    m_kissPort = m_settings.value(QStringLiteral("kissPort"), 8001).toInt();
    m_kissChannel = std::clamp(m_settings.value(QStringLiteral("kissChannel"), 0).toInt(), 0, 15);
    m_agwHost = m_settings.value(QStringLiteral("agwHost"), QStringLiteral("127.0.0.1")).toString();
    m_agwPort = m_settings.value(QStringLiteral("agwPort"), 8000).toInt();
    m_agwRadioPort = std::clamp(m_settings.value(QStringLiteral("agwRadioPort"), 0).toInt(), 0, 255);
    m_rfPath = m_settings.value(QStringLiteral("rfPath"), QStringLiteral("WIDE1-1,WIDE2-1")).toString();
    m_isEnabled = m_settings.value(QStringLiteral("aprsIsEnabled"), false).toBool();
    m_isServer = m_settings.value(QStringLiteral("aprsIsServer"), QStringLiteral("rotate.aprs2.net")).toString();
    m_isPort = m_settings.value(QStringLiteral("aprsIsPort"), 14580).toInt();
    m_passAuto = m_settings.value(QStringLiteral("passcodeAuto"), true).toBool();
    m_pass = m_settings.value(QStringLiteral("passcode"), -1).toInt();
    m_settings.endGroup();

    for (TcpLink *l : std::initializer_list<TcpLink *>{&m_kiss, &m_agw, &m_aprsIs}) {
        connect(l, &TcpLink::stateChanged, this, &AprsGateway::statusChanged);
        connect(l, &TcpLink::logMessage, this, [this](const QString &t, bool error) {
            error ? m_log->warning(t) : m_log->info(t);
        });
    }
    applyLinks();
}

void AprsGateway::save(const char *key, const QVariant &value)
{
    m_settings.setValue(QStringLiteral("aprs/") + QLatin1String(key), value);
    emit settingsChanged();
}

void AprsGateway::applyLinks()
{
    const QString call = callsignValid() ? m_callsign : QString();
    m_agw.setCallsign(call);
    m_kiss.configure(m_kissHost, static_cast<quint16>(m_kissPort), m_tncMode == 1);
    m_agw.configure(m_agwHost, static_cast<quint16>(m_agwPort), m_tncMode == 2);
    // APRS-IS needs a valid login before connecting.
    m_aprsIs.setLogin(call, effectivePasscode());
    m_aprsIs.configure(m_isServer, static_cast<quint16>(m_isPort), m_isEnabled && callsignValid());
    emit statusChanged();
}

void AprsGateway::reconnect()
{
    m_kiss.reconnect();
    m_agw.reconnect();
    m_aprsIs.reconnect();
}

// ---- settings ----

void AprsGateway::setCallsign(const QString &v)
{
    const QString c = v.trimmed().toUpper();
    if (c == m_callsign)
        return;
    m_callsign = c;
    save("callsign", c);
    applyLinks();
}

bool AprsGateway::callsignValid() const
{
    core::aprs::Callsign c;
    return core::aprs::parseCallsign(m_callsign.toStdString(), c);
}

void AprsGateway::setExerciseMode(bool v)
{
    if (v == m_exercise)
        return;
    m_exercise = v;
    m_lastSent.clear(); // the next frame of each beacon goes out with the new marking
    save("exercise", v);
    m_log->warning(v ? tr("Exercise mode ON: every APRS object is marked [EXERCISE]")
                     : tr("Exercise mode OFF"));
}

void AprsGateway::setSymbolMode(int v)
{
    v = std::clamp(v, 0, 1);
    if (v == m_symbolMode)
        return;
    m_symbolMode = v;
    save("symbolMode", v);
}

void AprsGateway::setReminderMinutes(int v)
{
    v = std::clamp(v, 1, 60);
    if (v == m_reminderMin)
        return;
    m_reminderMin = v;
    save("reminderMinutes", v);
}

void AprsGateway::setTncMode(int v)
{
    v = std::clamp(v, 0, 2);
    if (v == m_tncMode)
        return;
    m_tncMode = v;
    save("tncMode", v);
    applyLinks();
}

void AprsGateway::setKissHost(const QString &v)
{
    if (v.trimmed() == m_kissHost)
        return;
    m_kissHost = v.trimmed();
    save("kissHost", m_kissHost);
    applyLinks();
}

void AprsGateway::setKissPort(int v)
{
    v = std::clamp(v, 1, 65535);
    if (v == m_kissPort)
        return;
    m_kissPort = v;
    save("kissPort", v);
    applyLinks();
}

void AprsGateway::setKissChannel(int v)
{
    v = std::clamp(v, 0, 15);
    if (v == m_kissChannel)
        return;
    m_kissChannel = v;
    save("kissChannel", v);
}

void AprsGateway::setAgwHost(const QString &v)
{
    if (v.trimmed() == m_agwHost)
        return;
    m_agwHost = v.trimmed();
    save("agwHost", m_agwHost);
    applyLinks();
}

void AprsGateway::setAgwPort(int v)
{
    v = std::clamp(v, 1, 65535);
    if (v == m_agwPort)
        return;
    m_agwPort = v;
    save("agwPort", v);
    applyLinks();
}

void AprsGateway::setAgwRadioPort(int v)
{
    v = std::clamp(v, 0, 255);
    if (v == m_agwRadioPort)
        return;
    m_agwRadioPort = v;
    save("agwRadioPort", v);
}

void AprsGateway::setRfPath(const QString &v)
{
    const QString p = v.trimmed().toUpper();
    if (p == m_rfPath)
        return;
    m_rfPath = p;
    save("rfPath", p);
}

bool AprsGateway::rfPathValid() const
{
    return core::aprs::validRfPath(core::aprs::splitPath(m_rfPath.toStdString()));
}

void AprsGateway::setAprsIsEnabled(bool v)
{
    if (v == m_isEnabled)
        return;
    m_isEnabled = v;
    save("aprsIsEnabled", v);
    applyLinks();
}

void AprsGateway::setAprsIsServer(const QString &v)
{
    if (v.trimmed() == m_isServer)
        return;
    m_isServer = v.trimmed();
    save("aprsIsServer", m_isServer);
    applyLinks();
}

void AprsGateway::setAprsIsPort(int v)
{
    v = std::clamp(v, 1, 65535);
    if (v == m_isPort)
        return;
    m_isPort = v;
    save("aprsIsPort", v);
    applyLinks();
}

void AprsGateway::setPasscodeAuto(bool v)
{
    if (v == m_passAuto)
        return;
    m_passAuto = v;
    save("passcodeAuto", v);
    applyLinks();
}

void AprsGateway::setPasscode(int v)
{
    v = std::clamp(v, -1, 32767);
    if (v == m_pass)
        return;
    m_pass = v;
    save("passcode", v);
    applyLinks();
}

int AprsGateway::effectivePasscode() const
{
    if (!callsignValid())
        return -1;
    return m_passAuto ? core::aprs::passcode(m_callsign.toStdString()) : m_pass;
}

int AprsGateway::tncState() const
{
    switch (m_tncMode) {
    case 1: return m_kiss.state();
    case 2: return m_agw.state();
    default: return TcpLink::Off;
    }
}

QString AprsGateway::tncStatus() const
{
    switch (m_tncMode) {
    case 1: return m_kiss.statusText();
    case 2: return m_agw.statusText();
    default: return tr("Off");
    }
}

QString AprsGateway::destination() const
{
    return QString::fromLatin1(kDestination);
}

void AprsGateway::clearPackets()
{
    m_packets.clear();
    emit packetsChanged();
}

// ---- relay policy ----

RelayResult AprsGateway::relay(const BeaconEvent &event)
{
    const core::Beacon406 &b = event.beacon;
    RelayResult r;
    r.objectName = qs(core::aprs::objectName(b)).trimmed();

    if (b.selfTest) {
        r.state = RelayState::Filtered;
        r.text = tr("Not relayed: self-test frame");
        return r;
    }
    if (b.kind == core::BeaconKind::ShipSecurity) {
        // SSAS alerts are covert by design: never broadcast their position.
        r.state = RelayState::Filtered;
        r.text = tr("Not relayed: ship security alerts are confidential");
        return r;
    }
    if (b.cancellation) {
        r.state = RelayState::Filtered;
        r.text = tr("Not relayed: ELT(DT) cancellation message");
        return r;
    }
    if (!b.hasPosition) {
        r.state = RelayState::Filtered;
        r.text = tr("Not relayed: no encoded position");
        return r;
    }
    if (!event.confirmed) {
        r.state = RelayState::Held;
        r.text = tr("Held: frame needed BCH corrections, waiting for a second identical frame");
        return r;
    }
    if (!anyOutput()) {
        r.state = RelayState::Off;
        r.text = tr("APRS output is off");
        return r;
    }
    if (!callsignValid()) {
        r.state = RelayState::Error;
        r.text = tr("Not relayed: set a valid callsign in APRS gateway");
        return r;
    }

    const QString key = qs(b.hexId15);
    const QDateTime now = event.utc;
    const auto it = m_lastSent.constFind(key);
    const bool first = it == m_lastSent.constEnd();
    const bool moved = !first && (std::fabs(it->lat - b.latitude) > 1e-7 || std::fabs(it->lon - b.longitude) > 1e-7);
    const bool due = !first && it->at.secsTo(now) >= static_cast<qint64>(m_reminderMin) * 60;
    if (!first && !moved && !due) {
        const QDateTime next = it->at.addSecs(static_cast<qint64>(m_reminderMin) * 60);
        r.state = RelayState::Sent;
        r.text = tr("Sent at %1, next reminder after %2")
                     .arg(it->at.toString(QStringLiteral("HH:mm:ss'Z'")), next.toString(QStringLiteral("HH:mm'Z'")));
        return r;
    }

    QStringList via;
    transmit(event, r.objectName, via);
    m_lastSent.insert(key, Sent{now, b.latitude, b.longitude});
    r.state = RelayState::Sent;
    r.text = tr("Sent at %1 via %2%3")
                 .arg(now.toString(QStringLiteral("HH:mm:ss'Z'")), via.join(QStringLiteral(" + ")),
                      first ? QString() : moved ? tr(" (new position)") : tr(" (reminder)"));
    return r;
}

void AprsGateway::transmit(const BeaconEvent &event, const QString &objectName, QStringList &via)
{
    namespace aprs = core::aprs;
    const core::Beacon406 &b = event.beacon;
    const std::string comment = aprs::objectComment(b, m_exercise);
    const aprs::Symbol sym = aprs::symbolFor(b.kind, static_cast<aprs::SymbolMode>(m_symbolMode));
    const std::string info = aprs::objectInfo(objectName.toStdString(), b.latitude, b.longitude, sym,
                                              comment, static_cast<std::time_t>(event.utc.toSecsSinceEpoch()));
    const std::string src = m_callsign.toStdString();
    const std::string dst = kDestination;
    std::vector<std::string> path = aprs::splitPath(m_rfPath.toStdString());
    if (!aprs::validRfPath(path)) {
        m_log->warning(tr("Invalid RF path \"%1\": sent without digipeater path").arg(m_rfPath));
        path.clear();
    }

    const QString stamp = event.utc.toString(QStringLiteral("HH:mm:ss'Z'"));
    if (m_tncMode == 1) {
        const auto frame = aprs::kissFrame(aprs::ax25UiFrame(src, dst, path, info), m_kissChannel);
        m_kiss.send(QByteArray(reinterpret_cast<const char *>(frame.data()), static_cast<qsizetype>(frame.size())));
        via << QStringLiteral("KISS");
        m_packets.prepend(stamp + QStringLiteral("  RF   ") + qs(aprs::tnc2(src, dst, path, info)));
    } else if (m_tncMode == 2) {
        const auto frame = aprs::agwpeUnproto(m_agwRadioPort, src, dst, path, info);
        m_agw.send(QByteArray(reinterpret_cast<const char *>(frame.data()), static_cast<qsizetype>(frame.size())));
        via << QStringLiteral("AGWPE");
        m_packets.prepend(stamp + QStringLiteral("  RF   ") + qs(aprs::tnc2(src, dst, path, info)));
    }
    if (m_isEnabled) {
        const std::string line = aprs::tnc2(src, dst, {"TCPIP*"}, info);
        m_aprsIs.send(QByteArray::fromStdString(line + "\r\n"));
        via << QStringLiteral("APRS-IS");
        m_packets.prepend(stamp + QStringLiteral("  IS   ") + qs(line));
    }
    while (m_packets.size() > kMaxPackets)
        m_packets.removeLast();
    ++m_sent;
    emit packetsChanged();
}

} // namespace sargate
