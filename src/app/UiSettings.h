// SPDX-License-Identifier: GPL-3.0-or-later
// User-interface preferences exposed to QML as "Ui": theme, language and
// (Android) keeping the screen on while decoding.
#pragma once

#include <QObject>
#include <QSettings>
#include <QTranslator>

class QQmlEngine;

namespace sargate {

class UiSettings : public QObject
{
    Q_OBJECT
    // 0 = dark, 1 = light, 2 = follow the system colour scheme
    Q_PROPERTY(int themeMode READ themeMode WRITE setThemeMode NOTIFY themeChanged)
    Q_PROPERTY(bool dark READ dark NOTIFY themeChanged)
    Q_PROPERTY(bool systemThemeSupported READ systemThemeSupported CONSTANT)
    // 0 = system language, 1 = English, 2 = French
    Q_PROPERTY(int language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool keepScreenOn READ keepScreenOn WRITE setKeepScreenOn NOTIFY keepScreenOnChanged)
    // 0 = DMS (default), 1 = degrees and decimal minutes, 2 = decimal degrees,
    // 3 = UTM, 4 = MGRS
    Q_PROPERTY(int positionFormat READ positionFormat WRITE setPositionFormat NOTIFY positionFormatChanged)
    Q_PROPERTY(bool android READ android CONSTANT)

public:
    explicit UiSettings(QObject *parent = nullptr);

    int themeMode() const { return m_themeMode; }
    void setThemeMode(int mode);
    bool dark() const;
    bool systemThemeSupported() const;

    int language() const { return m_language; }
    void setLanguage(int lang);
    // Installs the translator for the current choice; call before loading QML.
    void applyLanguage();
    void setEngine(QQmlEngine *engine) { m_engine = engine; }

    int positionFormat() const { return m_positionFormat; }
    void setPositionFormat(int format);
    // A position in the current format and language (example in the settings).
    Q_INVOKABLE QString formatPosition(double lat, double lon) const;

    bool keepScreenOn() const { return m_keepScreenOn; }
    void setKeepScreenOn(bool on);
    // Called when decoding starts or stops (Android keeps the screen on while
    // decoding, if enabled, so the system does not stop the capture).
    void setDecoding(bool decoding);
    bool android() const;

signals:
    void themeChanged();
    void languageChanged();
    void keepScreenOnChanged();
    void positionFormatChanged();

private:
    void applyScreenFlag();

    QSettings m_settings;
    QTranslator m_translator;
    bool m_translatorInstalled = false;
    QQmlEngine *m_engine = nullptr;
    int m_themeMode = 0;
    int m_language = 0;
    bool m_keepScreenOn = true;
    int m_positionFormat = 0;
    bool m_decoding = false;
};

} // namespace sargate
