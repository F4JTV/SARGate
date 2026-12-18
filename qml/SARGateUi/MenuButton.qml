import QtQuick
import QtQuick.Controls

// Three-bar menu button drawn with rectangles: the "☰" glyph is missing
// from the default fonts on Android and some Windows setups.
AbstractButton {
    id: root

    implicitWidth: 44
    implicitHeight: 44
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Menu")

    background: Rectangle {
        radius: Theme.radius
        color: root.pressed ? Theme.surfaceRaised : root.hovered ? Theme.surface : Theme.background
        border.color: root.visualFocus ? Theme.accent : Theme.background
    }

    contentItem: Item {
        Column {
            anchors.centerIn: parent
            spacing: 4

            Repeater {
                model: 3
                delegate: Rectangle {
                    width: 20
                    height: 2.5
                    radius: 1.25
                    color: Theme.text
                }
            }
        }
    }
}
