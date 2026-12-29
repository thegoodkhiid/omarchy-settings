import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Unified Storage & Processes page: mounted volumes, drives/removable media,
// swap, snapshots, and a live sortable process manager.
ColumnLayout {
    id: page
    signal requestEndProcess(int pid, string processName)

    property string activeTab: "storage"
    property string processQuery: ""
    readonly property bool hasFocusInput: procSearchField.activeFocus

    function clearFocus() {
        procSearchField.focus = false
    }

    readonly property var filteredProcesses: {
        const q = page.processQuery.trim().toLowerCase()
        let out = []
        for (let i = 0; i < backend.runningProcesses.length; ++i) {
            const p = backend.runningProcesses[i]
            if (q === ""
                || p.name.toLowerCase().indexOf(q) >= 0
                || String(p.pid).indexOf(q) >= 0) {
                out.push(p)
            }
        }
        return out
    }

    Layout.fillWidth: true
    spacing: 12

    // Sub-tab switcher
    RowLayout {
        Layout.fillWidth: true
        spacing: 12

        SegmentedBar {
            objectName: "storageSubTabBar"
            currentValue: page.activeTab
            options: [
                { value: "storage", label: qsTr("Storage") },
                { value: "processes", label: qsTr("Processes") }
            ]
            onSelected: function(v) { page.activeTab = v }
        }

        Item { Layout.fillWidth: true }

        AccentButton {
            visible: page.activeTab === "storage"
            highlighted: true
            text: qsTr("Create Snapshot")
            onClicked: backend.createSnapshot()
        }

        Label {
            visible: page.activeTab === "processes" && backend.loadAverage !== ""
            text: qsTr("Load %1").arg(backend.loadAverage)
            font.pixelSize: 12
            color: theme.colors.muted
        }
    }

    // --- Tab 1: Storage ---
    ColumnLayout {
        visible: page.activeTab === "storage"
        Layout.fillWidth: true
        spacing: 12

        SectionHeader {
            Layout.topMargin: 4
            text: qsTr("MOUNTED VOLUMES")
        }

        SettingsCard {
            SettingsRow {
                visible: backend.storageVolumes.length === 0
                topDivider: false
                title: qsTr("No mounted filesystems found")
            }

            Repeater {
                model: backend.storageVolumes
                delegate: Item {
                    required property int index
                    required property var modelData
                    readonly property bool highUsage: modelData.usedPercent >= 85

                    Layout.fillWidth: true
                    implicitHeight: volCol.implicitHeight + 28

                    Rectangle {
                        visible: index > 0
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        height: 1
                        color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
                    }

                    ColumnLayout {
                        id: volCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Label {
                                text: modelData.mountPoint
                                font.pixelSize: 14
                                font.weight: Font.Medium
                                color: theme.foreground
                                horizontalAlignment: Text.AlignLeft
                            }

                            Rectangle {
                                implicitWidth: fsLbl.implicitWidth + 12
                                implicitHeight: 20
                                radius: Math.min(4, theme.radius)
                                color: Qt.alpha(theme.foreground, 0.08)

                                Label {
                                    id: fsLbl
                                    anchors.centerIn: parent
                                    text: modelData.fsType
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    color: theme.colors.muted
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Label {
                                text: {
                                    void translator.language
                                    return qsTr("%1 GB used of %2 GB")
                                        .arg(Number(modelData.usedGb).toLocaleString(Qt.locale(), "f", 1))
                                        .arg(Number(modelData.totalGb).toLocaleString(Qt.locale(), "f", 1))
                                }
                                font.pixelSize: 12
                                color: theme.colors.muted
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 8
                            radius: Math.min(4, theme.radius)
                            color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

                            Rectangle {
                                height: parent.height
                                width: parent.width * Math.max(0, Math.min(1, modelData.usedPercent / 100.0))
                                radius: parent.radius
                                color: highUsage ? (theme.colors.red || "#f7768e") : theme.accent
                            }
                        }
                    }
                }
            }
        }

        SectionHeader {
            text: qsTr("MEMORY & SWAP")
            visible: backend.memoryTotalGb > 0 || backend.swapTotalGb > 0
        }

        SettingsCard {
            visible: backend.memoryTotalGb > 0 || backend.swapTotalGb > 0

            SettingsRow {
                topDivider: false
                title: qsTr("Memory")
                subtitle: {
                    void translator.language
                    return qsTr("%1 GB used of %2 GB")
                        .arg(backend.memoryUsedGb.toLocaleString(Qt.locale(), "f", 1))
                        .arg(backend.memoryTotalGb.toLocaleString(Qt.locale(), "f", 1))
                }

                Rectangle {
                    Layout.preferredWidth: 160
                    Layout.preferredHeight: 8
                    radius: Math.min(4, theme.radius)
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

                    Rectangle {
                        height: parent.height
                        width: parent.width * (backend.memoryTotalGb > 0
                                               ? Math.max(0, Math.min(1, backend.memoryUsedGb / backend.memoryTotalGb))
                                               : 0)
                        radius: parent.radius
                        color: theme.colors.blue || theme.accent
                    }
                }
            }

            SettingsRow {
                visible: backend.swapTotalGb > 0
                title: qsTr("Swap")
                subtitle: {
                    void translator.language
                    return qsTr("%1 GB used of %2 GB")
                        .arg(backend.swapUsedGb.toLocaleString(Qt.locale(), "f", 1))
                        .arg(backend.swapTotalGb.toLocaleString(Qt.locale(), "f", 1))
                }

                Rectangle {
                    Layout.preferredWidth: 160
                    Layout.preferredHeight: 8
                    radius: Math.min(4, theme.radius)
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

                    Rectangle {
                        height: parent.height
                        width: parent.width * (backend.swapTotalGb > 0
                                               ? Math.max(0, Math.min(1, backend.swapUsedGb / backend.swapTotalGb))
                                               : 0)
                        radius: parent.radius
                        color: theme.colors.magenta || theme.accent
                    }
                }
            }
        }

        SectionHeader {
            text: qsTr("DRIVES & PARTITIONS")
            visible: backend.blockDevices.length > 0
        }

        SettingsCard {
            visible: backend.blockDevices.length > 0

            Repeater {
                model: backend.blockDevices
                delegate: SettingsRow {
                    required property int index
                    required property var modelData
                    readonly property bool isMounted: modelData.mounted === true
                    readonly property bool isRemovable: modelData.removable === true

                    topDivider: index > 0
                    title: modelData.model !== ""
                           ? "%1 (%2)".arg(modelData.name).arg(modelData.model)
                           : modelData.name
                    subtitle: {
                        void translator.language
                        const sz = qsTr("%1 GB").arg(Number(modelData.sizeGb).toLocaleString(Qt.locale(), "f", 1))
                        const loc = isMounted ? modelData.mountPoint : qsTr("Unmounted")
                        return "%1 • %2 • %3".arg(sz).arg(modelData.fsType).arg(loc)
                    }

                    AccentButton {
                        visible: isRemovable && !isMounted
                        highlighted: true
                        text: qsTr("Mount")
                        onClicked: backend.mountBlockDevice(modelData.name)
                    }

                    AccentButton {
                        visible: isRemovable && isMounted
                        text: qsTr("Unmount")
                        onClicked: backend.unmountBlockDevice(modelData.name)
                    }
                }
            }
        }
    }

    // --- Tab 2: Processes ---
    ColumnLayout {
        visible: page.activeTab === "processes"
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 34
                radius: Math.min(6, theme.radius)
                color: theme.light ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.06)
                border.width: 1
                border.color: procSearchField.activeFocus
                              ? theme.accent
                              : (theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.09))

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 8
                    spacing: 6

                    TextInput {
                        id: procSearchField
                        Layout.fillWidth: true
                        color: theme.foreground
                        selectionColor: theme.accent
                        selectedTextColor: theme.accentForeground
                        font.pixelSize: 13
                        clip: true
                        verticalAlignment: TextInput.AlignVCenter
                        onTextChanged: page.processQuery = text

                        Label {
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            text: qsTr("Filter processes by name or PID…")
                            font.pixelSize: 13
                            color: theme.colors.muted
                            visible: procSearchField.text === ""
                        }
                    }

                    Label {
                        visible: procSearchField.text !== ""
                        text: "×"
                        font.pixelSize: 15
                        color: theme.colors.muted

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                procSearchField.text = ""
                                procSearchField.focus = false
                            }
                        }
                    }
                }
            }

            SegmentedBar {
                objectName: "processSortBar"
                currentValue: backend.processSortBy
                options: [
                    { value: "cpu", label: qsTr("By CPU") },
                    { value: "mem", label: qsTr("By Memory") }
                ]
                onSelected: function(v) { backend.setProcessSortBy(v) }
            }
        }

        SettingsCard {
            SettingsRow {
                visible: page.filteredProcesses.length === 0
                topDivider: false
                title: qsTr("No matching processes")
            }

            Repeater {
                model: page.filteredProcesses
                delegate: SettingsRow {
                    required property int index
                    required property var modelData

                    topDivider: index > 0
                    title: modelData.name
                    subtitle: {
                        void translator.language
                        return qsTr("PID %1 • CPU %2% • Mem %3%")
                            .arg(modelData.pid)
                            .arg(Number(modelData.cpu).toLocaleString(Qt.locale(), "f", 1))
                            .arg(Number(modelData.mem).toLocaleString(Qt.locale(), "f", 1))
                    }

                    AccentButton {
                        danger: true
                        text: qsTr("End")
                        onClicked: page.requestEndProcess(modelData.pid, modelData.name)
                    }
                }
            }
        }
    }
}
