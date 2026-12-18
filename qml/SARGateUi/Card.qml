import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Titled panel; children go into a vertical layout.
Rectangle {
    id: card

    property string title
    property string subtitle
    default property alias content: body.data

    color: Theme.surface
    border.color: Theme.border
    radius: Theme.radius
    implicitHeight: column.implicitHeight + 2 * Theme.pad
    implicitWidth: column.implicitWidth + 2 * Theme.pad

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.pad
        spacing: 10

        RowLayout {
            visible: card.title.length > 0
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: card.title
                color: Theme.text
                font.pixelSize: Theme.fontBody
                font.bold: true
                font.capitalization: Font.AllUppercase
                font.letterSpacing: 0.8
            }
            Label {
                visible: card.subtitle.length > 0
                text: card.subtitle
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 10
        }
    }
}
