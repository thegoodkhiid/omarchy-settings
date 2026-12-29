import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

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

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("LANGUAGE & REGION")
    }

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
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0 && idx < backend.availableLanguages.length)
                        backend.setLanguage(backend.availableLanguages[idx].code)
                }
            }
        }

        SettingsRow {
            title: qsTr("Regional Formats")
            subtitle: qsTr("Current format: %1").arg(backend.regionFormat !== "" ? backend.regionFormat : qsTr("System default"))

            AccentButton {
                text: qsTr("Use Default")
                enabled: backend.regionFormat !== "default"
                onClicked: backend.setRegionFormat("default")
            }
        }
    }

    SectionHeader { text: qsTr("DATE & TIME") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Time Zone")
            subtitle: backend.timezone !== "" ? backend.timezone : qsTr("System time zone")

            Label {
                text: {
                    void translator.language
                    return new Date().toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                }
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: theme.accent
            }
        }

        SettingsRow {
            title: qsTr("Automatic Time Sync (NTP)")
            subtitle: qsTr("Synchronize system clock with network time servers.")

            Rectangle {
                implicitWidth: ntpLbl.implicitWidth + 16
                implicitHeight: 24
                radius: Math.min(4, theme.radius)
                color: backend.ntpEnabled
                       ? Qt.alpha(theme.colors.green || theme.accent, 0.20)
                       : Qt.alpha(theme.foreground, 0.08)

                Label {
                    id: ntpLbl
                    anchors.centerIn: parent
                    text: backend.ntpEnabled ? qsTr("Enabled") : qsTr("Disabled")
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    color: backend.ntpEnabled ? (theme.colors.green || theme.accent) : theme.colors.muted
                }
            }
        }
    }
}
