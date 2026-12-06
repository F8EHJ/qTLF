import QtQuick
import QtQuick.Layouts

// Score window: QSOs, points and multipliers per band, total, multiplier detail
Rectangle {
    id: root
    color: pal.window
    implicitWidth: 300
    implicitHeight: 330
    SystemPalette { id: pal; colorGroup: SystemPalette.Active }
    readonly property var s: contest.score || ({})
    readonly property var md: s.multDetail || ({})
    // contest rules page (same address as "url" in contest.json); "" hides the link
    readonly property string rulesUrl: "https://concours.r-e-f.org/reglements/index.php"
    readonly property string rulesHost: rulesUrl.replace(/^https?:\/\//, "").split("/")[0].replace(/^www\./, "")

    function hm(min) {
        var m = min || 0, h = Math.floor(m / 60), r = m % 60;
        return h + "h" + (r < 10 ? "0" : "") + r;
    }

    ColumnLayout {
        anchors.fill: parent; anchors.margins: 10; spacing: 4
        Text {
            Layout.fillWidth: true
            text: (contest.info.shortName || "") + "  ·  " + (contest.info.mycall || "")
                  + "  ·  dép. " + (contest.info.exch_sent || "?")
            color: pal.windowText; font.bold: true; font.pixelSize: 14
            elide: Text.ElideRight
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
            MouseArea { anchors.fill: parent; acceptedButtons: Qt.NoButton; cursorShape: Qt.PointingHandCursor }
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: "Bande"; color: pal.windowText; font.bold: true; Layout.fillWidth: true }
            Text { text: "QSO";  color: pal.windowText; font.bold: true; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
            Text { text: "Pts";  color: pal.windowText; font.bold: true; Layout.preferredWidth: 50; horizontalAlignment: Text.AlignRight }
            Text { text: "Multi"; color: pal.windowText; font.bold: true; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
        }
        Repeater {
            model: root.s.bands || []
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                opacity: modelData.qsos > 0 ? 1 : 0.4
                Text { text: modelData.band; color: pal.windowText; font.family: "monospace"; Layout.fillWidth: true }
                Text { text: modelData.qsos;   color: pal.windowText; font.family: "monospace"; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
                Text { text: modelData.points; color: pal.windowText; font.family: "monospace"; Layout.preferredWidth: 50; horizontalAlignment: Text.AlignRight }
                Text { text: modelData.mults;  color: pal.windowText; font.family: "monospace"; Layout.preferredWidth: 45; horizontalAlignment: Text.AlignRight }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: pal.mid }
        Text { text: "Score final"; color: pal.windowText }
        Text { text: root.s.total || 0; color: pal.highlight; font.pixelSize: 28; font.bold: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: (root.s.points || 0) + " points x " + (root.s.multipliers || 0) + " multis"
            color: pal.windowText; opacity: 0.7
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: "Dép. " + (root.md.dept || 0) + "  ·  F6REF " + (root.md.ref || 0)
                  + "  ·  DOM/TOM " + (root.md.dom || 0) + "  ·  DXCC " + (root.md.dxcc || 0)
            color: pal.windowText; font.family: "monospace"; font.pixelSize: 11
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: !!root.s.singleOp
            text: "Temps de trafic estimé : " + root.hm(root.s.opMinutes) + " / 28h00 max"
            color: (root.s.opMinutes || 0) > 28 * 60 ? "red" : pal.windowText
            font.pixelSize: 11
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: (root.s.penalty || 0) > 0
            text: "Règle des 10 min : pénalité -" + (root.s.penalty || 0) + " pts"
            color: "red"; font.pixelSize: 11
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: !contest.ctyLoaded || (root.s.unknownCont || 0) > 0 || (root.s.unknownDxcc || 0) > 0
            text: (!contest.ctyLoaded ? "cty.dat non chargé - Contest > Update data files (Ctrl+U). " : "")
                  + ((root.s.unknownCont || 0) > 0 ? (root.s.unknownCont + " QSO DX à continent inconnu (comptés même continent). ") : "")
                  + ((root.s.unknownDxcc || 0) > 0 ? (root.s.unknownDxcc + " DXCC estimés par le préfixe.") : "")
            color: "orange"; font.pixelSize: 11
        }
        Item { Layout.fillHeight: true }
    }
}
