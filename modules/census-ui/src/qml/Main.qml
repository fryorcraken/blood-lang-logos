import QtQuick
import QtQuick.Layouts

import Logos.Theme
import Logos.Controls
import Logos.Layouts

Rectangle {
    id: root

    readonly property var backend: logos.module("blood_census_ui")
    readonly property var summary: backend ? backend.summary : ({})
    readonly property var entries: backend ? backend.entries : []
    readonly property string error: backend ? backend.error : ""
    readonly property bool loaded: backend ? backend.loaded : false
    readonly property var missing: summary.missing || []

    function count(key) { return summary[key] === undefined ? "–" : String(summary[key]) }

    onEntriesChanged: {
        rows.clear();
        for (const entry of entries || [])
            rows.append(entry);
    }

    // LogosTable reads its rows by role, which a plain list doesn't have.
    ListModel { id: rows }

    color: Theme.palette.background

    LogosScrollView {
        id: scroll
        anchors.fill: parent
        anchors.margins: Theme.pageMargin(root.width)
        contentWidth: availableWidth

        ColumnLayout {
            width: scroll.availableWidth
            spacing: Theme.spacing.large

            LogosPageHeader {
                id: header
                Layout.fillWidth: true
                title: qsTr("Census")
                subtitle: qsTr("The modules of this Logos system, and what depends on them.")
                searchEnabled: true
                searchPlaceholder: qsTr("Filter by name")
                onSearchTextChanged: if (root.backend) root.backend.setFilter(searchText)
            }

            LogosNotice {
                Layout.fillWidth: true
                severity: LogosNotice.Error
                title: qsTr("Couldn't read the modules")
                message: root.error
                shown: root.error.length > 0
                actions: [
                    LogosButton { text: qsTr("Try again"); onClicked: root.backend.refresh() }
                ]
            }

            LogosNotice {
                Layout.fillWidth: true
                severity: LogosNotice.Warning
                title: qsTr("Some dependencies are not installed")
                message: root.missing.join(", ")
                shown: root.missing.length > 0
            }

            LogosCardGrid {
                Layout.fillWidth: true
                LogosStatCard { label: qsTr("Modules"); value: root.count("total") }
                LogosStatCard { label: qsTr("Running"); value: root.count("running") }
                LogosStatCard { label: qsTr("Most used"); value: root.summary.mostUsed || "–" }
                LogosStatCard {
                    label: qsTr("State changes")
                    value: root.count("changes")
                    caption: qsTr("Since the census started")
                }
            }

            LogosTable {
                visible: root.error.length === 0
                Layout.fillWidth: true
                Layout.preferredHeight: headerHeight + rowHeight * Math.max(3, rows.count)
                model: rows
                loading: !root.loaded
                emptyText: header.searchText.length > 0 ? qsTr("No module matches “%1”").arg(header.searchText)
                                                        : qsTr("No modules are known")
                phoneCards: true
                columns: [
                    LogosTableColumn { title: qsTr("Name"); role: "name"; minWidth: 160; preferredWidth: 220 },
                    LogosTableColumn { title: qsTr("State"); role: "state"; minWidth: 90 },
                    LogosTableColumn { title: qsTr("Type"); role: "type"; minWidth: 80; priority: 2 },
                    LogosTableColumn { title: qsTr("Version"); role: "version"; minWidth: 80; priority: 1 },
                    LogosTableColumn { title: qsTr("Needs"); role: "needs"; minWidth: 160; fillWidth: true },
                    LogosTableColumn { title: qsTr("Needed by"); role: "neededBy"; minWidth: 160; fillWidth: true }
                ]
            }
        }
    }
}
