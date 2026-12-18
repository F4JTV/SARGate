// SPDX-License-Identifier: GPL-3.0-or-later
// Activity log shared by all services, exposed to QML as "Log".
#pragma once

#include <QObject>
#include <QStringList>

namespace sargate {

class AppLog : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList entries READ entries NOTIFY changed)
    Q_PROPERTY(QString last READ last NOTIFY changed)

public:
    explicit AppLog(QObject *parent = nullptr);

    QStringList entries() const { return m_entries; }
    QString last() const { return m_entries.isEmpty() ? QString() : m_entries.constLast(); }

    void info(const QString &text);
    void warning(const QString &text);
    void error(const QString &text);

    Q_INVOKABLE void clear();

signals:
    void changed();

private:
    void add(const QString &tag, const QString &text);

    QStringList m_entries;
};

} // namespace sargate
