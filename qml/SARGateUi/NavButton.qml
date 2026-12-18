import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Entry of the left navigation rail.
AbstractButton {
    id: root

    property string caption
    property string detail
    property string badge         // short tag shown on the left (e.g. "AM")
    property bool selected: false
    property bool alert: false          // red badge (e.g. exercise mode, errors)

    implicitHeight: 56
    implicitWidth: 220
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.PageTab
    Accessible.name: root.caption

    background: Rectangle {
        radius: Theme.radius
        color: root.selected ? Theme.surfaceRaised : root.hovered ? Theme.surface : "transparent"
        border.color: root.visualFocus ? Theme.accent : root.selected ? Theme.border : "transparent"

        Rectangle {
            visible: root.selected
            width: 3
            radius: 1.5
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 10
            color: Theme.accent
        }
    }

    contentItem: RowLayout {
        spacing: 10

        Rectangle {
            Layout.leftMargin: 14
            Layout.preferredWidth: 40
            Layout.preferredHeight: 26
            radius: 4
            color: root.alert ? Theme.onAirSoft : Theme.field
            border.color: root.alert ? Theme.onAir : Theme.border
            Label {
                anchors.centerIn: parent
                text: root.badge
                color: root.alert ? Theme.onAir : root.selected ? Theme.accent : Theme.textDim
                font.family: Theme.mono
                font.pixelSize: Theme.fontSmall
                font.bold: true
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                Layout.fillWidth: true
                text: root.caption
                color: root.selected ? Theme.text : Theme.textDim
                font.pixelSize: Theme.fontBody
                font.bold: root.selected
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: root.detail.length > 0
                text: root.detail
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
            }
        }
    }
}
