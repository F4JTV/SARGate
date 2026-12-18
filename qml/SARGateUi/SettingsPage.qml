import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// Audio input, demodulators, appearance and about.
Item {
    id: page

    ScrollView {
        id: scroll
        anchors.fill: parent
        anchors.margins: Theme.compact ? 8 : 20
        contentWidth: availableWidth

        ColumnLayout {
            width: Math.min(scroll.availableWidth, 900)
            spacing: Theme.gap

            Label {
                text: qsTr("Audio & settings")
                color: Theme.text
                font.pixelSize: Theme.fontTitle + 3
                font.bold: true
            }

            Card {
                Layout.fillWidth: true
                title: qsTr("Audio input")
                subtitle: Audio.running ? Audio.formatText : ""

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 14
                    rowSpacing: 8

                    FieldLabel { text: qsTr("Device") }
                    RowLayout {
                        Layout.fillWidth: true
                        ComboBox {
                            Layout.fillWidth: true
                            model: Audio.deviceNames
                            currentIndex: Audio.deviceIndex
                            onActivated: index => Audio.deviceIndex = index
                            Accessible.name: qsTr("Audio input device")
                        }
                        Button {
                            text: qsTr("Refresh")
                            onClicked: Audio.refreshDevices()
                        }
                    }

                    FieldLabel { text: qsTr("Channel") }
                    ComboBox {
                        Layout.preferredWidth: 260
                        model: [qsTr("Mix of left and right"), qsTr("Left only"), qsTr("Right only")]
                        currentIndex: Audio.channelMode
                        onActivated: index => Audio.channelMode = index
                    }

                    FieldLabel { text: qsTr("At start-up") }
                    CheckBox {
                        text: qsTr("Start decoding when SARGate opens")
                        checked: Audio.autoStart
                        onToggled: Audio.autoStart = checked
                    }
                }

                LevelMeter {
                    Layout.fillWidth: true
                    levelDb: Audio.levelDb
                    clipping: Audio.clipping
                    active: Audio.running
                }

                RowLayout {
                    Layout.fillWidth: true
                    Button {
                        text: Audio.running || Audio.starting ? qsTr("Stop decoding") : qsTr("Start decoding")
                        onClicked: Audio.running || Audio.starting ? Audio.stop() : Audio.start()
                    }
                    Label {
                        Layout.fillWidth: true
                        text: Audio.lastError.length > 0 && !Audio.running ? Audio.lastError
                              : Audio.running ? qsTr("Decoding") : qsTr("Stopped")
                        color: Audio.lastError.length > 0 && !Audio.running ? Theme.onAir : Theme.textDim
                        wrapMode: Text.WordWrap
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: Qt.platform.os === "windows"
                          ? qsTr("Windows: a sound card input or a virtual audio cable (VB-CABLE...) from the SDR program. Set the cable to 48 kHz if you can.")
                          : Qt.platform.os === "android"
                          ? qsTr("Android: a USB sound card through an OTG adapter, or the microphone input. Keep SARGate in the foreground while decoding.")
                          : qsTr("Linux: any PulseAudio / PipeWire source. Qt does not list monitor sources: for a virtual cable, give the SDR program a null sink and add a remapped source on its monitor (see the README).")
                    color: Theme.textFaint
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }
            }

            Card {
                Layout.fillWidth: true
                title: qsTr("Demodulation")

                CheckBox {
                    text: qsTr("Run every decoder in parallel (recommended)")
                    checked: Audio.allChains
                    onToggled: Audio.allChains = checked
                }
                Repeater {
                    model: Audio.chainNames
                    delegate: CheckBox {
                        required property int index
                        required property string modelData
                        Layout.leftMargin: 28
                        enabled: !Audio.allChains
                        text: modelData
                        checked: Audio.allChains || Audio.chainOn(index)
                        onToggled: Audio.setChainOn(index, checked)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("FM Biphase-L: exercise signal carried on frequency (SARGen FM mode, dec406-style decoders), NFM receiver.\nPM ±1.1 rad, NFM audio: real beacons and SARGen PM mode, NFM receiver; use the flat discriminator output if the radio has one, the 300 Hz high-pass and de-emphasis of a speaker output degrade it.\nPM ±1.1 rad, USB audio: receiver in USB, carrier tone between about 1.4 and 2.2 kHz.")
                    color: Theme.textFaint
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }
            }

            Card {
                Layout.fillWidth: true
                title: qsTr("Appearance")

                GridLayout {
                    columns: 2
                    columnSpacing: 14
                    rowSpacing: 8

                    FieldLabel { text: qsTr("Theme") }
                    ComboBox {
                        Layout.preferredWidth: 220
                        model: Ui.systemThemeSupported ? [qsTr("Dark"), qsTr("Light"), qsTr("Follow the system")]
                                                       : [qsTr("Dark"), qsTr("Light")]
                        currentIndex: Ui.themeMode
                        onActivated: index => Ui.themeMode = index
                    }

                    FieldLabel { text: qsTr("Language") }
                    ComboBox {
                        Layout.preferredWidth: 220
                        model: [qsTr("System language"), "English", "Français"]
                        currentIndex: Ui.language
                        onActivated: index => Ui.language = index
                    }

                    FieldLabel { text: qsTr("Position format") }
                    ComboBox {
                        Layout.preferredWidth: 320
                        model: [qsTr("Degrees, minutes, seconds (DMS)"), qsTr("Degrees and decimal minutes (DM)"),
                                qsTr("Decimal degrees (DD)"), qsTr("UTM (WGS84)"), qsTr("MGRS (WGS84)")]
                        currentIndex: Ui.positionFormat
                        onActivated: index => Ui.positionFormat = index
                        Accessible.name: qsTr("Position format")
                    }

                    Item { Layout.preferredWidth: 1; Layout.preferredHeight: 1 }
                    Label {
                        Layout.fillWidth: true
                        text: {
                            Ui.positionFormat
                            Ui.language
                            return qsTr("Example: %1").arg(Ui.formatPosition(43.753333333, 7.425555556))
                        }
                        color: Theme.textDim
                        font.family: Theme.mono
                        font.pixelSize: Theme.fontSmall
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Applies to the beacon list, the details and the activity log. APRS objects always use the APRS format (degrees and minutes to 0.01'). Above 84°N and below 80°S, UTM and MGRS fall back to DMS.")
                    color: Theme.textFaint
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }
                CheckBox {
                    visible: Ui.android
                    text: qsTr("Keep the screen on while decoding")
                    checked: Ui.keepScreenOn
                    onToggled: Ui.keepScreenOn = checked
                }
            }

            Card {
                Layout.fillWidth: true
                title: qsTr("About")

                Label {
                    Layout.fillWidth: true
                    text: qsTr("SARGate %1 - GPL-3.0-or-later. Decoder for first-generation Cospas-Sarsat 406 MHz beacons (C/S T.001) with an APRS gateway. Second-generation beacons (T.018, spread spectrum) are not decoded.").arg(Qt.application.version)
                    color: Theme.textDim
                    wrapMode: Text.WordWrap
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Decoding a beacon does not replace the Cospas-Sarsat alert chain: report any real distress beacon to the rescue coordination centre.")
                    color: Theme.textDim
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
