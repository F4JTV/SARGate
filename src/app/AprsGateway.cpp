// SPDX-License-Identifier: GPL-3.0-or-later
#include "AprsGateway.h"

#include "../core/Aprs.h"
#include "AppLog.h"
#include "../modem/IntegratedModem.h"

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

AprsGateway::AprsGateway(AppLog *log, IntegratedModem *modem, QObject *parent)
    : QObject(parent), m_log(log), m_modem(modem)
{
    m_settings.beginGroup(QStringLiteral("aprs"));
    m_callsign = m_settings.value(QStringLiteral("callsign")).toString().trimmed().toUpper();
    m_exercise = m_settings.value(QStringLiteral("exercise"), false).toBool();
    m_symbolMode = std::clamp(m_settings.value(QStringLiteral("symbolMode"), 0).toInt(), 0, 1);
    m_reminderMin = std::clamp(m_settings.value(QStringLiteral("reminderMinutes"), 5).toInt(), 1, 60);
    m_tncMode = std::clamp(m_settings.value(QStringLiteral("tncMode"), 1).toInt(), 0, 3);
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
    connect(m_modem, &IntegratedModem::stateChanged, this, &AprsGateway::statusChanged);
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
    m_kiss.configure(m_kissHost, static_cast<quint16>(m_kissPort), m_tncMode == TncKiss);
    m_agw.configure(m_agwHost, static_cast<quint16>(m_agwPort), m_tncMode == TncAgwpe);
    m_modem->setCallsign(call);
    m_modem->setActive(m_tncMode == TncModem);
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
    m_modem->restart();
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
    v = std::clamp(v, 0, 3);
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
    case TncKiss: return m_kiss.state();
    case TncAgwpe: return m_agw.state();
    case TncModem: return m_modem->state();
    default: return TcpLink::Off;
    }
}

QString AprsGateway::tncStatus() const
{
    switch (m_tncMode) {
    case TncKiss: return m_kiss.statusText();
    case TncAgwpe: return m_agw.statusText();
    case TncModem: return m_modem->statusText();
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

QString AprsGateway::sendRf(const std::string &src, const std::string &dst, const std::vector<std::string> &path,
                           const std::string &info, const QString &stamp)
{
    namespace aprs = core::aprs;
    QString via;
    if (m_tncMode == TncKiss) {
        const auto frame = aprs::kissFrame(aprs::ax25UiFrame(src, dst, path, info), m_kissChannel);
        m_kiss.send(QByteArray(reinterpret_cast<const char *>(frame.data()), static_cast<qsizetype>(frame.size())));
        via = QStringLiteral("KISS");
    } else if (m_tncMode == TncAgwpe) {
        const auto frame = aprs::agwpeUnproto(m_agwRadioPort, src, dst, path, info);
        m_agw.send(QByteArray(reinterpret_cast<const char *>(frame.data()), static_cast<qsizetype>(frame.size())));
        via = QStringLiteral("AGWPE");
    } else if (m_tncMode == TncModem) {
        const auto frame = aprs::ax25UiFrame(src, dst, path, info);
        if (m_modem->send(QByteArray(reinterpret_cast<const char *>(frame.data()), static_cast<qsizetype>(frame.size()))))
            via = QStringLiteral("Dire Wolf");
    }
    if (!via.isEmpty())
        m_packets.prepend(stamp + QStringLiteral("  RF   ") + qs(aprs::tnc2(src, dst, path, info)));
    return via;
}

QString AprsGateway::sendTestPacket()
{
    if (m_tncMode == TncOff)
        return tr("No TNC selected");
    if (!callsignValid())
        return tr("Set a valid callsign first");
    namespace aprs = core::aprs;
    std::vector<std::string> path = aprs::splitPath(m_rfPath.toStdString());
    if (!aprs::validRfPath(path))
        path.clear();
    // A station status (">" data type): it says who is testing, and is not
    // mistaken for an object or a position.
    const std::string info = ">SARGate " + std::string(SARGATE_VERSION) + " 406 MHz gateway test";
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QString via = sendRf(m_callsign.toStdString(), kDestination, path, info,
                               now.toString(QStringLiteral("HH:mm:ss'Z'")));
    while (m_packets.size() > kMaxPackets)
        m_packets.removeLast();
    emit packetsChanged();
    if (via.isEmpty())
        return tr("Test packet not sent");
    m_log->info(tr("Test packet sent via %1").arg(via));
    return tr("Test packet sent via %1 at %2").arg(via, now.toString(QStringLiteral("HH:mm:ss'Z'")));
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
    const QString rf = sendRf(src, dst, path, info, stamp);
    if (!rf.isEmpty())
        via << rf;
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
