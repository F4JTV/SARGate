// SPDX-License-Identifier: GPL-3.0-or-later
#include "AndroidSystem.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>

namespace {
const char *const kService = "org/sargate/app/KeepAliveService";
bool g_started = false;
} // namespace

void sargate::androidsystem::startKeepAlive()
{
    if (g_started)
        return;
    g_started = true;
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
        QJniObject context = QNativeInterface::QAndroidApplication::context();
        if (!context.isValid())
            return;
        QJniObject::callStaticMethod<void>(kService, "start", "(Landroid/content/Context;)V", context.object());
    });
}

void sargate::androidsystem::stopKeepAlive()
{
    if (!g_started)
        return;
    g_started = false;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return;
    QJniObject::callStaticMethod<void>(kService, "stop", "(Landroid/content/Context;)V", context.object());
}

QString sargate::androidsystem::keepAliveStatus()
{
    const QJniObject status = QJniObject::callStaticObjectMethod(kService, "status", "()Ljava/lang/String;");
    return status.isValid() ? status.toString() : QStringLiteral("unknown");
}

#else

void sargate::androidsystem::startKeepAlive() {}
void sargate::androidsystem::stopKeepAlive() {}
QString sargate::androidsystem::keepAliveStatus()
{
    return QStringLiteral("not on Android");
}

#endif
