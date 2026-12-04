pragma Singleton
import QtQuick
import RexCommunity

// Design tokens for every component: the theme (Omarchy or built-in/custom Rex
// themes) plus corner, density, font, and motion rules.
QtObject {
    readonly property var t: JSON.parse(Theme.tokensJson)

    readonly property bool hyprCorners: Prefs.cornerStyle === "hyprland"
    readonly property bool compactPanes: Prefs.paneDensity === "compact"
    readonly property real radius: hyprCorners ? t.hyprRadius : (compactPanes ? Math.min(t.radius, 6) : t.radius)
    readonly property real gap: compactPanes ? 4 : 8
    readonly property string uiFont: t.uiFont
    readonly property string monoFont: Prefs.terminalFontFamily || t.monoFont
    // Hyprland's animations off, or Settings > Interface > Animation > Off.
    readonly property bool reduceMotion: t.reduceMotion || Prefs.animationStyle === "off"
    // Draw our own minimize/maximize/close and window dragging: everywhere
    // but Hyprland (which manages windows itself), unless set otherwise.
    readonly property bool windowControls: Prefs.windowControls === "show"
                                           || (Prefs.windowControls !== "hide" && !Theme.onHyprland())
    // libadwaita's window corner radius, for our own frame on GNOME.
    readonly property real windowRadius: 15
    // The window background around the panes (the sidebar sits on it).
    // Below 1 the window turns translucent, and compositors that blur what's
    // behind translucent windows (Hyprland, Blur my Shell on GNOME) blur it.
    // Panes and popovers stay opaque.
    readonly property color chromeBackground: Qt.alpha(t.chrome, Math.max(0.3, Math.min(1.0, Prefs.chromeOpacity)))
    readonly property real motionScale: Prefs.animationStyle === "natural" ? 1.5 : 1

    readonly property color activeBorderColor: {
        const pal = t.palette || [];
        let base = t.accent;
        switch (Prefs.activePaneBorderColor) {
        case "foreground": base = t.text; break;
        case "red": base = pal[1] || t.accent; break;
        case "green": base = pal[2] || t.accent; break;
        case "yellow": base = pal[3] || t.accent; break;
        case "blue": base = pal[4] || t.accent; break;
        case "magenta": base = pal[5] || t.accent; break;
        case "cyan": base = pal[6] || t.accent; break;
        default: base = t.accent; break;
        }
        return Qt.alpha(base, Math.max(0.1, Math.min(1.0, Prefs.activePaneBorderOpacity)));
    }

    // A radius for something nested inside a card, capped at `max`.
    function r(max) { return Math.min(radius, max); }
    // Capsules (tabs, rows, buttons): fully round in Rex's look.
    function capsule(height) { return hyprCorners ? Math.min(t.hyprRadius, height / 2) : height / 2; }
    function ms(duration) { return reduceMotion ? 0 : duration * motionScale; }
}
