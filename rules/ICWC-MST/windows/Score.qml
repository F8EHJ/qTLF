import QtQuick
import QtQuick.Layouts

// Score per session (Mon 1300Z, Mon 1900Z, Tue 0300Z) and per band,
// with operating time, contest name and rules link.
Rectangle {
    id: root
    color: pal.window
    implicitWidth: 300
    implicitHeight: 560
    SystemPalette { id: pal; colorGroup: SystemPalette.Active }

    // contest rules page (same address as "url" in contest.json); "" hides the link
    readonly property string rulesUrl: "https://internationalcwcouncil.org/mst-contest/"
    readonly property string rulesHost: rulesUrl.replace(/^https?:\/\//, "").split("/")[0].replace(/^www\./, "")

    readonly property var s: contest.score || ({})
    readonly property var info: contest.info || ({})
    readonly property int current: (root.s.current === undefined) ? -1 : root.s.current

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 10
        contentWidth: width
        contentHeight: col.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: col
            width: flick.width
            spacing: 4

            // Contest name and rules link
            Text {
                text: root.info.name || "ICWC Medium Speed Test"
                color: pal.windowText
                font.bold: true
                font.pixelSize: 15
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            // rules of the contest (the same link in every Score window)
            Text {
                Layout.fillWidth: true
                textFormat: Text.StyledText
                text: "<a href=\"" + root.rulesUrl + "\">Contest rules (" + root.rulesHost + ")</a>"
            visible: root.rulesUrl !== ""
                linkColor: pal.highlight
                color: pal.windowText
                elide: Text.ElideRight
                onLinkActivated: function (link) { Qt.openUrlExternally(link) }
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    cursorShape: Qt.PointingHandCursor
                }
            }
            Text {
                text: "Score = QSO points x unique calls, per session"
                color: pal.windowText
                opacity: 0.7
                font.pixelSize: 11
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            Text {
                visible: (root.s.sessions || []).length === 0
                text: "No session defined"
                color: pal.windowText
                opacity: 0.6
            }

            // One block per session
            Repeater {
                model: root.s.sessions || []
                delegate: ColumnLayout {
                    id: sess
                    required property var modelData
                    readonly property bool isCurrent: modelData.index === root.current
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    spacing: 2

                    Rectangle { Layout.fillWidth: true; height: sess.isCurrent ? 2 : 1; color: sess.isCurrent ? pal.highlight : pal.mid }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: sess.modelData.label + (sess.isCurrent ? "  (current)" : "")
                            color: sess.isCurrent ? pal.highlight : pal.windowText
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            text: (sess.modelData.minutes || 0) + " min"
                            color: pal.windowText
                            font.family: "monospace"
                            opacity: 0.8
                        }
                    }

                    Text {
                        visible: (sess.modelData.qsos || 0) === 0
                        text: "No QSO"
                        color: pal.windowText
                        opacity: 0.5
                    }

                    // Band table header
                    RowLayout {
                        visible: (sess.modelData.qsos || 0) > 0
                        Layout.fillWidth: true
                        Text { text: "Band"; color: pal.windowText; font.bold: true; Layout.fillWidth: true }
                        Text { text: "QSOs";  color: pal.windowText; font.bold: true; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
                        Text { text: "Pts";   color: pal.windowText; font.bold: true; Layout.preferredWidth: 40; horizontalAlignment: Text.AlignRight }
                        Text { text: "Calls"; color: pal.windowText; font.bold: true; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
                    }

                    // Band rows (only bands with QSOs)
                    Repeater {
                        model: sess.modelData.bands || []
                        delegate: RowLayout {
                            required property var modelData
                            visible: (modelData.qsos || 0) > 0
                            Layout.fillWidth: true
                            Text { text: modelData.band; color: pal.windowText; font.family: "monospace"; Layout.fillWidth: true }
                            Text { text: modelData.qsos || 0;   color: pal.windowText; font.family: "monospace"; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
                            Text { text: modelData.points || 0; color: pal.windowText; font.family: "monospace"; Layout.preferredWidth: 40; horizontalAlignment: Text.AlignRight }
                            Text { text: modelData.calls || 0;  color: pal.windowText; font.family: "monospace"; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
                        }
                    }

                    // Session score
                    RowLayout {
                        visible: (sess.modelData.qsos || 0) > 0
                        Layout.fillWidth: true
                        Text {
                            text: (sess.modelData.points || 0) + " pts x " + (sess.modelData.calls || 0) + " calls ="
                            color: pal.windowText
                            opacity: 0.8
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            text: sess.modelData.score || 0
                            color: sess.isCurrent ? pal.highlight : pal.windowText
                            font.bold: true
                            font.pixelSize: sess.isCurrent ? 22 : 16
                            font.family: "monospace"
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: pal.mid }

            RowLayout {
                Layout.fillWidth: true
                Text { text: "Operating time (all sessions)"; color: pal.windowText; elide: Text.ElideRight; Layout.fillWidth: true }
                Text { text: (root.s.totalMinutes || 0) + " min"; color: pal.windowText; font.family: "monospace" }
            }
            Text {
                visible: (root.s.dupes || 0) > 0
                text: (root.s.dupes || 0) + " dupe(s) in session (0 point)"
                color: "red"
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                visible: (root.s.outside || 0) > 0
                text: (root.s.outside || 0) + " QSO(s) outside the sessions"
                color: "red"
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Item { Layout.preferredHeight: 4 }
        }
    }
}
