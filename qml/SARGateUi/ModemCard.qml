import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SARGate.Backend

// Settings and state of the integrated modem: Dire Wolf compiled into
// SARGate, the alternative to an external TNC program.
Card {
    id: card

    readonly property bool android: Qt.platform.os === "android"
    property bool showConfig: false

    title: qsTr("Integrated modem")
    subtitle: qsTr("Dire Wolf %1, built in").arg(Modem.direwolfVersion)

    function indexIn(list, value) {
        for (let i = 0; i < list.length; ++i) {
            if (list[i].value === value)
                return i
        }
        return -1
    }
    function refreshConfigText() {
        if (card.showConfig)
            configLabel.text = Modem.configText()
    }

    Connections {
        target: Modem
        function onSettingsChanged() { card.refreshConfigText() }
    }
    Connections {
        target: Gateway
        function onSettingsChanged() { card.refreshConfigText() }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 14
        rowSpacing: 8

        FieldLabel { text: qsTr("Configuration") }
        ComboBox {
            Layout.fillWidth: true
            model: [qsTr("From these settings"), qsTr("My own direwolf.conf")]
            currentIndex: Modem.ownConfig ? 1 : 0
            onActivated: index => Modem.ownConfig = index === 1
        }

        // ---- Generated direwolf.conf ----
        FieldLabel { text: qsTr("Transmit audio"); visible: !Modem.ownConfig }
        ComboBox {
            visible: !Modem.ownConfig
            Layout.fillWidth: true
            model: Modem.outputDevices
            textRole: "label"
            currentIndex: card.indexIn(Modem.outputDevices, Modem.audioOut)
            onActivated: index => Modem.audioOut = Modem.outputDevices[index].value
            Accessible.name: qsTr("Transmit audio device")
        }

        FieldLabel { text: qsTr("Receive"); visible: !Modem.ownConfig }
        RowLayout {
            visible: !Modem.ownConfig
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Listen to the radio")
                color: Theme.text
                elide: Text.ElideRight
            }
            Switch {
                checked: Modem.listen
                onToggled: Modem.listen = checked
                Accessible.name: qsTr("Listen to the radio")
            }
        }

        FieldLabel { text: qsTr("Receive audio"); visible: !Modem.ownConfig && Modem.listen }
        ComboBox {
            visible: !Modem.ownConfig && Modem.listen
            Layout.fillWidth: true
            model: Modem.inputDevices
            textRole: "label"
            currentIndex: card.indexIn(Modem.inputDevices, Modem.audioIn)
            onActivated: index => Modem.audioIn = Modem.inputDevices[index].value
            Accessible.name: qsTr("Receive audio device")
        }

        FieldLabel { text: qsTr("Sample rate"); visible: !Modem.ownConfig }
        ComboBox {
            visible: !Modem.ownConfig
            Layout.fillWidth: true
            model: ["44100 Hz", "48000 Hz"]
            currentIndex: Modem.sampleRate === 44100 ? 0 : 1
            onActivated: index => Modem.sampleRate = index === 0 ? 44100 : 48000
        }

        FieldLabel { text: qsTr("Speed"); visible: !Modem.ownConfig }
        ComboBox {
            visible: !Modem.ownConfig
            Layout.fillWidth: true
            model: [qsTr("1200 baud (VHF APRS)"), qsTr("300 baud (HF APRS)")]
            currentIndex: Modem.baud === 300 ? 1 : 0
            onActivated: index => Modem.baud = index === 1 ? 300 : 1200
        }

        FieldLabel { text: qsTr("PTT"); visible: !Modem.ownConfig }
        ComboBox {
            visible: !Modem.ownConfig
            Layout.fillWidth: true
            model: [qsTr("VOX (no PTT line)"), qsTr("Serial port, RTS"), qsTr("Serial port, DTR"),
                    qsTr("CM108 GPIO (USB sound card)")]
            currentIndex: Modem.pttMethod
            onActivated: index => Modem.pttMethod = index
        }

        FieldLabel {
            text: qsTr("Serial port")
            visible: !Modem.ownConfig && !card.android && (Modem.pttMethod === 1 || Modem.pttMethod === 2)
        }
        TextField {
            visible: !Modem.ownConfig && !card.android && (Modem.pttMethod === 1 || Modem.pttMethod === 2)
            Layout.fillWidth: true
            text: Modem.pttDevice
            placeholderText: Modem.defaultSerialPort
            font.family: Theme.mono
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onEditingFinished: Modem.pttDevice = text
            Accessible.name: qsTr("Serial port")
        }

        FieldLabel { text: qsTr("GPIO"); visible: !Modem.ownConfig && Modem.pttMethod === 3 }
        NumberField {
            visible: !Modem.ownConfig && Modem.pttMethod === 3
            value: Modem.cm108Gpio
            from: 1; to: 8
            fieldWidth: 60
            suffix: qsTr("3 on most interfaces")
            accessibleName: qsTr("CM108 GPIO pin")
            onCommitted: v => Modem.cm108Gpio = Math.round(v)
        }

        FieldLabel { text: qsTr("HID device"); visible: !Modem.ownConfig && !card.android && Modem.pttMethod === 3 }
        TextField {
            visible: !Modem.ownConfig && !card.android && Modem.pttMethod === 3
            Layout.fillWidth: true
            text: Modem.hidDevice
            placeholderText: qsTr("found automatically")
            font.family: Theme.mono
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onEditingFinished: Modem.hidDevice = text
            Accessible.name: qsTr("CM108 HID device")
        }

        FieldLabel { text: qsTr("TX delay"); visible: !Modem.ownConfig }
        NumberField {
            visible: !Modem.ownConfig
            value: Modem.txDelay
            from: 0; to: 2550
            fieldWidth: 70
            suffix: qsTr("ms of flags before the data")
            accessibleName: qsTr("TX delay in milliseconds")
            onCommitted: v => Modem.txDelay = Math.round(v / 10) * 10
        }

        FieldLabel { text: qsTr("TX tail"); visible: !Modem.ownConfig }
        NumberField {
            visible: !Modem.ownConfig
            value: Modem.txTail
            from: 0; to: 2550
            fieldWidth: 70
            suffix: qsTr("ms of flags after the data")
            accessibleName: qsTr("TX tail in milliseconds")
            onCommitted: v => Modem.txTail = Math.round(v / 10) * 10
        }

        // ---- Operator's own direwolf.conf ----
        FieldLabel { text: qsTr("File"); visible: Modem.ownConfig }
        TextField {
            visible: Modem.ownConfig
            Layout.fillWidth: true
            text: Modem.ownConfigFile
            placeholderText: card.android ? "" : qsTr("full path of direwolf.conf")
            font.family: Theme.mono
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onEditingFinished: Modem.ownConfigFile = text
            Accessible.name: qsTr("Dire Wolf configuration file")
        }
        FieldLabel { text: qsTr("Radio channel"); visible: Modem.ownConfig }
        NumberField {
            visible: Modem.ownConfig
            value: Modem.ownChannel
            from: 0; to: 15
            fieldWidth: 60
            suffix: qsTr("CHANNEL the objects are sent on")
            accessibleName: qsTr("Dire Wolf channel")
            onCommitted: v => Modem.ownChannel = Math.round(v)
        }
    }

    Label {
        Layout.fillWidth: true
        visible: !Modem.ownConfig
        text: Modem.listen
              ? qsTr("The modem hears the channel and waits for it to be clear before transmitting, as Dire Wolf does on its own.")
              : qsTr("Transmit only: the modem does not listen, its input is silence. Use it when the 406 MHz receiver takes the sound card input (a phone, or one sound card for both).")
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.fillWidth: true
        visible: !Modem.ownConfig && card.android && Modem.pttMethod !== 0
        text: (Modem.pttMethod === 3
               ? qsTr("PTT through the first CM108 USB sound card found.")
               : qsTr("PTT through the first USB serial adapter found (CDC, FTDI, CP210x, CH34x, PL2303)."))
              + " " + qsTr("Android asks for permission the first time.") + "\n"
              + qsTr("USB devices: %1").arg(Modem.usbDevices.length > 0 ? Modem.usbDevices.replace(/\n/g, ", ") : qsTr("none"))
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WordWrap
    }

    // The state itself is on the TNC card above; here what the radio does.
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Rectangle {
            implicitWidth: pttLabel.implicitWidth + 12
            implicitHeight: 20
            radius: 3
            color: Modem.ptt ? Theme.onAir : Theme.surfaceRaised
            border.color: Modem.ptt ? Theme.onAir : Theme.border
            Label {
                id: pttLabel
                anchors.centerIn: parent
                text: qsTr("PTT")
                color: Modem.ptt ? "white" : Theme.textFaint
                font.pixelSize: Theme.fontSmall - 1
                font.bold: true
            }
        }
        Rectangle {
            visible: Modem.listen || Modem.ownConfig
            implicitWidth: dcdLabel.implicitWidth + 12
            implicitHeight: 20
            radius: 3
            color: Modem.dcd ? Theme.warn : Theme.surfaceRaised
            border.color: Modem.dcd ? Theme.warn : Theme.border
            Label {
                id: dcdLabel
                anchors.centerIn: parent
                text: qsTr("DCD")
                color: Modem.dcd ? "white" : Theme.textFaint
                font.pixelSize: Theme.fontSmall - 1
                font.bold: true
            }
        }
        Label {
            Layout.fillWidth: true
            text: (Modem.listen || Modem.ownConfig)
                  ? qsTr("%n frame(s) sent", "", Modem.sentCount) + " · " + qsTr("%n heard", "", Modem.heardCount)
                  : qsTr("%n frame(s) sent", "", Modem.sentCount)
            color: Theme.textFaint
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Button {
            visible: !card.android && !Modem.ownConfig
            text: qsTr("Sound cards")
            onClicked: Modem.refreshDevices()
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Read the list of sound cards again")
        }
        Item { Layout.fillWidth: true }
        Button {
            flat: true
            text: card.showConfig ? qsTr("Hide direwolf.conf") : qsTr("Show direwolf.conf")
            onClicked: {
                card.showConfig = !card.showConfig
                card.refreshConfigText()
            }
        }
    }
    Label {
        Layout.fillWidth: true
        visible: card.showConfig && !Modem.ownConfig
        text: qsTr("Written to %1 when the modem starts.").arg(Modem.generatedConfigPath)
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WrapAnywhere
    }
    Label {
        id: configLabel
        Layout.fillWidth: true
        visible: card.showConfig
        color: Theme.text
        font.family: Theme.mono
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WrapAnywhere
    }
}
