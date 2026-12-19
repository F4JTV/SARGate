import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// APRS output: station, TNC link (external TNC or the integrated modem),
// APRS-IS link, relay rules and sent packets.
Item {
    id: page

    // Gateway.tncMode: 0 off, 1 KISS TCP, 2 AGWPE TCP, 3 integrated modem
    readonly property bool tcpTnc: Gateway.tncMode === 1 || Gateway.tncMode === 2
    property string testResult

    function stateColor(s) {
        return s === 2 ? Theme.ok : s === 3 ? Theme.onAir : s === 1 ? Theme.warn : Theme.textFaint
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

            ColumnLayout {
                Layout.columnSpan: Theme.compact ? 1 : 2
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: qsTr("APRS gateway")
                    color: Theme.text
                    font.pixelSize: Theme.compact ? Theme.fontTitle : Theme.fontTitle + 3
                    font.bold: true
                }
                Label {
                    Layout.fillWidth: true
                    visible: !Theme.compact
                    text: qsTr("Each decoded beacon with an encoded position is sent as an APRS object, on RF through the integrated modem (Dire Wolf built in) or a TNC program (Direwolf, UZ7HO SoundModem...), and/or on APRS-IS.")
                    color: Theme.textDim
                    wrapMode: Text.WordWrap
                }
            }

            // ---- Left column ----
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: Theme.compact ? -1 : 460
                Layout.maximumWidth: Theme.compact ? Number.POSITIVE_INFINITY : 460
                Layout.fillWidth: Theme.compact
                spacing: Theme.compact ? 8 : Theme.gap

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: exCol.implicitHeight + 2 * Theme.pad
                    radius: Theme.radius
                    color: Gateway.exerciseMode ? Theme.accentSoft : Theme.surface
                    border.color: Gateway.exerciseMode ? Theme.accent : Theme.border

                    ColumnLayout {
                        id: exCol
                        anchors.fill: parent
                        anchors.margins: Theme.pad
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("EXERCISE MODE")
                                color: Gateway.exerciseMode ? Theme.accent : Theme.text
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Switch {
                                checked: Gateway.exerciseMode
                                onToggled: Gateway.exerciseMode = checked
                                Accessible.name: qsTr("Exercise mode")
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: Gateway.exerciseMode
                                  ? qsTr("ON: every object comment starts with [EXERCISE]. Turn it off at the end of the exercise.")
                                  : qsTr("Turn it on during exercises (SARGen on 433.025 MHz...): every object comment then starts with [EXERCISE], so nobody takes it for a real distress.")
                            color: Theme.textDim
                            wrapMode: Text.WordWrap
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Station")

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 8

                        FieldLabel { text: qsTr("Callsign") }
                        TextField {
                            Layout.fillWidth: true
                            text: Gateway.callsign
                            placeholderText: qsTr("e.g. F4ABC-10")
                            font.family: Theme.mono
                            font.capitalization: Font.AllUppercase
                            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
                            color: Gateway.callsignValid || text.length === 0 ? Theme.text : Theme.onAir
                            onEditingFinished: Gateway.callsign = text
                            Accessible.name: qsTr("Callsign")
                        }

                        FieldLabel { text: qsTr("Symbol") }
                        ComboBox {
                            Layout.fillWidth: true
                            model: [qsTr("By beacon type (ship, aircraft, person)"), qsTr("Emergency for every beacon")]
                            currentIndex: Gateway.symbolMode
                            onActivated: index => Gateway.symbolMode = index
                        }

                        FieldLabel { text: qsTr("Reminder") }
                        NumberField {
                            value: Gateway.reminderMinutes
                            from: 1; to: 60
                            fieldWidth: 70
                            suffix: qsTr("min between two sends of the same position")
                            accessibleName: qsTr("Reminder interval in minutes")
                            onCommitted: v => Gateway.reminderMinutes = Math.round(v)
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Object name: the MMSI for EPIRB-MMSI beacons, otherwise the 9 characters of the 15 Hex ID that carry the beacon identity (the full Hex ID is in the comment). A beacon is sent at its first frame, again as soon as its position changes, then as a reminder while it keeps transmitting.")
                        color: Theme.textFaint
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WordWrap
                    }
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("TNC (RF)")
                    subtitle: Gateway.tncMode === 0 ? qsTr("off") : Gateway.tncStatus

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 8

                        FieldLabel { text: qsTr("Link") }
                        ComboBox {
                            Layout.fillWidth: true
                            model: [qsTr("Off"), qsTr("KISS TCP"), qsTr("AGWPE TCP"), qsTr("Integrated modem (Dire Wolf)")]
                            currentIndex: Gateway.tncMode
                            onActivated: index => Gateway.tncMode = index
                        }

                        FieldLabel { text: qsTr("Host"); visible: page.tcpTnc }
                        TextField {
                            visible: page.tcpTnc
                            Layout.fillWidth: true
                            text: Gateway.tncMode === 2 ? Gateway.agwHost : Gateway.kissHost
                            font.family: Theme.mono
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly
                            onEditingFinished: Gateway.tncMode === 2 ? Gateway.agwHost = text : Gateway.kissHost = text
                        }

                        FieldLabel { text: qsTr("TCP port"); visible: page.tcpTnc }
                        NumberField {
                            visible: page.tcpTnc
                            value: Gateway.tncMode === 2 ? Gateway.agwPort : Gateway.kissPort
                            from: 1; to: 65535
                            fieldWidth: 90
                            suffix: Gateway.tncMode === 2 ? qsTr("Direwolf default: 8000") : qsTr("Direwolf default: 8001")
                            onCommitted: v => Gateway.tncMode === 2 ? Gateway.agwPort = Math.round(v) : Gateway.kissPort = Math.round(v)
                        }

                        FieldLabel { text: Gateway.tncMode === 2 ? qsTr("Radio port") : qsTr("KISS channel"); visible: page.tcpTnc }
                        NumberField {
                            visible: page.tcpTnc
                            value: Gateway.tncMode === 2 ? Gateway.agwRadioPort : Gateway.kissChannel
                            from: 0; to: Gateway.tncMode === 2 ? 255 : 15
                            fieldWidth: 70
                            suffix: qsTr("0 = first radio channel")
                            onCommitted: v => Gateway.tncMode === 2 ? Gateway.agwRadioPort = Math.round(v) : Gateway.kissChannel = Math.round(v)
                        }

                        FieldLabel { text: qsTr("Path"); visible: Gateway.tncMode !== 0 }
                        TextField {
                            visible: Gateway.tncMode !== 0
                            Layout.fillWidth: true
                            text: Gateway.rfPath
                            placeholderText: qsTr("empty = direct")
                            font.family: Theme.mono
                            font.capitalization: Font.AllUppercase
                            inputMethodHints: Qt.ImhUppercaseOnly | Qt.ImhNoPredictiveText
                            color: Gateway.rfPathValid ? Theme.text : Theme.onAir
                            onEditingFinished: Gateway.rfPath = text
                        }
                    }
                    RowLayout {
                        visible: Gateway.tncMode !== 0
                        Layout.fillWidth: true
                        Rectangle {
                            Layout.preferredWidth: 10
                            Layout.preferredHeight: 10
                            radius: 5
                            color: page.stateColor(Gateway.tncState)
                        }
                        Label {
                            Layout.fillWidth: true
                            text: Gateway.tncStatus
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.WordWrap
                        }
                        Button {
                            text: Gateway.tncMode === 3 ? qsTr("Restart") : qsTr("Reconnect")
                            onClicked: Gateway.reconnect()
                        }
                    }
                    RowLayout {
                        visible: Gateway.tncMode !== 0
                        Layout.fillWidth: true
                        Button {
                            text: qsTr("Test transmission")
                            enabled: Gateway.callsignValid
                            onClicked: page.testResult = Gateway.sendTestPacket()
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Sends an APRS status packet (\">SARGate ... test\") on the air, to check the audio level and the PTT")
                        }
                        Label {
                            Layout.fillWidth: true
                            text: Gateway.callsignValid ? page.testResult : qsTr("Set a valid callsign first")
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                        }
                    }
                }

                ModemCard {
                    Layout.fillWidth: true
                    visible: Gateway.tncMode === 3
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("APRS-IS")
                    subtitle: Gateway.aprsIsEnabled ? Gateway.aprsIsStatus : qsTr("off")

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Send the objects to APRS-IS")
                            color: Theme.text
                        }
                        Switch {
                            checked: Gateway.aprsIsEnabled
                            onToggled: Gateway.aprsIsEnabled = checked
                            Accessible.name: qsTr("Send the objects to APRS-IS")
                        }
                    }
                    GridLayout {
                        visible: Gateway.aprsIsEnabled
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 8

                        FieldLabel { text: qsTr("Server") }
                        TextField {
                            Layout.fillWidth: true
                            text: Gateway.aprsIsServer
                            font.family: Theme.mono
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly
                            onEditingFinished: Gateway.aprsIsServer = text
                        }
                        FieldLabel { text: qsTr("Port") }
                        NumberField {
                            value: Gateway.aprsIsPort
                            from: 1; to: 65535
                            fieldWidth: 90
                            suffix: qsTr("14580 (user-defined filter port)")
                            onCommitted: v => Gateway.aprsIsPort = Math.round(v)
                        }
                        FieldLabel { text: qsTr("Passcode") }
                        RowLayout {
                            Layout.fillWidth: true
                            CheckBox {
                                text: qsTr("From the callsign")
                                checked: Gateway.passcodeAuto
                                onToggled: Gateway.passcodeAuto = checked
                            }
                            NumberField {
                                visible: !Gateway.passcodeAuto
                                value: Gateway.passcode
                                from: -1; to: 32767
                                fieldWidth: 80
                                accessibleName: qsTr("APRS-IS passcode")
                                onCommitted: v => Gateway.passcode = Math.round(v)
                            }
                            Label {
                                visible: Gateway.passcodeAuto
                                text: Gateway.effectivePasscode >= 0 ? String(Gateway.effectivePasscode) : qsTr("set a callsign")
                                color: Theme.textDim
                                font.family: Theme.mono
                            }
                        }
                    }
                    RowLayout {
                        visible: Gateway.aprsIsEnabled
                        Layout.fillWidth: true
                        Rectangle {
                            Layout.preferredWidth: 10
                            Layout.preferredHeight: 10
                            radius: 5
                            color: page.stateColor(Gateway.aprsIsState)
                        }
                        Label {
                            Layout.fillWidth: true
                            text: Gateway.callsignValid ? Gateway.aprsIsStatus : qsTr("A valid callsign is needed to log in")
                            color: Gateway.callsignValid ? Theme.textDim : Theme.onAir
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // ---- Right column ----
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: true
                spacing: Theme.compact ? 8 : Theme.gap

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Relay rules")
                    Label {
                        Layout.fillWidth: true
                        text: "•  " + qsTr("Self-test frames are never relayed.") + "\n"
                              + "•  " + qsTr("Test protocols are relayed with [TEST] in the comment.") + "\n"
                              + "•  " + qsTr("Ship security alerts (SSAS) are never relayed: they are covert by design.") + "\n"
                              + "•  " + qsTr("Beacons without an encoded position are listed but not relayed (no Doppler location from audio).") + "\n"
                              + "•  " + qsTr("A frame that needed BCH corrections is held until an identical frame confirms it.") + "\n"
                              + "•  " + qsTr("Objects use destination %1 and are timestamped in UTC.").arg(Gateway.destination)
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        lineHeight: 1.25
                        wrapMode: Text.WordWrap
                    }
                }

                Card {
                    Layout.fillWidth: true
                    title: qsTr("Sent packets")
                    subtitle: qsTr("%n object(s)", "", Gateway.sentCount)

                    Label {
                        visible: Gateway.packets.length === 0
                        Layout.fillWidth: true
                        text: Gateway.anyOutput ? qsTr("Nothing sent yet.") : qsTr("Enable a TNC link or APRS-IS to relay the beacons.")
                        color: Theme.textFaint
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        visible: Gateway.packets.length > 0
                        Layout.fillWidth: true
                        text: Gateway.packets.join("\n")
                        color: Theme.text
                        font.family: Theme.mono
                        font.pixelSize: Theme.fontSmall
                        lineHeight: 1.2
                        wrapMode: Text.WrapAnywhere
                    }
                    RowLayout {
                        visible: Gateway.packets.length > 0
                        Item { Layout.fillWidth: true }
                        Button {
                            text: qsTr("Clear")
                            onClicked: Gateway.clearPackets()
                        }
                    }
                }
            }
        }
    }
}
