.pragma library
// The rules of full screen, without any window: Main.qml applies them, tests/fullscreen_rules.js checks them.
// Modes are the values of Window.visibility.
var Hidden = 0, Windowed = 2, Minimized = 3, Maximized = 4, Full = 5

// The setting wants full screen on or off while the window is in `mode`.
// s.restore: what the window goes back to; s.pending: the second step back to a maximized window has not happened yet.
// Returns the new restore value and the modes to show one after the other.
function request(s, on, mode) {
    if (on) {
        if (mode === Full) return { restore: s.restore, show: [] }
        var r = s.pending ? Maximized : mode === Maximized ? Maximized : mode === Windowed ? Windowed : s.restore
        return { restore: r, show: [Full] }
    }
    if (mode !== Full && mode !== Minimized) return { restore: s.restore, show: [] }
    // Windows drops "maximized" when a window leaves full screen in one step: the normal window comes first
    return { restore: s.restore, show: s.restore === Maximized ? [Windowed, Maximized] : [Windowed] }
}
// Windows itself can take a window out of full screen (Win+Down, a window tool). The setting then has to follow, or the next F11 would do nothing.
function setting(on, mode) { return on && (mode === Windowed || mode === Maximized) ? false : on }
// What Esc does: "back" closes a sheet, the editor or an error; "menu" opens or closes the menu of a running game; "leave" ends full screen when nothing else is left to close.
function escape(o) { return o.closable ? "back" : o.inGame ? "menu" : o.full ? "leave" : "menu" }
