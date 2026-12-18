// SPDX-License-Identifier: GPL-3.0-or-later
// TCP links of the APRS gateway: KISS TCP and AGWPE to a TNC program such as
// Direwolf, and an APRS-IS client. They reconnect on their own and keep a
// short queue while disconnected.
#pragma once

#include <QByteArrayList>
#include <QElapsedTimer>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

namespace sargate {

class TcpLink : public QObject
{
    Q_OBJECT

public:
    enum State { Off = 0, Connecting = 1, Connected = 2, Error = 3 };
    Q_ENUM(State)

    explicit TcpLink(const QString &name, QObject *parent = nullptr);

    void configure(const QString &host, quint16 port, bool enabled);
    void reconnect();

    State state() const { return m_state; }
    QString statusText() const { return m_status; }
    bool enabled() const { return m_enabled; }

    // Sent at once when ready, otherwise queued (most recent 20 kept).
    void send(const QByteArray &data);

signals:
    void stateChanged();
    void logMessage(const QString &text, bool error);

protected:
    virtual void onConnected() { setReady(); }
    virtual void onData(const QByteArray &data) { Q_UNUSED(data) }
    void setReady();
    void setState(State s, const QString &text);
    void fail(const QString &text);
    QTcpSocket m_socket;
    QString m_name;

private:
    void connectNow();

    QTimer m_retry;
    QByteArrayList m_queue;
    QString m_host;
    quint16 m_port = 0;
    bool m_enabled = false;
    bool m_ready = false;
    State m_state = Off;
    QString m_status;
};

class KissTcpLink : public TcpLink
{
    Q_OBJECT
public:
    explicit KissTcpLink(QObject *parent = nullptr) : TcpLink(QStringLiteral("KISS TCP"), parent) {}
};

class AgwpeLink : public TcpLink
{
    Q_OBJECT
public:
    explicit AgwpeLink(QObject *parent = nullptr) : TcpLink(QStringLiteral("AGWPE"), parent) {}
    void setCallsign(const QString &call) { m_call = call; }

protected:
    void onConnected() override;

private:
    QString m_call;
};

class AprsIsLink : public TcpLink
{
    Q_OBJECT
public:
    explicit AprsIsLink(QObject *parent = nullptr);
    void setLogin(const QString &callsign, int passcode);
    bool verified() const { return m_verified; }

protected:
    void onConnected() override;
    void onData(const QByteArray &data) override;

private:
    QString m_call;
    int m_pass = -1;
    bool m_verified = false;
    QByteArray m_rx;
    QElapsedTimer m_lastRx;
    QTimer m_watchdog;
};

} // namespace sargate
