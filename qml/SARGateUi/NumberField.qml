import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Numeric entry that commits on Enter / focus loss and re-displays the
// value held by the backend (so clamping is always visible).
RowLayout {
    id: root

    property real value
    property real from: 0
    property real to: 100
    property int decimals: 0
    property string suffix
    property bool readOnly: false
    property alias placeholderText: field.placeholderText
    property int fieldWidth: 110
    property string accessibleName

    signal committed(real value)

    spacing: 6

    function commit() {
        const raw = field.text.replace(",", ".").trim()
        const v = Number(raw)
        if (raw.length > 0 && !isNaN(v))
            root.committed(Math.min(root.to, Math.max(root.from, v)))
        field.text = Qt.binding(() => root.value.toFixed(root.decimals))
    }

    TextField {
        id: field
        Layout.preferredWidth: root.fieldWidth
        readOnly: root.readOnly
        selectByMouse: true
        horizontalAlignment: Text.AlignRight
        font.family: Theme.mono
        text: root.value.toFixed(root.decimals)
        validator: RegularExpressionValidator { regularExpression: /^-?[0-9]*[.,]?[0-9]*$/ }
        onEditingFinished: root.commit()
        Accessible.name: root.accessibleName
    }
    Label {
        Layout.fillWidth: true
        visible: root.suffix.length > 0
        text: root.suffix
        elide: Text.ElideRight
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
}
