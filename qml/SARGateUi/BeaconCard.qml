import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One beacon of the list (delegate of Decoder.beacons).
AbstractButton {
    id: root

    required property string hexId
    required property string kindTag
    required property string identification
    required property string country
    required property string countryIso
    required property string positionText
    required property bool hasPosition
    required property string lastSeen
    required property int frameCount
    required property bool selfTest
    required property bool testProtocol
    required property int corrected
    required property int relayState
    required property string relayText
    required property bool confirmed

    property bool selected: false

    readonly property color relayColor: root.relayState === 1 ? Theme.ok
                                        : root.relayState === 2 ? Theme.warn
                                        : root.relayState === 5 ? Theme.onAir : Theme.textFaint

    implicitHeight: content.implicitHeight + 24
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.ListItem
    Accessible.name: root.kindTag + " " + root.identification

    background: Rectangle {
        radius: Theme.radius
        color: root.selected ? Theme.surfaceRaised : root.hovered ? Theme.surface : Theme.field
        border.color: root.visualFocus || root.selected ? Theme.accent : Theme.border
    }

    contentItem: Item {
        implicitHeight: content.implicitHeight
        GridLayout {
            id: content
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            columns: 2
            columnSpacing: 12
            rowSpacing: 4

            Rectangle {
                Layout.rowSpan: 3
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 58
                Layout.preferredHeight: 26
                radius: 4
                color: root.testProtocol || root.selfTest ? Theme.surfaceRaised : Theme.onAirSoft
                border.color: root.testProtocol || root.selfTest ? Theme.border : Theme.onAir
                Label {
                    anchors.centerIn: parent
                    text: root.kindTag
                    color: root.testProtocol || root.selfTest ? Theme.textDim : Theme.onAir
                    font.family: Theme.mono
                    font.pixelSize: Theme.fontSmall
                    font.bold: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: root.identification
                    color: Theme.text
                    font.pixelSize: Theme.fontBody
                    font.bold: true
                    elide: Text.ElideRight
                }
                Tag {
                    visible: root.selfTest
                    text: qsTr("SELF-TEST")
                }
                Tag {
                    visible: root.testProtocol
                    text: qsTr("TEST")
                }
                Tag {
                    visible: root.corrected > 0
                    text: qsTr("BCH %1").arg(root.corrected)
                }
            }

            Label {
                Layout.fillWidth: true
                text: root.positionText
                color: root.hasPosition ? Theme.accent : Theme.textFaint
                font.family: Theme.mono
                font.pixelSize: Theme.fontBody
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("%1  ·  %2  ·  last %3  ·  %n frame(s)", "", root.frameCount)
                      .arg(root.hexId).arg(root.countryIso.length > 0 ? root.countryIso : root.country).arg(root.lastSeen)
                color: Theme.textDim
                font.family: Theme.mono
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }

            Item { Layout.preferredWidth: 1; Layout.preferredHeight: 1 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Rectangle {
                    Layout.preferredWidth: 8
                    Layout.preferredHeight: 8
                    radius: 4
                    color: root.relayColor
                }
                // Single line on purpose: a card height that does not depend
                // on its width keeps the beacon list layout stable.
                Label {
                    Layout.fillWidth: true
                    text: root.relayText
                    color: root.relayState === 5 ? Theme.onAir : Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    ToolTip.visible: truncated && root.hovered
                    ToolTip.text: root.relayText
                }
            }
        }
    }
}
