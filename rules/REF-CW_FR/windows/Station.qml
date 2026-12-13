import QtQuick
import QtQuick.Layouts

// Station window: information on the callsign being typed (first name and department from
// annuaire-REF.csv, country, points this QSO would give, new multiplier, dupe, bands worked).
// When the Call field is empty and an exchange is typed: every FRENCH station already worked
// with that exchange (department), with its bands.
// NOTE: needs contest.entryExch (exchange being typed), which is NOT in the documented
// API (C.5): until qTLF provides it, this part simply stays hidden.
Rectangle {
    id: root
    color: pal.window
    implicitWidth: 280
    implicitHeight: 300
    SystemPalette { id: pal; colorGroup: SystemPalette.Active }

    readonly property string call: (contest.entryCall || "").toUpperCase()
    readonly property var ci: contest.callInfo || ({})
    readonly property var cty: ci.cty || ({})
    readonly property var est: estimate(call, ci, contest.currentBand, contest.score)

    readonly property string exch: String(contest.entryExch || "").trim().toUpperCase()
    readonly property bool exchMode: call === "" && exch !== ""
    readonly property var byExch: exchMode ? workedWithExch(exch, contest.qsos || [], contest.info || ({})) : []
    readonly property int maxRows: 25

    // same rule as qTLF's dupes: /P /M /MM /AM /QRP ignored, prefixes kept
    function stationCall(c) {
        return String(c || "").toUpperCase().replace(/(\/(P|M|MM|AM|QRP))+$/, "");
    }
    // French station: same rule as isFrenchEntity() in scoring.js (cty.dat entity: France,
    // Corsica, DOM/TOM); without cty.dat data, the prefix of the callsign (F..., TK...).
    readonly property var frAdif: ({ 227: 1, 214: 1, 79: 1, 84: 1, 63: 1, 453: 1, 169: 1, 516: 1, 213: 1, 175: 1,
                                     508: 1, 509: 1, 36: 1, 162: 1, 512: 1, 298: 1, 41: 1, 131: 1, 10: 1, 99: 1,
                                     124: 1, 276: 1, 277: 1 })
    readonly property var frNames: /France|Corsica|Guadeloupe|Martinique|French|Reunion|Mayotte|Barthelemy|St\. Martin|Polynesia|Austral|Marquesas|Clipperton|Caledonia|Chesterfield|Wallis|Crozet|Kerguelen|Amsterdam|Glorioso|Juan de Nova|Tromelin|Miquelon/i
    function isFrench(q) {
        var d = q.dxcc;
        if (d !== undefined && d !== null && d !== "") {
            if (!isNaN(Number(d))) return !!frAdif[Number(d)];
            if (/^(F[A-Z]?(\/[A-Z])?|TK)$/i.test(String(d))) return true;
        }
        if (q.country) return frNames.test(q.country);
        // no cty.dat: prefix of the callsign (EA8/F5ABC -> EA8, F5ABC/P -> F5ABC)
        var parts = stationCall(q.call).split("/");
        var pfx = parts[0];
        if (parts.length > 1 && parts[0].length > parts[1].length) pfx = parts[1];
        return /^(F|TK)/.test(pfx);
    }

    // French stations worked with exchange e (valid QSOs only), bands in contest order, sorted by call
    function workedWithExch(e, qsos, info) {
        var order = info.bands || [];
        var map = {};
        for (var i = 0; i < qsos.length; i++) {
            var q = qsos[i];
            if (q.error) continue;
            if (!isFrench(q)) continue;
            if (String(q.exch_r || "").trim().toUpperCase() !== e) continue;
            var c = stationCall(q.call);
            if (!map[c]) map[c] = {};
            map[c][q.band] = true;
        }
        var list = [];
        for (var k in map) {
            var b = [];
            for (var j = 0; j < order.length; j++) if (map[k][order[j]]) b.push(order[j]);
            for (var x in map[k]) if (order.indexOf(x) < 0) b.push(x);
            list.push({ call: k, bands: b });
        }
        list.sort(function (a, z) { return a.call < z.call ? -1 : (a.call > z.call ? 1 : 0); });
        return list;
    }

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
            text: root.call !== "" ? root.call : (root.exchMode ? ("Dép. " + root.exch) : "Station en cours")
            color: pal.windowText; font.bold: true; font.pixelSize: 18; elide: Text.ElideRight
            opacity: (root.call !== "" || root.exchMode) ? 1 : 0.5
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
        // ---- exchange typed, Call empty: stations already worked with this exchange ----
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: root.exchMode
            text: root.byExch.length === 0 ? "Aucune station française contactée avec ce département"
                  : (root.byExch.length + (root.byExch.length > 1 ? " stations françaises contactées" : " station française contactée"))
            color: pal.windowText; opacity: 0.7; font.pixelSize: 12
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: pal.mid; visible: root.exchMode && root.byExch.length > 0 }
        Repeater {
            model: root.exchMode ? root.byExch.slice(0, root.maxRows) : []
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 8
                Text {
                    text: modelData.call
                    color: pal.windowText; font.family: "monospace"; font.bold: true
                    Layout.fillWidth: true; elide: Text.ElideRight
                }
                Text {
                    text: modelData.bands.join(" ")
                    color: pal.windowText; font.family: "monospace"; font.pixelSize: 11
                    horizontalAlignment: Text.AlignRight
                }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: root.exchMode && root.byExch.length > root.maxRows
            text: "... et " + (root.byExch.length - root.maxRows) + " autres"
            color: pal.windowText; opacity: 0.6; font.pixelSize: 11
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
