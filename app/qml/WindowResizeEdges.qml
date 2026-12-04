import QtQuick
import QtQuick.Window
import RexCommunity

// Without server-side decorations nothing resizes the window, so its outer
// few pixels do: edges and corners hand off to the compositor.
Item {
    id: frame
    property real thickness: 5
    readonly property real corner: thickness * 3
    visible: Style.windowControls && Window.visibility === Window.Windowed

    component Edge: MouseArea {
        property int sides: 0
        acceptedButtons: Qt.LeftButton
        onPressed: mouse => { mouse.accepted = true; Window.window.startSystemResize(sides); }
    }

    Edge { sides: Qt.TopEdge; cursorShape: Qt.SizeVerCursor
           x: frame.corner; width: parent.width - 2 * frame.corner; height: frame.thickness }
    Edge { sides: Qt.BottomEdge; cursorShape: Qt.SizeVerCursor
           x: frame.corner; y: parent.height - height; width: parent.width - 2 * frame.corner; height: frame.thickness }
    Edge { sides: Qt.LeftEdge; cursorShape: Qt.SizeHorCursor
           y: frame.corner; width: frame.thickness; height: parent.height - 2 * frame.corner }
    Edge { sides: Qt.RightEdge; cursorShape: Qt.SizeHorCursor
           x: parent.width - width; y: frame.corner; width: frame.thickness; height: parent.height - 2 * frame.corner }

    Edge { sides: Qt.TopEdge | Qt.LeftEdge; cursorShape: Qt.SizeFDiagCursor
           width: frame.corner; height: frame.thickness }
    Edge { sides: Qt.TopEdge | Qt.LeftEdge; cursorShape: Qt.SizeFDiagCursor
           width: frame.thickness; height: frame.corner }
    Edge { sides: Qt.TopEdge | Qt.RightEdge; cursorShape: Qt.SizeBDiagCursor
           x: parent.width - width; width: frame.corner; height: frame.thickness }
    Edge { sides: Qt.TopEdge | Qt.RightEdge; cursorShape: Qt.SizeBDiagCursor
           x: parent.width - width; width: frame.thickness; height: frame.corner }
    Edge { sides: Qt.BottomEdge | Qt.LeftEdge; cursorShape: Qt.SizeBDiagCursor
           y: parent.height - height; width: frame.corner; height: frame.thickness }
    Edge { sides: Qt.BottomEdge | Qt.LeftEdge; cursorShape: Qt.SizeBDiagCursor
           y: parent.height - height; width: frame.thickness; height: frame.corner }
    Edge { sides: Qt.BottomEdge | Qt.RightEdge; cursorShape: Qt.SizeFDiagCursor
           x: parent.width - width; y: parent.height - height; width: frame.corner; height: frame.thickness }
    Edge { sides: Qt.BottomEdge | Qt.RightEdge; cursorShape: Qt.SizeFDiagCursor
           x: parent.width - width; y: parent.height - height; width: frame.thickness; height: frame.corner }
}
