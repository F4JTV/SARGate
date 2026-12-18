import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

ApplicationWindow {
    id: window

    property int page: 0

    width: 1320
    height: 860
    minimumWidth: 360
    minimumHeight: 560
    visible: true
    title: Gateway.exerciseMode ? qsTr("SARGate - exercise mode") : qsTr("SARGate")
    color: Theme.background

    palette.window: Theme.background
    palette.windowText: Theme.text
    palette.base: Theme.field
    palette.alternateBase: Theme.surface
    palette.text: Theme.text
    palette.button: Theme.surfaceRaised
    palette.buttonText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: "#ffffff"
    palette.mid: Theme.border
    palette.dark: Theme.background
    palette.light: Theme.borderStrong
    palette.midlight: Theme.borderStrong
    palette.shadow: "#000000"
    palette.toolTipBase: Theme.surfaceRaised
    palette.toolTipText: Theme.text
    palette.placeholderText: Theme.textFaint
    palette.brightText: "#ffffff"
    palette.link: Theme.info
    palette.disabled.text: Theme.textFaint
    palette.disabled.windowText: Theme.textFaint
    palette.disabled.buttonText: Theme.textFaint

    // Phones and narrow windows get the single-column layout.
    Binding {
        target: Theme
        property: "compact"
        value: window.width < 900
    }

    header: TopBar {
        onMenuClicked: drawer.open()
        onGatewayClicked: window.page = 1
        onAudioClicked: window.page = 2
    }

    footer: StatusFooter {
        visible: !Theme.compact
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        NavRail {
            visible: !Theme.compact
            Layout.fillHeight: true
            currentIndex: window.page
            onNavigate: index => window.page = index
        }
        Rectangle {
            visible: !Theme.compact
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            color: Theme.border
        }
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: window.page

            DecoderPage {}
            GatewayPage {}
            SettingsPage {}
            LogPage {}
        }
    }

    Drawer {
        id: drawer
        width: Math.min(window.width * 0.85, 280)
        height: window.height
        interactive: Theme.compact

        NavRail {
            anchors.fill: parent
            currentIndex: window.page
            onNavigate: index => {
                window.page = index
                drawer.close()
            }
        }
    }
}
