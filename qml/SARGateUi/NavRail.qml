import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// Left navigation between the decoder, the gateway and the system pages.
Rectangle {
    id: root

    property int currentIndex: 0

    signal navigate(int index)

    color: Theme.background
    implicitWidth: 236

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 4

        Label {
            Layout.leftMargin: 10
            Layout.topMargin: 8
            text: qsTr("DECODER")
            color: Theme.textFaint
            font.pixelSize: Theme.fontSmall
            font.letterSpacing: 1.2
        }
        NavButton {
            Layout.fillWidth: true
            badge: "406"
            caption: qsTr("Beacons")
            detail: Decoder.beacons.count === 0 ? qsTr("None decoded yet")
                                                : qsTr("%n beacon(s)", "", Decoder.beacons.count)
            selected: root.currentIndex === 0
            onClicked: root.navigate(0)
        }
        NavButton {
            Layout.fillWidth: true
            badge: "APRS"
            caption: qsTr("APRS gateway")
            detail: Gateway.exerciseMode ? qsTr("Exercise mode")
                    : !Gateway.anyOutput ? qsTr("Output off")
                    : qsTr("%n object(s) sent", "", Gateway.sentCount)
            alert: Gateway.exerciseMode || (Gateway.anyOutput && !Gateway.callsignValid)
            selected: root.currentIndex === 1
            onClicked: root.navigate(1)
        }

        Label {
            Layout.leftMargin: 10
            Layout.topMargin: 14
            text: qsTr("SYSTEM")
            color: Theme.textFaint
            font.pixelSize: Theme.fontSmall
            font.letterSpacing: 1.2
        }
        NavButton {
            Layout.fillWidth: true
            badge: "IN"
            caption: qsTr("Audio & settings")
            detail: Audio.running ? qsTr("Decoding") : Audio.lastError.length > 0 ? qsTr("Input error") : qsTr("Stopped")
            alert: !Audio.running && Audio.lastError.length > 0
            selected: root.currentIndex === 2
            onClicked: root.navigate(2)
        }
        NavButton {
            Layout.fillWidth: true
            badge: "LOG"
            caption: qsTr("Activity log")
            detail: qsTr("%n entries", "", Log.entries.length)
            selected: root.currentIndex === 3
            onClicked: root.navigate(3)
        }

        Item { Layout.fillHeight: true }

        Rectangle {
            Layout.fillWidth: true
            Layout.margins: 4
            implicitHeight: rules.implicitHeight + 20
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.border
            Label {
                id: rules
                anchors.fill: parent
                anchors.margins: 10
                text: qsTr("Self-test frames and ship security alerts are never relayed. Frames that needed BCH corrections are relayed once confirmed by an identical frame.")
                color: Theme.textDim
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSmall
            }
        }
    }
}
