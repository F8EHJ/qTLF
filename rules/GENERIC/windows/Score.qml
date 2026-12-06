// GENERIC score window (template).  "contest" is provided by qTLF:
//   contest.score      -> object returned by scoring.js ({points, total, bands:[{band, points}]})
//   contest.info       -> contest metadata (shortName, mycall, start, end, ...)
//   contest.qsos       -> array of QSOs (with .error / .status)
//   contest.bandCounts -> [{band, qsos}]
// Copy it with the folder and adapt the columns to what your scoring.js returns.
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    color: pal.window
    implicitWidth: 300
    implicitHeight: 240

    SystemPalette { id: pal; colorGroup: SystemPalette.Active }

    // contest rules page: put the address here (same as "url" in contest.json); "" hides the link
    readonly property string rulesUrl: ""
    readonly property string rulesHost: rulesUrl.replace(/^https?:\/\//, "").split("/")[0].replace(/^www\./, "")

    readonly property var s: contest.score || ({})
    readonly property var bands: s.bands || []

    function qsosOn(band) {
        var bc = contest.bandCounts || [];
        for (var i = 0; i < bc.length; ++i)
            if (bc[i].band === band) return bc[i].qsos;
        return 0;
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        Text {
            text: (contest.info.shortName || "") + "  ·  " + (contest.info.mycall || "")
            color: pal.windowText; font.bold: true; font.pixelSize: 14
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

        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 14
            rowSpacing: 4

            Repeater {
                model: ["Band", "QSOs", "Points"]
                Text { text: modelData; color: pal.windowText; opacity: 0.7; font.pixelSize: 12; font.bold: true
                       Layout.alignment: index === 0 ? Qt.AlignLeft : Qt.AlignRight }
            }

            Repeater {
                model: root.bands.length * 3
                Text {
                    readonly property var b: root.bands[Math.floor(index / 3)]
                    readonly property int c: index % 3
                    text: c === 0 ? b.band : c === 1 ? root.qsosOn(b.band) : b.points
                    color: pal.windowText
                    font.pixelSize: 15
                    font.family: "monospace"
                    Layout.alignment: c === 0 ? Qt.AlignLeft : Qt.AlignRight
                }
            }

            Text { text: "Total"; color: pal.windowText; font.bold: true; font.pixelSize: 15 }
            Text { text: contest.qsoCount; color: pal.windowText; font.bold: true; font.pixelSize: 15; font.family: "monospace"; Layout.alignment: Qt.AlignRight }
            Text { text: root.s.points || 0; color: pal.windowText; font.bold: true; font.pixelSize: 15; font.family: "monospace"; Layout.alignment: Qt.AlignRight }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: pal.mid }

        RowLayout {
            Layout.fillWidth: true
            Text { text: "Final score"; color: pal.windowText; font.pixelSize: 14; Layout.fillWidth: true }
            Text {
                text: (root.s.total || 0).toLocaleString(Qt.locale("en_US"), "f", 0)
                color: pal.highlight; font.pixelSize: 30; font.bold: true; font.family: "monospace"
            }
        }

        Text {
            visible: !!root.s.error
            text: "Scoring error: " + (root.s.error || "")
            color: "#d9534f"; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true }
    }
}
