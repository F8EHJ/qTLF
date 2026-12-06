import QtQuick
import QtQuick.Layouts

// Recommended MST frequencies (ICWC rules, IARU band plans).
// The current band is highlighted; on 40 m the IARU region of my station is
// guessed from cty.dat (EU/AF = R1, NA/SA = R2, OC = R3; Asia = R1 or R3).
Rectangle {
    id: root
    color: pal.window
    implicitWidth: 280
    implicitHeight: 360
    SystemPalette { id: pal; colorGroup: SystemPalette.Active }

    readonly property var plan: [
        { band: "160m", range: "1812 - 1828",   region: "" },
        { band: "80m",  range: "3528 - 3550",   region: "" },
        { band: "40m",  range: "7025 - 7040",   region: "R1" },
        { band: "40m",  range: "7028 - 7050",   region: "R2" },
        { band: "40m",  range: "7015 - 7029",   region: "R3" },
        { band: "20m",  range: "14028 - 14050", region: "" },
        { band: "15m",  range: "21028 - 21050", region: "" },
        { band: "10m",  range: "28028 - 28050", region: "" }
    ]

    readonly property string myRegion: {
        var c = contest.myCty || ({});
        if (!contest.ctyLoaded || !c.valid) return "";
        if (c.cont === "EU" || c.cont === "AF") return "R1";
        if (c.cont === "NA" || c.cont === "SA") return "R2";
        if (c.cont === "OC") return "R3";
        return "";
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 3

        Text { text: "Recommended frequencies (kHz)"; color: pal.windowText; font.bold: true; wrapMode: Text.Wrap; Layout.fillWidth: true }

        Repeater {
            model: root.plan
            delegate: Rectangle {
                required property var modelData
                readonly property bool onBand: modelData.band === (contest.currentBand || "")
                readonly property bool mine: modelData.region === "" || root.myRegion === "" || modelData.region === root.myRegion
                Layout.fillWidth: true
                implicitHeight: row.implicitHeight + 4
                color: (onBand && mine) ? pal.highlight : "transparent"
                radius: 3

                RowLayout {
                    id: row
                    anchors.fill: parent
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    Text {
                        text: modelData.band
                        color: (onBand && mine) ? pal.window : pal.windowText
                        font.family: "monospace"
                        font.bold: onBand
                        Layout.preferredWidth: 45
                    }
                    Text {
                        text: modelData.range
                        color: (onBand && mine) ? pal.window : pal.windowText
                        font.family: "monospace"
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: modelData.region
                        color: (onBand && mine) ? pal.window : pal.windowText
                        font.family: "monospace"
                        font.bold: modelData.region !== "" && modelData.region === root.myRegion
                        opacity: (modelData.region === "" || mine) ? 1 : 0.5
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: pal.mid }

        Text {
            text: "40 m: R1 Europe, Africa, Middle East, North Asia - R2 Americas - R3 South/East Asia, Pacific"
            color: pal.windowText; opacity: 0.75; font.pixelSize: 11
            wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Text {
            text: "QRP calling: 7030 ± 0.5 kHz (5 W max)"
            color: pal.windowText; font.pixelSize: 11
            wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Text {
            text: "Speed 20-25 WPM - slow down when asked"
            color: pal.windowText; font.pixelSize: 11
            wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Text {
            visible: !contest.ctyLoaded
            text: "cty.dat not loaded - Contest > Update data files (Ctrl+U). 40 m region not detected."
            color: "red"; font.pixelSize: 11
            wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Text {
            visible: !!contest.ctyLoaded && root.myRegion === ""
            text: "40 m region: check yours (R1 or R3 in Asia)"
            color: pal.windowText; opacity: 0.75; font.pixelSize: 11
            wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true }
    }
}
