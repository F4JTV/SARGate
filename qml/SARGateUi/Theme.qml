pragma Singleton
import QtQuick
import SARGate.Backend

QtObject {
    // Set by Main.qml: true on phones and narrow windows.
    property bool compact: false

    // Dark or light palette, chosen in Device & settings (Ui.themeMode).
    readonly property bool dark: Ui.dark

    // Surfaces
    readonly property color background: dark ? "#0e1116" : "#f2f4f7"
    readonly property color surface: dark ? "#151a21" : "#ffffff"
    readonly property color surfaceRaised: dark ? "#1b222b" : "#e9edf2"
    readonly property color field: dark ? "#0f1318" : "#ffffff"
    readonly property color border: dark ? "#273140" : "#d3dae3"
    readonly property color borderStrong: dark ? "#36424f" : "#b4bfcc"

    // Text
    readonly property color text: dark ? "#e6ebf1" : "#18202b"
    readonly property color textDim: dark ? "#8d99a8" : "#4f5b6b"
    readonly property color textFaint: dark ? "#5d6876" : "#8692a2"

    // Signal colours (slightly deeper on light backgrounds for contrast)
    readonly property color accent: dark ? "#ff7a1a" : "#e0620a"      // SAR orange
    readonly property color accentSoft: dark ? "#3a2414" : "#fde8d7"
    readonly property color onAir: dark ? "#ff3b30" : "#d32f2f"
    readonly property color onAirSoft: dark ? "#3d1512" : "#fde3e1"
    readonly property color ok: dark ? "#3fb96a" : "#1e8a4a"
    readonly property color warn: dark ? "#e3a72f" : "#a86a00"
    readonly property color info: dark ? "#5aa8ff" : "#1f6fd1"

    // Frame/codeword groups
    readonly property color groupSync: dark ? "#6b7684" : "#7d8896"
    readonly property color groupData: dark ? "#5aa8ff" : "#2f7de1"
    readonly property color groupData2: dark ? "#3fb96a" : "#2a9a58"
    readonly property color groupParity: dark ? "#b58cff" : "#8656d6"
    readonly property color groupAddress: accent
    readonly property color groupIdle: dark ? "#2a323d" : "#dfe4ea"

    // Typography
    readonly property string mono: Qt.platform.os === "windows" ? "Consolas"
                                   : Qt.platform.os === "osx" ? "Menlo"
                                   : Qt.platform.os === "android" ? "monospace" : "DejaVu Sans Mono"
    readonly property int fontSmall: 11
    readonly property int fontBody: 13
    readonly property int fontTitle: 17
    readonly property int fontDisplay: 30

    // Metrics
    readonly property int radius: 6
    readonly property int gap: 12
    readonly property int pad: 16
}
