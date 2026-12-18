import QtQuick
import QtQuick.Controls

// Small upper-case tag (SELF-TEST, TEST, BCH 1).
Rectangle {
    id: root

    property alias text: label.text

    implicitHeight: 18
    implicitWidth: label.implicitWidth + 10
    radius: 3
    color: Theme.surfaceRaised
    border.color: Theme.border

    Label {
        id: label
        anchors.centerIn: parent
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall - 1
        font.bold: true
    }
}
