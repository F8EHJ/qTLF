import QtQuick
import QtQuick.Layouts

// Station window: information on the callsign being typed (first name and department from
// annuaire-REF.csv, country, points this QSO would give, new multiplier, dupe, bands worked)
Rectangle {
    id: root
    color: pal.window
    implicitWidth: 280
    implicitHeight: 230
    SystemPalette { id: pal; colorGroup: SystemPalette.Active }

    readonly property string call: (contest.entryCall || "").toUpperCase()
    readonly property var ci: contest.callInfo || ({})
    readonly property var cty: ci.cty || ({})
    readonly property var est: estimate(call, ci, contest.currentBand, contest.score)

    readonly property var domCont: ({ FG: "NA", FM: "NA", FY: "SA", FR: "AF", FH: "AF", FJ: "NA", FS: "NA", FP: "NA",
                                      FO: "OC", FK: "OC", FW: "OC", FT: "AF", FZ: "AF" })

    // same rules as scoring.js (kept in sync by hand)
    function myCont() {
        var e = String((contest.info && contest.info.exch_sent) || "").toUpperCase();
        if (domCont[e] !== undefined) return domCont[e];
        return "EU";
    }
    function estimate(c, info, band, sc) {
        var r = { pts: 0, key: "", what: "", ok: false };
        if (c === "") return r;
        var me = myCont();
        var dep = String(info.departement || "").toUpperCase();
        var cy = info.cty || ({});
        var pfx = String(cy.prefix || "").toUpperCase();
        if (/\/MM$/.test(c)) { r.pts = 3; r.what = "Maritime mobile"; r.ok = true; return r; }
        if (dep !== "") {
            var cont = domCont[dep] !== undefined ? domCont[dep] : "EU";
            r.key = dep === "FZ" ? "FT" : dep;
            r.pts = cont === me ? 6 : 15;
            r.what = dep === "00" ? "Station officielle du REF" : "Station française";
            r.ok = true;
        } else if (cy.valid) {
            var p2 = pfx.substring(0, 2);
            if (pfx === "F" || pfx === "TK") {
                r.pts = 6; r.what = "Station française (dép. à demander)"; r.ok = true;
            } else if (domCont[p2] !== undefined) {
                r.key = p2; r.pts = domCont[p2] === me ? 6 : 15; r.what = "DOM/TOM"; r.ok = true;
            } else {
                r.key = "DX:" + (cy.country || pfx);
                r.pts = (cy.cont || me) === me ? 1 : 2; r.what = "Étranger (n° de série)"; r.ok = true;
            }
        } else {
            r.what = "Inconnu (pas dans l'annuaire, cty.dat absent)";
        }
        if (r.key !== "") {
            var bl = (sc && sc.bands) || [];
            r.newMult = true;
            for (var i = 0; i < bl.length; i++)
                if (bl[i].band === band && (bl[i].multList || []).indexOf(r.key) >= 0) r.newMult = false;
        }
        return r;
    }

    ColumnLayout {
        anchors.fill: parent; anchors.margins: 10; spacing: 4
        Text {
            Layout.fillWidth: true
            text: root.call !== "" ? root.call : "Station en cours"
            color: pal.windowText; font.bold: true; font.pixelSize: 18; elide: Text.ElideRight
            opacity: root.call !== "" ? 1 : 0.5
        }
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight
            visible: root.call !== ""
            text: !!root.ci.known ? ("Prénom : " + (root.ci.prenom || "-") + "   ·   Dép. : " + (root.ci.departement || "-"))
                                  : "Absent de l'annuaire REF"
            color: pal.windowText; font.pixelSize: 14
        }
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight
            visible: root.call !== "" && !!root.cty.valid
            text: (root.cty.country || "") + "  ·  " + (root.cty.cont || "") + "  ·  " + (root.cty.prefix || "")
            color: pal.windowText; opacity: 0.7
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: root.call !== ""
            text: root.est.what
            color: pal.windowText; opacity: 0.7; font.pixelSize: 11
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: pal.mid; visible: root.call !== "" }
        RowLayout {
            Layout.fillWidth: true
            visible: root.call !== ""
            Text {
                text: !!root.ci.dupe ? "DUPE" : (root.est.ok ? ("+" + root.est.pts + " pts") : "? pts")
                color: !!root.ci.dupe ? "red" : pal.highlight
                font.pixelSize: 24; font.bold: true
            }
            Text {
                Layout.fillWidth: true
                visible: !root.ci.dupe && !!root.est.newMult
                text: "NOUVEAU MULTI " + String(root.est.key).replace(/^DX:/, "")
                color: "green"; font.bold: true; elide: Text.ElideRight
                horizontalAlignment: Text.AlignRight
            }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: root.call !== ""
            text: "Déjà contacté sur : " + (((root.ci.workedBands || []).length > 0) ? root.ci.workedBands.join(" ") : "-")
            color: pal.windowText; font.family: "monospace"; font.pixelSize: 11
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: !contest.ctyLoaded
            text: "cty.dat non chargé - Contest > Update data files (Ctrl+U)"
            color: "orange"; font.pixelSize: 11
        }
        Item { Layout.fillHeight: true }
    }
}
