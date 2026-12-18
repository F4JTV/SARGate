import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// Input level, demodulator activity, decoded beacons and their details.
Item {
    id: page

    property string selectedHex: ""

    Connections {
        target: Decoder
        function onBeaconHeard(hexId, newBeacon) {
            if (page.selectedHex.length === 0)
                page.selectedHex = hexId
        }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        anchors.margins: Theme.compact ? 8 : 20
        contentWidth: availableWidth

        GridLayout {
            width: scroll.availableWidth
            columns: Theme.compact ? 1 : 2
            columnSpacing: Theme.gap
            rowSpacing: Theme.compact ? 8 : Theme.gap

            // ---- Header ----
            ColumnLayout {
                Layout.columnSpan: Theme.compact ? 1 : 2
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: qsTr("406 MHz beacons")
                    color: Theme.text
                    font.pixelSize: Theme.compact ? Theme.fontTitle : Theme.fontTitle + 3
                    font.bold: true
                }
                Label {
                    Layout.fillWidth: true
                    visible: !Theme.compact
                    text: qsTr("First-generation Cospas-Sarsat bursts decoded from the receiver audio: FM Biphase-L and PM ±1.1 rad, NFM or USB audio, all decoders running in parallel.")
                    color: Theme.textDim
                    wrapMode: Text.WordWrap
                }
            }

            // ---- Left column: input and activity ----
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: Theme.compact ? -1 : 400
                Layout.maximumWidth: Theme.compact ? Number.POSITIVE_INFINITY : 400
                Layout.fillWidth: Theme.compact
                spacing: Theme.compact ? 8 : Theme.gap

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Audio input")
                    subtitle: Audio.running ? Audio.formatText : Audio.starting ? qsTr("starting...") : qsTr("stopped")

                    Label {
                        Layout.fillWidth: true
                        text: Audio.deviceNames[Audio.deviceIndex] !== undefined ? Audio.deviceNames[Audio.deviceIndex] : ""
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    LevelMeter {
                        Layout.fillWidth: true
                        levelDb: Audio.levelDb
                        clipping: Audio.clipping
                        active: Audio.running
                    }
                    Label {
                        visible: Audio.lastError.length > 0 && !Audio.running
                        Layout.fillWidth: true
                        text: Audio.lastError
                        color: Theme.onAir
                        wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSmall
                    }
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Decoders")
                    subtitle: Audio.allChains ? qsTr("all running") : qsTr("selection")

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: 12
                        rowSpacing: 4
                        Label { text: qsTr("Chain"); color: Theme.textFaint; font.pixelSize: Theme.fontSmall; Layout.fillWidth: true }
                        Label { text: qsTr("Syncs"); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                        Label { text: qsTr("Frames"); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                        Repeater {
                            model: Audio.chainNames.length * 3
                            delegate: Label {
                                required property int index
                                readonly property int chain: Math.floor(index / 3)
                                readonly property int col: index % 3
                                readonly property bool on: (Audio.chainMask >> chain) & 1
                                Layout.fillWidth: col === 0
                                text: col === 0 ? Audio.chainNames[chain]
                                      : col === 1 ? String(Audio.chainSyncs[chain] !== undefined ? Audio.chainSyncs[chain] : 0)
                                      : String(Decoder.chainFrames[chain] !== undefined ? Decoder.chainFrames[chain] : 0)
                                color: on ? (col === 2 && Decoder.chainFrames[chain] > 0 ? Theme.ok : Theme.text) : Theme.textFaint
                                font.family: col === 0 ? Qt.application.font.family : Theme.mono
                                font.pixelSize: Theme.fontSmall
                                elide: Text.ElideRight
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("A sync is a 24-bit frame header seen on the audio; a frame is a message that passed the BCH checks. %1 candidate(s) rejected so far.").arg(Audio.rejectedFrames)
                        color: Theme.textFaint
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WordWrap
                    }
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Last frame")
                    subtitle: Decoder.lastTime
                    Label {
                        Layout.fillWidth: true
                        text: Decoder.frameCount > 0 ? Decoder.lastSummary : qsTr("Waiting for a 406 MHz burst...")
                        color: Decoder.frameCount > 0 ? Theme.text : Theme.textFaint
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        visible: Decoder.frameCount > 0
                        Layout.fillWidth: true
                        text: Decoder.lastHexId
                        color: Theme.textDim
                        font.family: Theme.mono
                    }
                }
            }

            // ---- Right column: beacons and details ----
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: true
                spacing: Theme.compact ? 8 : Theme.gap

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Beacons heard")
                    subtitle: qsTr("most recent first")

                    Label {
                        visible: Decoder.beacons.count === 0
                        Layout.fillWidth: true
                        text: qsTr("No beacon decoded yet. Check the receiver audio level on a burst, and that the receiver gives a flat (discriminator) NFM output or USB audio.")
                        color: Theme.textFaint
                        wrapMode: Text.WordWrap
                    }
                    // A Column, not the card's layout: Qt 6.4 layouts can crash
                    // when a Repeater creates or moves items inside them.
                    Column {
                        id: beaconColumn
                        Layout.fillWidth: true
                        // Its implicit width follows its own width (children are
                        // width-bound): ignore it, or the layout keeps re-polishing.
                        Layout.preferredWidth: 0
                        spacing: 8
                        Repeater {
                            model: Decoder.beacons
                            delegate: BeaconCard {
                                width: beaconColumn.width
                                selected: hexId === page.selectedHex
                                onClicked: page.selectedHex = hexId
                            }
                        }
                    }
                    RowLayout {
                        visible: Decoder.beacons.count > 0
                        Item { Layout.fillWidth: true }
                        Button {
                            text: qsTr("Clear list")
                            onClicked: {
                                page.selectedHex = ""
                                Decoder.clear()
                            }
                        }
                    }
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Beacon details")
                    BeaconDetails {
                        Layout.fillWidth: true
                        info: {
                            // refresh on every frame and when the display settings change
                            Decoder.frameCount
                            Ui.positionFormat
                            Ui.language
                            return Decoder.beacons.details(page.selectedHex)
                        }
                    }
                }
            }
        }
    }
}
