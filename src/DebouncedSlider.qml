import QtQuick
import QtQuick.Controls

// Slider that keeps visual feedback instantaneous while throttling backend
// writes during drags, flushing immediately on release, and supporting keyboard
// Left/Right adjustments when focused via Tab.
Slider {
    id: slider
    property real boundValue: 0
    property int debounceMs: 75
    property bool _pendingCommit: false
    signal committed(real value)

    focusPolicy: Qt.TabFocus
    value: boundValue

    Binding {
        when: !slider.pressed && !slider._pendingCommit
        target: slider
        property: "value"
        value: slider.boundValue
    }

    Timer {
        id: debounceTimer
        interval: slider.debounceMs
        repeat: false
        onTriggered: {
            if (slider._pendingCommit) {
                slider._pendingCommit = false
                slider.committed(slider.value)
            }
        }
    }

    onMoved: {
        _pendingCommit = true
        if (!debounceTimer.running)
            debounceTimer.start()
    }

    onPressedChanged: {
        if (!pressed && _pendingCommit) {
            debounceTimer.stop()
            _pendingCommit = false
            committed(slider.value)
        }
    }
}
