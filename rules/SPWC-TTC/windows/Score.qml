
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    color: pal.window
    implicitWidth: 300
    implicitHeight: 390

    SystemPalette {
        id: pal
        colorGroup: SystemPalette.Active
    }

    // contest rules page (same address as "url" in contest.json); "" hides the link
    readonly property string rulesUrl: "https://spcwc.pl/ttc/rules/en"
    readonly property string rulesHost: rulesUrl.replace(/^https?:\/\//, "").split("/")[0].replace(/^www\./, "")

    property var s: contest.score || ({})
    property var stages: s.stages || []

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 5

        Text {
            text: "TTC - Contest Score"
            color: pal.windowText
            font.bold: true
            font.pixelSize: 17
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
            text: "80m / 40m - CW"
            color: pal.windowText
            opacity: 0.7
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: pal.mid
        }

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Stage"
                color: pal.windowText
                font.bold: true
                Layout.fillWidth: true
            }

            Text {
                text: "80m"
                color: pal.windowText
                font.bold: true
                Layout.preferredWidth: 45
                horizontalAlignment: Text.AlignRight
            }

            Text {
                text: "40m"
                color: pal.windowText
                font.bold: true
                Layout.preferredWidth: 45
                horizontalAlignment: Text.AlignRight
            }

            Text {
                text: "Total"
                color: pal.windowText
                font.bold: true
                Layout.preferredWidth: 45
                horizontalAlignment: Text.AlignRight
            }
        }

        Repeater {
            model: 4

            delegate: RowLayout {
                required property int index

                Layout.fillWidth: true

                property var stage:
                    index < root.stages.length
                    ? root.stages[index]
                    : ({})

                property var bands: stage.bands || []

                property int points80:
                    bands.length > 0 ? (bands[0].points || 0) : 0

                property int points40:
                    bands.length > 1 ? (bands[1].points || 0) : 0

                Text {
                    text: "Stage " + (index + 1)
                    color: pal.windowText
                    Layout.fillWidth: true
                }

                Text {
                    text: points80
                    color: pal.windowText
                    font.family: "monospace"
                    Layout.preferredWidth: 45
                    horizontalAlignment: Text.AlignRight
                }

                Text {
                    text: points40
                    color: pal.windowText
                    font.family: "monospace"
                    Layout.preferredWidth: 45
                    horizontalAlignment: Text.AlignRight
                }

                Text {
                    text: points80 + points40
                    color: pal.windowText
                    font.family: "monospace"
                    Layout.preferredWidth: 45
                    horizontalAlignment: Text.AlignRight
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: pal.mid
        }

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Total points"
                color: pal.windowText
                font.bold: true
                Layout.fillWidth: true
            }

            Text {
                text: root.s.points || 0
                color: pal.windowText
                font.bold: true
                font.family: "monospace"
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Unique callsigns"
                color: pal.windowText
                font.bold: true
                Layout.fillWidth: true
            }

            Text {
                text: root.s.multipliers || 0
                color: pal.windowText
                font.bold: true
                font.family: "monospace"
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: pal.mid
        }

        Text {
            text: "FINAL SCORE"
            color: pal.windowText
            font.bold: true
            font.pixelSize: 13
        }

        Text {
            text: root.s.total || 0
            color: pal.highlight
            font.pixelSize: 34
            font.bold: true
        }

        Text {
            text: (root.s.points || 0)
                  + " points x "
                  + (root.s.multipliers || 0)
                  + " multipliers"
            color: pal.windowText
            opacity: 0.7
            font.pixelSize: 11
        }

        Item {
            Layout.fillHeight: true
        }
    }

    Connections {
        target: contest

        function onUpdated() {
            root.s = contest.score || ({})
            root.stages = root.s.stages || []
        }
    }
}

