import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Unified Apps & Plugins page: Default Applications, Installed Applications,
// and Omarchy Shell Plugins in one clean segmented workspace.
ColumnLayout {
    id: page
    signal requestInstallPlugin()
    signal requestRemovePlugin(string pluginId, string pluginName)
    signal requestRemoveApp(string desktopId, string kind, string appName)

    property string activeTab: "defaults"
    property string appFilter: "all"
    property string appQuery: ""
    property string pluginFilter: "all"
    property string pluginQuery: ""
    readonly property bool hasFocusInput: appSearchField.inputActiveFocus || pluginSearchField.inputActiveFocus

    function clearFocus() {
        appSearchField.clearInputFocus()
        pluginSearchField.clearInputFocus()
    }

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

    readonly property var filteredApps: {
        const q = page.appQuery.trim().toLowerCase()
        let out = []
        for (let i = 0; i < backend.installedApps.length; ++i) {
            const a = backend.installedApps[i]
            if (page.appFilter === "user" && a.source !== "user")
                continue
            if (page.appFilter === "system" && a.source !== "system")
                continue
            if (q !== ""
                && a.name.toLowerCase().indexOf(q) < 0
                && a.comment.toLowerCase().indexOf(q) < 0
                && a.id.toLowerCase().indexOf(q) < 0)
                continue
            out.push(a)
        }
        return out
    }

    readonly property var filteredPlugins: {
        const q = page.pluginQuery.trim().toLowerCase()
        let out = []
        for (let i = 0; i < backend.shellPlugins.length; ++i) {
            const p = backend.shellPlugins[i]
            if (page.pluginFilter === "thirdParty" && p.firstParty)
                continue
            if (page.pluginFilter === "builtIn" && !p.firstParty)
                continue
            if (page.pluginFilter === "enabled" && !p.enabled)
                continue
            if (q !== ""
                && p.name.toLowerCase().indexOf(q) < 0
                && p.id.toLowerCase().indexOf(q) < 0
                && p.kindsText.toLowerCase().indexOf(q) < 0)
                continue
            out.push(p)
        }
        return out
    }

    // Sub-section segmented switcher
    RowLayout {
        Layout.fillWidth: true
        spacing: 12

        SegmentedBar {
            objectName: "appsSubTabBar"
            currentValue: page.activeTab
            options: [
                { value: "defaults", label: qsTr("Default Apps") },
                { value: "installed", label: qsTr("Installed Apps") },
                { value: "plugins", label: qsTr("Plugins") }
            ]
            onSelected: function(v) { page.activeTab = v }
        }

        Item { Layout.fillWidth: true }

        Label {
            visible: page.activeTab === "installed"
            text: {
                void translator.language
                return qsTr("%Ln apps", "", page.filteredApps.length)
            }
            font.pixelSize: 12
            color: theme.colors.muted
        }

        Label {
            visible: page.activeTab === "plugins"
            text: {
                void translator.language
                return qsTr("%Ln plugins", "", page.filteredPlugins.length)
            }
            font.pixelSize: 12
            color: theme.colors.muted
        }
    }

    // --- Tab 1: Default Applications ---
    ColumnLayout {
        visible: page.activeTab === "defaults"
        Layout.fillWidth: true
        spacing: 12

        SectionHeader {
            Layout.topMargin: 4
            text: qsTr("DEFAULT APPLICATIONS")
        }

        SettingsCard {
            SettingsRow {
                topDivider: false
                title: qsTr("Web Browser")
                subtitle: qsTr("Opens web links and shortcuts launched across Omarchy.")

                ComboBox {
                    id: browserBox
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: ensureOption(browsers, backend.defaultBrowser)
                    currentIndex: Math.max(0, model.indexOf(backend.defaultBrowser))
                    focusPolicy: Qt.TabFocus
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
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: ensureOption(terminals, backend.defaultTerminal)
                    currentIndex: Math.max(0, model.indexOf(backend.defaultTerminal))
                    focusPolicy: Qt.TabFocus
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
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: ensureOption(editors, backend.defaultEditor)
                    currentIndex: Math.max(0, model.indexOf(backend.defaultEditor))
                    focusPolicy: Qt.TabFocus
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
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: ensureOption(dictations, backend.defaultDictation)
                    currentIndex: Math.max(0, model.indexOf(backend.defaultDictation))
                    focusPolicy: Qt.TabFocus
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
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: ensureOption(agents, backend.defaultAgent)
                    currentIndex: Math.max(0, model.indexOf(backend.defaultAgent))
                    focusPolicy: Qt.TabFocus
                    onActivated: function(idx) {
                        if (idx >= 0)
                            backend.setDefaultAgent(agentBox.model[idx])
                    }
                }
            }
        }
    }

    // --- Tab 2: Installed Applications ---
    ColumnLayout {
        visible: page.activeTab === "installed"
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10

            SettingsSearchField {
                id: appSearchField
                placeholderText: qsTr("Filter installed apps…")
                onTextChanged: page.appQuery = text
            }

            SegmentedBar {
                currentValue: page.appFilter
                options: [
                    { value: "all", label: qsTr("All") },
                    { value: "user", label: qsTr("User") },
                    { value: "system", label: qsTr("System") }
                ]
                onSelected: function(v) { page.appFilter = v }
            }
        }

        SettingsCard {
            SettingsRow {
                visible: page.filteredApps.length === 0
                topDivider: false
                title: qsTr("No matching applications")
                subtitle: qsTr("Try clearing the search filter or switching categories.")
            }

            Repeater {
                model: page.filteredApps
                delegate: SettingsRow {
                    required property int index
                    required property var modelData
                    readonly property bool isUserApp: modelData.source === "user"

                    topDivider: index > 0
                    title: modelData.name
                    subtitle: modelData.comment !== "" ? modelData.comment : modelData.id

                    StatusBadge {
                        text: modelData.kind === "webapp"
                              ? qsTr("Web App")
                              : (modelData.kind === "tui"
                                 ? qsTr("Terminal")
                                 : (isUserApp ? qsTr("User") : qsTr("System")))
                        tone: modelData.kind === "webapp"
                              ? "info"
                              : (modelData.kind === "tui" ? "magenta" : "muted")
                    }

                    AccentButton {
                        text: qsTr("Open")
                        onClicked: backend.launchApp(modelData.id)
                    }

                    AccentButton {
                        visible: isUserApp && modelData.id !== "settings"
                        danger: true
                        text: qsTr("Remove")
                        onClicked: page.requestRemoveApp(modelData.id, modelData.kind, modelData.name)
                    }
                }
            }
        }
    }

    // --- Tab 3: Omarchy Shell Plugins ---
    ColumnLayout {
        visible: page.activeTab === "plugins"
        Layout.fillWidth: true
        spacing: 12

        // Plugin management action bar
        SettingsCard {
            Layout.topMargin: 4

            SettingsRow {
                topDivider: false
                title: qsTr("Omarchy Shell Plugins")
                subtitle: qsTr("Enable, install, update, clone, or remove bar widgets, panels, and services.")

                AccentButton {
                    text: qsTr("Reload")
                    onClicked: backend.reloadPlugins()
                }

                AccentButton {
                    text: qsTr("Update All")
                    onClicked: backend.updatePlugin("")
                }

                AccentButton {
                    objectName: "installPluginButton"
                    highlighted: true
                    text: qsTr("Install Plugin…")
                    onClicked: page.requestInstallPlugin()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            SettingsSearchField {
                id: pluginSearchField
                placeholderText: qsTr("Filter plugins…")
                onTextChanged: page.pluginQuery = text
            }

            SegmentedBar {
                currentValue: page.pluginFilter
                options: [
                    { value: "all", label: qsTr("All") },
                    { value: "thirdParty", label: qsTr("Installed") },
                    { value: "builtIn", label: qsTr("Built-in") },
                    { value: "enabled", label: qsTr("Enabled") }
                ]
                onSelected: function(v) { page.pluginFilter = v }
            }
        }

        SettingsCard {
            SettingsRow {
                visible: page.filteredPlugins.length === 0
                topDivider: false
                title: qsTr("No matching plugins")
                subtitle: qsTr("Install a shell plugin from Git or adjust your filter.")
            }

            Repeater {
                model: page.filteredPlugins
                delegate: SettingsRow {
                    required property int index
                    required property var modelData
                    readonly property bool isThirdParty: !modelData.firstParty

                    topDivider: index > 0
                    title: modelData.name
                    subtitle: modelData.clonedFrom !== ""
                              ? qsTr("%1 • replaces %2").arg(modelData.id).arg(modelData.clonedFrom)
                              : (modelData.kindsText !== ""
                                 ? "%1 • %2".arg(modelData.id).arg(modelData.kindsText)
                                 : modelData.id)

                    StatusBadge {
                        text: isThirdParty ? qsTr("Installed") : qsTr("Built-in")
                        tone: isThirdParty ? "accent" : "muted"
                    }

                    AccentButton {
                        visible: isThirdParty
                        text: qsTr("Update")
                        onClicked: backend.updatePlugin(modelData.id)
                    }

                    AccentButton {
                        visible: !isThirdParty && modelData.canDisable
                        text: qsTr("Clone")
                        onClicked: backend.clonePlugin(modelData.id)
                    }

                    AccentButton {
                        visible: isThirdParty
                        danger: true
                        text: qsTr("Remove")
                        onClicked: page.requestRemovePlugin(modelData.id, modelData.name)
                    }

                    Switch {
                        enabled: modelData.canDisable
                        checked: modelData.enabled
                        focusPolicy: Qt.TabFocus
                        onToggled: backend.setPluginEnabled(modelData.id, checked)
                    }
                }
            }
        }
    }
}
