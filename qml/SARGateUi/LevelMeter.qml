import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Horizontal input level meter, -60 to 0 dBFS.
ColumnLayout {
    id: root

    property real levelDb: -120
    property bool clipping: false
    property bool active: false

    readonly property real fraction: Math.max(0, Math.min(1, (root.levelDb + 60) / 60))

    spacing: 4

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 14
        radius: 3
        color: Theme.field
        border.color: Theme.border
        Accessible.role: Accessible.ProgressBar
        Accessible.name: qsTr("Input level %1 dBFS").arg(root.levelDb.toFixed(0))

        // Target zone for the receiver audio: -30 to -10 dBFS.
        Rectangle {
            x: parent.width * (30 / 60)
            width: parent.width * (20 / 60)
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 1
            color: Theme.ok
            opacity: 0.12
        }
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 2
            width: Math.max(0, (parent.width - 4) * root.fraction)
            radius: 2
            visible: root.active
            color: root.clipping || root.levelDb > -3 ? Theme.onAir
                   : root.levelDb > -10 ? Theme.warn : Theme.ok
            Behavior on width { NumberAnimation { duration: 80 } }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Label {
            text: root.active ? qsTr("%1 dBFS").arg(root.levelDb.toFixed(0)) : qsTr("No input")
            color: Theme.textDim
            font.family: Theme.mono
            font.pixelSize: Theme.fontSmall
        }
        Item { Layout.fillWidth: true }
        Label {
            text: root.clipping ? qsTr("CLIPPING - lower the input level")
                  : root.active && root.levelDb < -45 ? qsTr("Very low level")
                  : qsTr("Aim for -30 to -10 dBFS on a burst")
            color: root.clipping ? Theme.onAir : Theme.textFaint
            font.pixelSize: Theme.fontSmall
            font.bold: root.clipping
        }
    }
}
