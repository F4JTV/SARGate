// SPDX-License-Identifier: GPL-3.0-or-later
#include "UiSettings.h"

#include "../core/Geo.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlEngine>
#include <QStyleHints>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

namespace sargate {

UiSettings::UiSettings(QObject *parent) : QObject(parent)
{
    m_themeMode = m_settings.value(QStringLiteral("ui/themeMode"), 0).toInt();
    if (m_themeMode < 0 || m_themeMode > 2)
        m_themeMode = 0;
    m_language = m_settings.value(QStringLiteral("ui/language"), 0).toInt();
    if (m_language < 0 || m_language > 2)
        m_language = 0;
    m_keepScreenOn = m_settings.value(QStringLiteral("ui/keepScreenOn"), true).toBool();
    m_positionFormat = m_settings.value(QStringLiteral("ui/positionFormat"), 0).toInt();
    if (m_positionFormat < 0 || m_positionFormat >= core::kCoordFormatCount)
        m_positionFormat = 0;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (m_themeMode == 2)
            emit themeChanged();
    });
#endif
}

void UiSettings::setThemeMode(int mode)
{
    if (mode < 0 || mode > 2 || mode == m_themeMode)
        return;
    m_themeMode = mode;
    m_settings.setValue(QStringLiteral("ui/themeMode"), mode);
    emit themeChanged();
}

bool UiSettings::systemThemeSupported() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    return true;
#else
    return false;
#endif
}

bool UiSettings::dark() const
{
    switch (m_themeMode) {
    case 1:
        return false;
    case 2:
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        return QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
#else
        return true;
#endif
    default:
        return true;
    }
}

void UiSettings::setLanguage(int lang)
{
    if (lang < 0 || lang > 2 || lang == m_language)
        return;
    m_language = lang;
    m_settings.setValue(QStringLiteral("ui/language"), lang);
    applyLanguage();
    if (m_engine)
        m_engine->retranslate();
    emit languageChanged();
}

void UiSettings::applyLanguage()
{
    bool french = false;
    if (m_language == 2)
        french = true;
    else if (m_language == 0)
        french = QLocale::system().language() == QLocale::French;

    if (m_translatorInstalled) {
        QCoreApplication::removeTranslator(&m_translator);
        m_translatorInstalled = false;
    }
    if (french && m_translator.load(QStringLiteral(":/i18n/sargate_fr.qm"))) {
        QCoreApplication::installTranslator(&m_translator);
        m_translatorInstalled = true;
        QLocale::setDefault(QLocale(QLocale::French));
    } else {
        QLocale::setDefault(QLocale(QLocale::English));
    }
}

void UiSettings::setPositionFormat(int format)
{
    if (format < 0 || format >= core::kCoordFormatCount || format == m_positionFormat)
        return;
    m_positionFormat = format;
    m_settings.setValue(QStringLiteral("ui/positionFormat"), format);
    emit positionFormatChanged();
}

QString UiSettings::formatPosition(double lat, double lon) const
{
    const char sep = QLocale().decimalPoint() == QStringLiteral(",") ? ',' : '.';
    return QString::fromStdString(
        core::formatPosition(lat, lon, static_cast<core::CoordFormat>(m_positionFormat), sep));
}

void UiSettings::setKeepScreenOn(bool on)
{
    if (on == m_keepScreenOn)
        return;
    m_keepScreenOn = on;
    m_settings.setValue(QStringLiteral("ui/keepScreenOn"), on);
    applyScreenFlag();
    emit keepScreenOnChanged();
}

void UiSettings::setDecoding(bool decoding)
{
    if (decoding == m_decoding)
        return;
    m_decoding = decoding;
    applyScreenFlag();
}

bool UiSettings::android() const
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

void UiSettings::applyScreenFlag()
{
#ifdef Q_OS_ANDROID
    const bool on = m_keepScreenOn && m_decoding;
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([on] {
        QJniObject activity(QNativeInterface::QAndroidApplication::context());
        if (!activity.isValid())
            return;
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (!window.isValid())
            return;
        constexpr jint FLAG_KEEP_SCREEN_ON = 0x00000080;
        if (on)
            window.callMethod<void>("addFlags", "(I)V", FLAG_KEEP_SCREEN_ON);
        else
            window.callMethod<void>("clearFlags", "(I)V", FLAG_KEEP_SCREEN_ON);
    });
#endif
}

} // namespace sargate
