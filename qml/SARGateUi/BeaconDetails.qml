import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Detail of the selected beacon: summary, raw message and every field.
ColumnLayout {
    id: root

    property var info: ({})
    readonly property bool valid: root.info !== undefined && root.info.hexId !== undefined

    spacing: 10

    function groupColor(g) {
        switch (g) {
        case "sync": return Theme.groupSync
        case "pdf1": return Theme.groupData
        case "pdf2": return Theme.groupData2
        case "bch1":
        case "bch2": return Theme.groupParity
        default: return Theme.textFaint
        }
    }

    Label {
        visible: !root.valid
        Layout.fillWidth: true
        text: qsTr("Select a beacon to see the full decode.")
        color: Theme.textFaint
        wrapMode: Text.WordWrap
    }

    GridLayout {
        visible: root.valid
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 14
        rowSpacing: 6

        FieldLabel { text: qsTr("Type") }
        Label {
            Layout.fillWidth: true
            text: root.valid ? root.info.kindName + "  -  " + root.info.protocol : ""
            color: Theme.text
            wrapMode: Text.WordWrap
        }
        FieldLabel { text: qsTr("Identification") }
        Label {
            Layout.fillWidth: true
            text: root.valid ? root.info.identification : ""
            color: Theme.text
            font.bold: true
            wrapMode: Text.WordWrap
        }
        FieldLabel { text: qsTr("Country") }
        Label {
            Layout.fillWidth: true
            text: root.valid ? root.info.country + (root.info.countryIso.length > 0 ? " (" + root.info.countryIso + ")" : "") : ""
            color: Theme.text
        }
        FieldLabel { text: qsTr("Position") }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                Layout.fillWidth: true
                text: root.valid ? root.info.positionText : ""
                color: root.valid && root.info.hasPosition ? Theme.accent : Theme.textFaint
                font.family: Theme.mono
                font.bold: true
                wrapMode: Text.WordWrap
            }
            Label {
                visible: root.valid && root.info.hasPosition
                Layout.fillWidth: true
                text: root.valid ? qsTr("Beacon resolution %1%2")
                                   .arg(root.info.positionResolution)
                                   .arg(root.info.positionSource === 1 ? qsTr("  ·  internal GNSS")
                                        : root.info.positionSource === 0 ? qsTr("  ·  external GNSS") : "")
                                 : ""
                color: Theme.textDim
                font.family: Theme.mono
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.WordWrap
            }
        }
        FieldLabel { text: qsTr("121.5 MHz homing") }
        Label {
            text: !root.valid ? "" : root.info.homing === 1 ? qsTr("Yes") : root.info.homing === 0 ? qsTr("No")
                  : root.info.homing === 2 ? qsTr("9 GHz SART") : root.info.homing === 3 ? qsTr("Other") : qsTr("Unknown")
            color: Theme.text
        }
        FieldLabel { text: qsTr("15 Hex ID") }
        TextField {
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: root.valid ? root.info.hexId : ""
            font.family: Theme.mono
        }
        FieldLabel { text: root.valid && root.info.longMessage ? qsTr("Message (30 hex)") : qsTr("Message (22 hex)") }
        TextField {
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: root.valid ? root.info.hexMessage : ""
            font.family: Theme.mono
        }
        FieldLabel { text: qsTr("Reception") }
        Label {
            Layout.fillWidth: true
            text: root.valid ? qsTr("%1  ·  BCH-1 %2, BCH-2 %3 bit(s) corrected  ·  eye %4 dB%5")
                               .arg(root.info.chain).arg(root.info.bch1).arg(root.info.bch2)
                               .arg(Number(root.info.quality).toFixed(1))
                               .arg(root.info.inverted ? qsTr("  ·  inverted audio") : "")
                             : ""
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.WordWrap
        }
        FieldLabel { text: qsTr("Seen") }
        Label {
            Layout.fillWidth: true
            text: root.valid ? qsTr("first %1  ·  last %2  ·  %n frame(s)", "", root.info.frameCount)
                               .arg(root.info.firstSeen).arg(root.info.lastSeen) : ""
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        FieldLabel { text: qsTr("APRS") }
        Label {
            Layout.fillWidth: true
            text: root.valid ? (root.info.objectName.length > 0 ? qsTr("Object %1  ·  ").arg(root.info.objectName) : "")
                               + root.info.relayText : ""
            color: root.valid && root.info.relayState === 5 ? Theme.onAir : Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.WordWrap
        }
    }

    Rectangle {
        visible: root.valid
        Layout.fillWidth: true
        Layout.topMargin: 4
        implicitHeight: 1
        color: Theme.border
    }

    // A Column, not this layout: the fields are rebuilt at every frame and
    // Qt 6.4 layouts can crash when a Repeater recreates items inside them.
    // Rows are single-line so the column height does not depend on its width.
    Column {
        id: fieldColumn
        visible: root.valid
        Layout.fillWidth: true
        // Its implicit width follows its own width (children are
        // width-bound): ignore it, or the layout keeps re-polishing.
        Layout.preferredWidth: 0
        spacing: 3

        Repeater {
            model: root.valid ? root.info.fields : []
            delegate: Item {
                id: fieldRow
                required property var modelData
                width: fieldColumn.width
                height: Math.max(bitsLabel.implicitHeight, nameLabel.implicitHeight, valueLabel.implicitHeight)

                readonly property int nameWidth: Theme.compact ? 150 : 220

                Rectangle {
                    width: 4
                    height: parent.height
                    radius: 2
                    color: root.groupColor(fieldRow.modelData.group)
                }
                Label {
                    id: bitsLabel
                    x: 14
                    width: 62
                    text: fieldRow.modelData.bits
                    color: Theme.textFaint
                    font.family: Theme.mono
                    font.pixelSize: Theme.fontSmall
                }
                Label {
                    id: nameLabel
                    x: 84
                    width: fieldRow.nameWidth
                    text: fieldRow.modelData.name
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                }
                Label {
                    id: valueLabel
                    x: 84 + fieldRow.nameWidth + 10
                    width: Math.max(40, fieldRow.width - x)
                    text: fieldRow.modelData.value
                    color: Theme.text
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                }
            }
        }
    }
}
