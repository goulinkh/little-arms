import QtQuick
import QtQuick.Window
import RexCommunity

// Minimize, maximize/restore and close, drawn like the toolbar's own
// buttons, for desktops that leave window chrome to the app (GNOME).
Row {
    id: controls
    spacing: 2
    readonly property var win: Window.window
    readonly property bool maximized: Window.visibility === Window.Maximized
    property real buttonSize: 28

    component WindowButton: Rectangle {
        id: button
        property alias icon: glyph.name
        property real iconSize: 15
        property bool danger: false
        signal clicked()
        implicitWidth: controls.buttonSize
        implicitHeight: controls.buttonSize
        radius: Style.r(7)
        color: mouse.pressed ? (danger ? Qt.darker("#e5534b", 1.15) : Qt.alpha(Style.t.text, 0.14))
             : mouse.containsMouse ? (danger ? "#e5534b" : Qt.alpha(Style.t.text, 0.08))
             : "transparent"
        Behavior on color { ColorAnimation { duration: Style.ms(90) } }
        Icon {
            id: glyph
            anchors.centerIn: parent
            size: button.iconSize
            color: button.danger && mouse.containsMouse ? "white"
                 : Qt.alpha(Style.t.text, mouse.containsMouse ? 0.95 : 0.62)
        }
        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: button.clicked()
        }
    }

    WindowButton { icon: "minus"; onClicked: controls.win.showMinimized() }
    WindowButton {
        icon: controls.maximized ? "copy" : "square"
        iconSize: controls.maximized ? 13 : 12
        onClicked: controls.maximized ? controls.win.showNormal() : controls.win.showMaximized()
    }
    WindowButton { icon: "x"; iconSize: 16; danger: true; onClicked: controls.win.close() }
}
