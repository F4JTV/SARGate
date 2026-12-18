// SPDX-License-Identifier: GPL-3.0-or-later
#include "TcpLinks.h"

#include "../core/Aprs.h"

#include <QCoreApplication>

namespace sargate {

namespace {
constexpr int kRetryMs = 10000;
constexpr int kMaxQueue = 20;
} // namespace

TcpLink::TcpLink(const QString &name, QObject *parent) : QObject(parent), m_name(name)
{
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &TcpLink::connectNow);

    connect(&m_socket, &QTcpSocket::connected, this, [this] {
        m_socket.setSocketOption(QAbstractSocket::KeepAliveOption, 1);
        m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
        setState(Connecting, tr("Connected to %1:%2, logging in").arg(m_host).arg(m_port));
        onConnected();
    });
    connect(&m_socket, &QTcpSocket::readyRead, this, [this] { onData(m_socket.readAll()); });
    connect(&m_socket, &QTcpSocket::disconnected, this, [this] {
        m_ready = false;
        if (m_enabled) {
            setState(Error, tr("Disconnected from %1:%2, retrying").arg(m_host).arg(m_port));
            emit logMessage(tr("%1: connection to %2:%3 lost").arg(m_name, m_host).arg(m_port), true);
            m_retry.start(kRetryMs);
        }
    });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!m_enabled)
            return;
        m_ready = false;
        const QString text = tr("%1:%2 - %3").arg(m_host).arg(m_port).arg(m_socket.errorString());
        if (m_state != Error || m_status != text)
            emit logMessage(QStringLiteral("%1: %2").arg(m_name, text), true);
        setState(Error, text);
        if (m_socket.state() == QAbstractSocket::UnconnectedState)
            m_retry.start(kRetryMs);
    });
}

void TcpLink::configure(const QString &host, quint16 port, bool enabled)
{
    const bool changed = host != m_host || port != m_port || enabled != m_enabled;
    m_host = host.trimmed();
    m_port = port;
    m_enabled = enabled;
    if (!changed)
        return;
    if (!enabled) {
        m_retry.stop();
        m_ready = false;
        m_queue.clear();
        m_socket.abort();
        setState(Off, tr("Off"));
        return;
    }
    reconnect();
}

void TcpLink::reconnect()
{
    if (!m_enabled)
        return;
    m_retry.stop();
    m_ready = false;
    m_socket.abort();
    connectNow();
}

void TcpLink::connectNow()
{
    if (!m_enabled)
        return;
    if (m_host.isEmpty() || m_port == 0) {
        setState(Error, tr("No host or port"));
        return;
    }
    setState(Connecting, tr("Connecting to %1:%2").arg(m_host).arg(m_port));
    m_socket.connectToHost(m_host, m_port);
}

void TcpLink::setReady()
{
    m_ready = true;
    setState(Connected, tr("Connected to %1:%2").arg(m_host).arg(m_port));
    emit logMessage(tr("%1: connected to %2:%3").arg(m_name, m_host).arg(m_port), false);
    while (!m_queue.isEmpty())
        m_socket.write(m_queue.takeFirst());
}

void TcpLink::send(const QByteArray &data)
{
    if (!m_enabled)
        return;
    if (m_ready && m_socket.state() == QAbstractSocket::ConnectedState) {
        m_socket.write(data);
        return;
    }
    m_queue.append(data);
    while (m_queue.size() > kMaxQueue)
        m_queue.removeFirst();
}

void TcpLink::setState(State s, const QString &text)
{
    if (s == m_state && text == m_status)
        return;
    m_state = s;
    m_status = text;
    emit stateChanged();
}

void TcpLink::fail(const QString &text)
{
    m_ready = false;
    setState(Error, text);
    emit logMessage(QStringLiteral("%1: %2").arg(m_name, text), true);
}

// ---------------------------------------------------------------------------

void AgwpeLink::onConnected()
{
    // Register the callsign (Direwolf accepts unproto frames without it, but
    // other AGWPE servers expect it).
    if (!m_call.isEmpty()) {
        const auto reg = core::aprs::agwpeRegister(m_call.toStdString());
        m_socket.write(reinterpret_cast<const char *>(reg.data()), static_cast<qint64>(reg.size()));
    }
    setReady();
}

// ---------------------------------------------------------------------------

AprsIsLink::AprsIsLink(QObject *parent) : TcpLink(QStringLiteral("APRS-IS"), parent)
{
    // Servers send a "# ..." comment line every 20 s: silence means a dead link.
    m_watchdog.setInterval(30000);
    connect(&m_watchdog, &QTimer::timeout, this, [this] {
        if (m_socket.state() == QAbstractSocket::ConnectedState && m_lastRx.isValid()
            && m_lastRx.elapsed() > 120000) {
            emit logMessage(tr("APRS-IS: no data from the server for 2 minutes, reconnecting"), true);
            reconnect();
        }
    });
    m_watchdog.start();
}

void AprsIsLink::setLogin(const QString &callsign, int passcode)
{
    if (callsign == m_call && passcode == m_pass)
        return;
    m_call = callsign;
    m_pass = passcode;
    reconnect();
}

void AprsIsLink::onConnected()
{
    m_verified = false;
    m_rx.clear();
    m_lastRx.start();
    const QString login = QStringLiteral("user %1 pass %2 vers SARGate %3\r\n")
                              .arg(m_call)
                              .arg(m_pass)
                              .arg(QCoreApplication::applicationVersion());
    m_socket.write(login.toLatin1());
}

void AprsIsLink::onData(const QByteArray &data)
{
    m_lastRx.start();
    m_rx += data;
    int nl;
    while ((nl = m_rx.indexOf('\n')) >= 0) {
        const QByteArray line = m_rx.left(nl).trimmed();
        m_rx.remove(0, nl + 1);
        if (!line.startsWith("# logresp"))
            continue;
        // "# logresp CALL verified, server T2XXX" or "... unverified, ..."
        if (line.contains(" verified")) {
            m_verified = true;
            setReady();
            const int srv = line.indexOf("server ");
            if (srv > 0)
                emit logMessage(tr("APRS-IS: login verified (%1)").arg(QString::fromLatin1(line.mid(srv))), false);
        } else {
            m_verified = false;
            fail(tr("Login refused or unverified: check the callsign and passcode"));
        }
    }
    if (m_rx.size() > 65536)
        m_rx.clear();
}

} // namespace sargate
