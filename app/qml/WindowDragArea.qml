import QtQuick
import QtQuick.Window
import RexCommunity

// Empty toolbar space that moves the window when dragged and maximizes or
// restores it on a double click, like a title bar. Put it under the
// toolbar's buttons (z: -1) so they keep their clicks.
Item {
    id: area
    enabled: Style.windowControls

    DragHandler {
        target: null
        acceptedButtons: Qt.LeftButton
        onActiveChanged: if (active) area.Window.window.startSystemMove()
    }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        gesturePolicy: TapHandler.DragThreshold
        onDoubleTapped: {
            const w = area.Window.window;
            if (w.visibility === Window.Maximized) w.showNormal(); else w.showMaximized();
        }
    }
}
