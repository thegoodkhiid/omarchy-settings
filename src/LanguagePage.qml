import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    Layout.fillWidth: true
    spacing: 12

    property date currentTime: new Date()
    property string tzQuery: ""
    readonly property bool hasFocusInput: customFormatField.activeFocus || tzSearchField.inputActiveFocus

    function clearFocus() {
        customFormatField.focus = false
        tzSearchField.clearInputFocus()
    }

    Timer {
        interval: 1000
        repeat: true
        running: page.visible
        onTriggered: page.currentTime = new Date()
    }

    onVisibleChanged: {
        if (visible)
            currentTime = new Date()
    }

    readonly property var languageNames: {
        let list = []
        for (let i = 0; i < backend.availableLanguages.length; ++i) {
            const lang = backend.availableLanguages[i]
            list.push("%1 (%2)".arg(lang.nativeName).arg(lang.englishName))
        }
        return list
    }

    readonly property int currentLanguageIndex: {
        for (let i = 0; i < backend.availableLanguages.length; ++i) {
            if (backend.availableLanguages[i].code === backend.currentLanguage)
                return i
        }
        return 0
    }

    readonly property var regionOptions: {
        void translator.language
        let list = [{ code: "default", label: qsTr("System default") }]
        for (let i = 0; i < backend.availableRegionFormats.length; ++i) {
            const r = backend.availableRegionFormats[i]
            const lbl = r.sample !== "" ? "%1 — %2".arg(r.name).arg(r.sample) : r.name
            list.push({ code: r.code, label: lbl })
        }
        return list
    }

    readonly property int currentRegionIndex: {
        for (let i = 0; i < regionOptions.length; ++i) {
            if (regionOptions[i].code === backend.regionFormat)
                return i
        }
        return 0
    }

    readonly property var filteredTimezones: {
        const q = page.tzQuery.trim().toLowerCase()
        const all = backend.availableTimezones
        if (all.length === 0)
            return backend.timezone !== "" ? [backend.timezone] : []
        if (q === "")
            return all
        let out = []
        for (let i = 0; i < all.length; ++i) {
            if (all[i].toLowerCase().indexOf(q) >= 0)
                out.push(all[i])
        }
        return out
    }

    readonly property var clockPresets: {
        void translator.language
        const use12 = backend.clockUse12Hour
        const secs = backend.clockShowSeconds
        const timeToken = use12
                          ? (secs ? "h:mm:ss AP" : "h:mm AP")
                          : (secs ? "HH:mm:ss" : "HH:mm")
        return [
            { label: qsTr("Time Only"), format: timeToken },
            { label: qsTr("Weekday & Time"), format: "dddd " + timeToken },
            { label: qsTr("Short Date & Time"), format: "ddd d MMM " + timeToken },
            { label: qsTr("Month, Day & Time"), format: "MMM d, " + timeToken },
            { label: qsTr("Full Date & Week"), format: "d MMMM 'W'ww yyyy" },
            { label: qsTr("ISO Date & Time"), format: secs ? "yyyy-MM-dd HH:mm:ss" : "yyyy-MM-dd HH:mm" }
        ]
    }

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("STATUS BAR CLOCK")
    }

    SettingsCard {
        // Live status bar clock preview pill
        Item {
            Layout.fillWidth: true
            implicitHeight: clockPreviewCol.implicitHeight + 28

            ColumnLayout {
                id: clockPreviewCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.margins: 16
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            text: qsTr("Bar Preview")
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            color: theme.foreground
                        }

                        Label {
                            text: qsTr("Applies live to the Omarchy status bar clock widget.")
                            font.pixelSize: 12
                            color: theme.colors.muted
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }

                    Rectangle {
                        implicitWidth: Math.max(120, livePreviewLbl.implicitWidth + 28)
                        implicitHeight: 36
                        radius: Math.min(8, theme.radius)
                        color: theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.08)
                        border.width: 1
                        border.color: Qt.alpha(theme.accent, 0.45)

                        Label {
                            id: livePreviewLbl
                            objectName: "liveClockLabel"
                            anchors.centerIn: parent
                            text: {
                                void translator.language
                                void page.currentTime
                                return backend.previewClockFormat(backend.clockFormat)
                            }
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: theme.foreground
                        }
                    }
                }
            }
        }

        SettingsRow {
            title: qsTr("Time Format")
            subtitle: qsTr("Switch between 12-hour (AM/PM) and 24-hour status bar time.")

            SegmentedBar {
                objectName: "clock12HourBar"
                currentValue: backend.clockUse12Hour ? "12" : "24"
                options: [
                    { value: "12", label: qsTr("12-hour") },
                    { value: "24", label: qsTr("24-hour") }
                ]
                onSelected: function(v) { backend.setClockUse12Hour(v === "12") }
            }
        }

        SettingsRow {
            title: qsTr("Show Seconds")
            subtitle: qsTr("Display seconds in the status bar clock.")

            Switch {
                objectName: "clockSecondsSwitch"
                checked: backend.clockShowSeconds
                focusPolicy: Qt.TabFocus
                onToggled: backend.setClockShowSeconds(checked)
            }
        }

        // Preset style cards
        Item {
            Layout.fillWidth: true
            implicitHeight: presetGridCol.implicitHeight + 24

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 1
                color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
            }

            ColumnLayout {
                id: presetGridCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 16
                spacing: 10

                Label {
                    text: qsTr("Date & Time Display Presets")
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: theme.foreground
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8

                    Repeater {
                        model: page.clockPresets
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool selected: backend.clockFormat === modelData.format

                            Layout.fillWidth: true
                            implicitHeight: 54
                            radius: Math.min(7, theme.radius)
                            color: selected
                                   ? Qt.alpha(theme.accent, 0.16)
                                   : (presetMouse.containsMouse
                                      ? (theme.light ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.06))
                                      : (theme.light ? Qt.rgba(0, 0, 0, 0.025) : Qt.rgba(1, 1, 1, 0.03)))
                            border.width: selected ? 2 : 1
                            border.color: selected
                                          ? theme.accent
                                          : (theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.08))

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                anchors.topMargin: 8
                                anchors.bottomMargin: 8
                                spacing: 2

                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.label
                                    font.pixelSize: 11
                                    color: selected ? theme.accent : theme.colors.muted
                                    elide: Text.ElideRight
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: {
                                        void translator.language
                                        void page.currentTime
                                        return backend.previewClockFormat(modelData.format)
                                    }
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    elide: Text.ElideRight
                                }
                            }

                            MouseArea {
                                id: presetMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.setClockFormat(modelData.format)
                            }
                        }
                    }
                }
            }
        }

        SettingsRow {
            title: qsTr("Custom Format")
            subtitle: {
                void translator.language
                void page.currentTime
                const preview = backend.previewClockFormat(customFormatField.text)
                return preview !== "" ? qsTr("Preview: %1").arg(preview) : qsTr("Enter a Qt date/time format string.")
            }

            Rectangle {
                implicitWidth: 210
                implicitHeight: 34
                radius: Math.min(7, theme.radius)
                color: theme.light ? Qt.rgba(1, 1, 1, 0.85) : Qt.rgba(1, 1, 1, 0.065)
                border.width: 1
                border.color: customFormatField.activeFocus
                              ? theme.accent
                              : (theme.light ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.10))

                TextInput {
                    id: customFormatField
                    objectName: "customClockFormatField"
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    verticalAlignment: TextInput.AlignVCenter
                    color: theme.foreground
                    selectionColor: theme.accent
                    selectedTextColor: theme.accentForeground
                    font.pixelSize: 13
                    font.family: "monospace"
                    clip: true
                    text: backend.clockFormat
                    onAccepted: backend.setClockFormat(text)

                    Label {
                        anchors.fill: parent
                        verticalAlignment: Text.AlignVCenter
                        text: "ddd, MMM d h:mm AP"
                        font.pixelSize: 12
                        font.family: "monospace"
                        color: theme.colors.muted
                        visible: customFormatField.text === ""
                        elide: Text.ElideRight
                    }

                    Connections {
                        target: backend
                        function onClockChanged() {
                            if (!customFormatField.activeFocus)
                                customFormatField.text = backend.clockFormat
                        }
                    }
                }
            }

            AccentButton {
                highlighted: customFormatField.text.trim() !== "" && customFormatField.text.trim() !== backend.clockFormat
                enabled: customFormatField.text.trim() !== ""
                text: qsTr("Apply")
                onClicked: backend.setClockFormat(customFormatField.text)
            }
        }

        SettingsRow {
            title: qsTr("Vertical Bar Format")
            subtitle: qsTr("Clock layout used when the status bar is placed on the left or right edge.")

            SegmentedBar {
                currentValue: backend.clockVerticalFormat
                options: [
                    { value: "HH\n—\nmm", label: qsTr("24h Stacked") },
                    { value: "h\n—\nmm\nAP", label: qsTr("12h Stacked") },
                    { value: "HH\nmm", label: qsTr("Compact") },
                    { value: "dd\nMMM\n'W'ww\n''yy", label: qsTr("Date") }
                ]
                onSelected: function(v) { backend.setClockVerticalFormat(v) }
            }
        }
    }

    SectionHeader { text: qsTr("LANGUAGE & REGION") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Display Language")
            subtitle: qsTr("Applies live across Omarchy menus, the shell, and Omarchy apps.")

            ComboBox {
                implicitWidth: 240
                Material.roundedScale: theme.radius
                model: languageNames
                currentIndex: currentLanguageIndex
                enabled: backend.availableLanguages.length > 0
                focusPolicy: Qt.TabFocus
                onActivated: function(idx) {
                    if (idx >= 0 && idx < backend.availableLanguages.length)
                        backend.setLanguage(backend.availableLanguages[idx].code)
                }
            }
        }

        SettingsRow {
            title: qsTr("Regional Formats")
            subtitle: qsTr("Dates, numbers, currency, and measurement units.")

            ComboBox {
                implicitWidth: 260
                Material.roundedScale: theme.radius
                model: {
                    let labels = []
                    for (let i = 0; i < page.regionOptions.length; ++i)
                        labels.push(page.regionOptions[i].label)
                    return labels
                }
                currentIndex: page.currentRegionIndex
                focusPolicy: Qt.TabFocus
                onActivated: function(idx) {
                    if (idx >= 0 && idx < page.regionOptions.length)
                        backend.setRegionFormat(page.regionOptions[idx].code)
                }
            }
        }
    }

    SectionHeader { text: qsTr("DATE & TIME") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Time Zone")
            subtitle: backend.timezone !== "" ? backend.timezone : qsTr("System time zone")

            SettingsSearchField {
                id: tzSearchField
                Layout.fillWidth: false
                implicitWidth: 150
                placeholderText: qsTr("Filter zones…")
                onTextChanged: page.tzQuery = text
            }

            ComboBox {
                id: tzCombo
                implicitWidth: 220
                Material.roundedScale: theme.radius
                model: page.filteredTimezones
                currentIndex: Math.max(0, page.filteredTimezones.indexOf(backend.timezone))
                enabled: page.filteredTimezones.length > 0
                focusPolicy: Qt.TabFocus
                onActivated: function(idx) {
                    if (idx >= 0 && idx < page.filteredTimezones.length)
                        backend.setTimezone(page.filteredTimezones[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("Automatic Time Sync (NTP)")
            subtitle: qsTr("Synchronize system clock with network time servers.")

            Switch {
                objectName: "ntpSwitch"
                checked: backend.ntpEnabled
                focusPolicy: Qt.TabFocus
                onToggled: backend.setNtpEnabled(checked)
            }
        }
    }
}
