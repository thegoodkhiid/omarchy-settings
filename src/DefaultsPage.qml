import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    readonly property var browsers: ["chrome", "chromium", "firefox", "brave", "edge", "zen"]
    readonly property var terminals: ["foot", "alacritty", "ghostty", "kitty"]
    readonly property var editors: ["plain", "code", "cursor", "zed", "nvim", "helix", "vim", "emacs"]
    readonly property var dictations: ["superwhisper", "voxtype", "hex"]
    readonly property var agents: ["agy", "claude", "codex", "opencode", "pi"]

    function ensureOption(baseList, current) {
        if (current !== "" && baseList.indexOf(current) < 0)
            return [current].concat(baseList)
        return baseList
    }

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("DEFAULT APPLICATIONS")
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Web Browser")
            subtitle: qsTr("Opens web links and shortcuts launched across Omarchy.")

            ComboBox {
                id: browserBox
                implicitWidth: 180
                Material.roundedScale: theme.radius
                model: ensureOption(browsers, backend.defaultBrowser)
                currentIndex: Math.max(0, model.indexOf(backend.defaultBrowser))
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0)
                        backend.setDefaultBrowser(browserBox.model[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("Terminal Emulator")
            subtitle: qsTr("Launched with Super+Return and used for terminal apps.")

            ComboBox {
                id: terminalBox
                implicitWidth: 180
                Material.roundedScale: theme.radius
                model: ensureOption(terminals, backend.defaultTerminal)
                currentIndex: Math.max(0, model.indexOf(backend.defaultTerminal))
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0)
                        backend.setDefaultTerminal(terminalBox.model[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("Text & Code Editor")
            subtitle: qsTr("Used by the desktop and $EDITOR when opening files.")

            ComboBox {
                id: editorBox
                implicitWidth: 180
                Material.roundedScale: theme.radius
                model: ensureOption(editors, backend.defaultEditor)
                currentIndex: Math.max(0, model.indexOf(backend.defaultEditor))
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0)
                        backend.setDefaultEditor(editorBox.model[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("Voice Dictation")
            subtitle: qsTr("Backend used when dictating with Alt+Space.")

            ComboBox {
                id: dictationBox
                implicitWidth: 180
                Material.roundedScale: theme.radius
                model: ensureOption(dictations, backend.defaultDictation)
                currentIndex: Math.max(0, model.indexOf(backend.defaultDictation))
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0)
                        backend.setDefaultDictation(dictationBox.model[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("Coding Agent")
            subtitle: qsTr("Default AI assistant opened from the bar and shortcuts.")

            ComboBox {
                id: agentBox
                implicitWidth: 180
                Material.roundedScale: theme.radius
                model: ensureOption(agents, backend.defaultAgent)
                currentIndex: Math.max(0, model.indexOf(backend.defaultAgent))
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0)
                        backend.setDefaultAgent(agentBox.model[idx])
                }
            }
        }
    }
}
