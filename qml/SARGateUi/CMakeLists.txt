set_source_files_properties(Theme.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_library(sargate_ui STATIC)

qt_add_qml_module(sargate_ui
    URI SARGateUi
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        BeaconCard.qml
        BeaconDetails.qml
        Card.qml
        DecoderPage.qml
        FieldLabel.qml
        GatewayPage.qml
        LevelMeter.qml
        LogPage.qml
        Main.qml
        MenuButton.qml
        ModemCard.qml
        NavButton.qml
        NavRail.qml
        NumberField.qml
        SettingsPage.qml
        StatusFooter.qml
        StatusPill.qml
        Tag.qml
        Theme.qml
        TopBar.qml
)
