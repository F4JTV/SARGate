// SPDX-License-Identifier: GPL-3.0-or-later
// SARGate - Cospas-Sarsat 406 MHz beacon decoder and APRS gateway.
#include "app/AndroidSystem.h"
#include "app/AppLog.h"
#include "app/AprsGateway.h"
#include "app/AudioEngine.h"
#include "app/DecoderService.h"
#include "app/UiSettings.h"
#include "modem/IntegratedModem.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QSettings>
#include <QtQml>
#include <QtQml/qqmlextensionplugin.h>

// The QML user interface is a static QML module linked into the executable.
Q_IMPORT_QML_PLUGIN(SARGateUiPlugin)

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // Portable build: a file named "portable" next to the executable keeps
    // the settings in an INI file beside it rather than in the registry or
    // the user's configuration folder.
    const QString appDir = QCoreApplication::applicationDirPath();
    if (QFileInfo::exists(appDir + QStringLiteral("/portable"))) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, appDir + QStringLiteral("/settings"));
    }

    QGuiApplication::setOrganizationName(QStringLiteral("SARGate"));
    QGuiApplication::setApplicationName(QStringLiteral("SARGate"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("SARGate"));
    QGuiApplication::setApplicationVersion(QStringLiteral(SARGATE_VERSION));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/sargate.png")));

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("Fusion"));

    sargate::UiSettings ui;
    ui.applyLanguage();

    sargate::AppLog log;
    sargate::IntegratedModem modem(&log);
    sargate::AprsGateway gateway(&log, &modem);
    sargate::DecoderService decoder(&log, &gateway);
    sargate::AudioEngine audio(&log);
    QObject::connect(&audio, &sargate::AudioEngine::frameDecoded, &decoder, &sargate::DecoderService::onFrame);
    QObject::connect(&audio, &sargate::AudioEngine::runningChanged, &ui, [&] { ui.setDecoding(audio.running()); });
    decoder.beacons()->setPositionFormat(ui.positionFormat());
    QObject::connect(&ui, &sargate::UiSettings::positionFormatChanged, decoder.beacons(),
                     [&] { decoder.beacons()->setPositionFormat(ui.positionFormat()); });
    QObject::connect(&ui, &sargate::UiSettings::languageChanged, decoder.beacons(),
                     &sargate::BeaconListModel::refreshPositions);

    const char *uri = "SARGate.Backend";
    qmlRegisterSingletonInstance(uri, 1, 0, "Ui", &ui);
    qmlRegisterSingletonInstance(uri, 1, 0, "Log", &log);
    qmlRegisterSingletonInstance(uri, 1, 0, "Gateway", &gateway);
    qmlRegisterSingletonInstance(uri, 1, 0, "Modem", &modem);
    qmlRegisterSingletonInstance(uri, 1, 0, "Decoder", &decoder);
    qmlRegisterSingletonInstance(uri, 1, 0, "Audio", &audio);
    qmlRegisterUncreatableType<sargate::BeaconListModel>(uri, 1, 0, "BeaconListModel",
                                                         QStringLiteral("Provided by Decoder"));

    QQmlApplicationEngine engine;
    ui.setEngine(&engine);
    // Same resource prefix on Qt 6.4 (Ubuntu 24.04) and Qt 6.5+.
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/SARGateUi/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return -1;

    log.info(QCoreApplication::translate("main", "SARGate %1 started").arg(QCoreApplication::applicationVersion()));

    // Android: a foreground service keeps the receiver and the modem going
    // with the screen off, from the moment one of them runs until the end.
    const auto keepAlive = [&] {
        if (audio.running() || modem.active())
            sargate::androidsystem::startKeepAlive();
    };
    QObject::connect(&audio, &sargate::AudioEngine::runningChanged, &app, keepAlive);
    QObject::connect(&modem, &sargate::IntegratedModem::stateChanged, &app, keepAlive);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [] { sargate::androidsystem::stopKeepAlive(); });
    keepAlive();

    audio.startIfWanted();
    return app.exec();
}
