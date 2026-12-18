import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// One-line status strip: latest log entry and counters.
Rectangle {
    id: root

    readonly property string lastLine: Log.last.length > 0 ? Log.last : qsTr("Ready")

    color: Theme.background
    implicitHeight: 28

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 16

        Label {
            Layout.fillWidth: true
            text: root.lastLine
            color: root.lastLine.indexOf("ERROR") >= 0 ? Theme.onAir
                   : root.lastLine.indexOf("WARNING") >= 0 ? Theme.warn : Theme.textDim
            font.family: Theme.mono
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Label {
            text: qsTr("%1 frames  ·  %2 beacons  ·  %3 APRS objects")
                  .arg(Decoder.frameCount).arg(Decoder.beacons.count).arg(Gateway.sentCount)
            color: Theme.textFaint
            font.pixelSize: Theme.fontSmall
        }
    }
}
