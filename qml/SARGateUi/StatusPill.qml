import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Small status chip: coloured dot + caption. status: 0 off, 1 busy, 2 ok, 3 error.
AbstractButton {
    id: root

    property int status: 0
    property string caption
    property string detail

    readonly property color tint: root.status === 2 ? Theme.ok
                                  : root.status === 3 ? Theme.onAir
                                  : root.status === 1 ? Theme.warn : Theme.textFaint

    implicitHeight: 30
    implicitWidth: row.implicitWidth + 20
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Button
    Accessible.name: root.caption + " " + root.detail
    ToolTip.visible: hovered && root.detail.length > 0
    ToolTip.text: root.detail

    background: Rectangle {
        radius: height / 2
        color: root.hovered ? Theme.surfaceRaised : Theme.surface
        border.color: root.visualFocus ? Theme.accent : Theme.border
    }

    contentItem: Item {
        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: 7
            Rectangle {
                Layout.preferredWidth: 9
                Layout.preferredHeight: 9
                radius: 4.5
                color: root.tint
            }
            Label {
                text: root.caption
                color: Theme.text
                font.pixelSize: Theme.fontSmall
                font.bold: true
            }
        }
    }
}
