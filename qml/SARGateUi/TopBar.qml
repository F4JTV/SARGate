import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// Application header: name, link status and start/stop of the decoder.
Rectangle {
    id: root

    signal menuClicked()
    signal gatewayClicked()
    signal audioClicked()

    color: Theme.background
    implicitHeight: Theme.compact ? 50 : 58

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.compact ? 4 : 18
        anchors.rightMargin: Theme.compact ? 8 : 14
        spacing: Theme.compact ? 6 : 10

        MenuButton {
            visible: Theme.compact
            onClicked: root.menuClicked()
        }
        Image {
            source: "qrc:/icons/sargate.png"
            sourceSize.width: 34
            sourceSize.height: 34
            Layout.preferredWidth: 34
            Layout.preferredHeight: 34
            Accessible.ignored: true
        }
        ColumnLayout {
            spacing: 0
            Label {
                text: "SARGate"
                color: Theme.text
                font.pixelSize: Theme.fontTitle
                font.bold: true
                font.letterSpacing: 0.5
            }
            Label {
                visible: !Theme.compact
                text: qsTr("406 MHz beacon decoder and APRS gateway")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
        }

        Item { Layout.fillWidth: true }

        Rectangle {
            visible: Gateway.exerciseMode
            Layout.preferredHeight: 28
            Layout.preferredWidth: exLabel.implicitWidth + 20
            radius: 4
            color: Theme.accentSoft
            border.color: Theme.accent
            Label {
                id: exLabel
                anchors.centerIn: parent
                text: Theme.compact ? qsTr("EX") : qsTr("EXERCISE")
                color: Theme.accent
                font.bold: true
                font.pixelSize: Theme.fontSmall
                font.letterSpacing: 1
            }
        }

        StatusPill {
            visible: !Theme.compact
            caption: qsTr("Audio")
            status: Audio.running ? 2 : Audio.starting ? 1 : Audio.lastError.length > 0 ? 3 : 0
            detail: Audio.running ? Audio.formatText : Audio.lastError
            onClicked: root.audioClicked()
        }
        StatusPill {
            visible: !Theme.compact && Gateway.tncMode !== 0
            caption: Gateway.tncMode === 1 ? qsTr("KISS") : Gateway.tncMode === 2 ? qsTr("AGWPE") : qsTr("Modem")
            status: Gateway.tncState
            detail: Gateway.tncStatus
            onClicked: root.gatewayClicked()
        }
        StatusPill {
            visible: !Theme.compact && Gateway.aprsIsEnabled
            caption: qsTr("APRS-IS")
            status: Gateway.aprsIsState
            detail: Gateway.aprsIsStatus
            onClicked: root.gatewayClicked()
        }

        Button {
            text: Audio.running || Audio.starting ? (Theme.compact ? qsTr("Stop") : qsTr("Stop decoding"))
                                                  : (Theme.compact ? qsTr("Start") : qsTr("Start decoding"))
            highlighted: !Audio.running && !Audio.starting
            palette.button: Audio.running ? Theme.surfaceRaised : Theme.accent
            palette.buttonText: Audio.running ? Theme.text : "white"
            font.bold: true
            onClicked: Audio.running || Audio.starting ? Audio.stop() : Audio.start()
        }
    }
}
