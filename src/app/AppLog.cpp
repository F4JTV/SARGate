// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppLog.h"

#include <QDateTime>

namespace sargate {

namespace {
constexpr int kMaxEntries = 2000;
}

AppLog::AppLog(QObject *parent) : QObject(parent) {}

void AppLog::info(const QString &text)
{
    add(QString(), text);
}

void AppLog::warning(const QString &text)
{
    add(QStringLiteral("WARNING "), text);
}

void AppLog::error(const QString &text)
{
    add(QStringLiteral("ERROR "), text);
}

void AppLog::clear()
{
    m_entries.clear();
    emit changed();
}

void AppLog::add(const QString &tag, const QString &text)
{
    const QString ts = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss'Z'"));
    m_entries.append(ts + QLatin1Char(' ') + tag + text);
    if (m_entries.size() > kMaxEntries)
        m_entries.erase(m_entries.begin(), m_entries.begin() + (m_entries.size() - kMaxEntries));
    emit changed();
}

} // namespace sargate
