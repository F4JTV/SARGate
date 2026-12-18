import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// Decoded frames, APRS sends and link events.
Item {
    id: page

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.compact ? 8 : 20
        spacing: Theme.gap

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Activity log")
                color: Theme.text
                font.pixelSize: Theme.fontTitle + 3
                font.bold: true
            }
            Button {
                text: qsTr("Clear")
                enabled: Log.entries.length > 0
                onClicked: Log.clear()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.surface
            border.color: Theme.border
            radius: Theme.radius

            ListView {
                id: list
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                model: Log.entries
                ScrollBar.vertical: ScrollBar {}
                onCountChanged: positionViewAtEnd()

                delegate: Label {
                    required property string modelData
                    width: ListView.view.width
                    text: modelData
                    color: modelData.indexOf("ERROR") >= 0 ? Theme.onAir
                           : modelData.indexOf("WARNING") >= 0 ? Theme.warn : Theme.text
                    font.family: Theme.mono
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WrapAnywhere
                    topPadding: 2
                    bottomPadding: 2
                }

                Label {
                    anchors.centerIn: parent
                    visible: list.count === 0
                    text: qsTr("Nothing yet")
                    color: Theme.textFaint
                }
            }
        }
    }
}
