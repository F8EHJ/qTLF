// REF-CW - Championnat de France HF CW (Coupe du REF), 80-10 m
// Scoring for a FRENCH station (metropolitan or DOM/TOM).
//
// Station type is read from the received exchange (works without cty.dat):
//   01..95, 2A, 2B, 00 (F6REF)  -> French metropolitan station, continent EU
//   FG FM FY FR FH FJ FS FP FO FK FW FT (FZ = FT)  -> French DOM/TOM station, continent from table
//   3 or 4 digits (serial, 000 allowed)            -> foreign station (continent from cty.dat)
//   callsign ending with /MM                       -> maritime mobile: 3 points, no multiplier
// Points: French same continent 6, French other continent 15,
//         foreign same continent 1, foreign other continent 2, /MM 3.
// Multipliers (per band): departments, 00, DOM/TOM prefixes, DXCC entities except F, TK, DOM/TOM.
// Without cty.dat: unknown continent = same continent (counted in unknownCont),
//                  DXCC approximated by the callsign prefix (counted in unknownDxcc).
// 10-minute rule (MULTI-OP + ONE transmitter): QSO on a new band less than 10 min after the
//   previous band change -> status "10 MIN", 0 point, no multiplier, penalty 5 x its points.

var DOM_CONT = { FG: "NA", FM: "NA", FY: "SA", FR: "AF", FH: "AF", FJ: "NA", FS: "NA", FP: "NA",
                 FO: "OC", FK: "OC", FW: "OC", FT: "AF", FZ: "AF" };

// ADIF numbers of France, Corsica and all French overseas DXCC entities
var FR_ADIF = { 227: 1, 214: 1, 79: 1, 84: 1, 63: 1, 453: 1, 169: 1, 516: 1, 213: 1, 175: 1,
                508: 1, 509: 1, 36: 1, 162: 1, 512: 1, 298: 1, 41: 1, 131: 1, 10: 1, 99: 1,
                124: 1, 276: 1, 277: 1 };
var FR_NAMES = /France|Corsica|Guadeloupe|Martinique|French|Reunion|Mayotte|Barthelemy|St\. Martin|Polynesia|Austral|Marquesas|Clipperton|Caledonia|Chesterfield|Wallis|Crozet|Kerguelen|Amsterdam|Glorioso|Juan de Nova|Tromelin|Miquelon/i;

function classify(exch) {
    var e = String(exch || "").toUpperCase().replace(/\s/g, "");
    if (/^([0-9]{2}|2A|2B)$/.test(e)) return { kind: "FR", code: e, cont: "EU" };
    if (DOM_CONT.hasOwnProperty(e)) return { kind: "DOM", code: (e === "FZ" ? "FT" : e), cont: DOM_CONT[e] };
    if (/^[0-9]{3,4}$/.test(e)) return { kind: "DX", code: e, cont: "" };
    return { kind: "?", code: e, cont: "" };
}

function isFrenchEntity(q) {
    var d = q.dxcc;
    if (d !== undefined && d !== null && d !== "") {
        if (!isNaN(Number(d))) return !!FR_ADIF[Number(d)];
        if (/^(F[A-Z]?(\/[A-Z])?|TK)$/i.test(String(d))) return true;
    }
    return FR_NAMES.test(q.country || "");
}

function score(qsos, contest) {
    var mine = classify(contest.exch_sent);
    var myCont = (mine.kind === "FR" || mine.kind === "DOM") ? mine.cont
                 : ((contest.my && contest.my.cont) || "EU");
    var f = contest.fields || {};
    var multiOp = f["CATEGORY-OPERATOR"] === "MULTI-OP";
    var tenMin = multiOp && f["CATEGORY-TRANSMITTER"] === "ONE";

    var bands = qtlf.perBand(contest, function (b) {
        return { band: b, qsos: 0, valid: 0, points: 0, mults: {}, dept: 0, ref: 0, dom: 0, dxcc: 0 };
    });
    var points = 0, penalty = 0, status = {};
    var unknownCont = 0, unknownDxcc = 0, mm = 0;
    var curBand = "", lastChange = 0;
    var opMs = 0, prevT = null;

    qsos.forEach(function (q) {
        var b = bands[q.band];
        if (!b) return;
        b.qsos++;
        var t = Date.parse(q.datetime);
        // operating time estimate: gaps shorter than 60 min count as operating time
        if (prevT !== null && t - prevT < 3600000) opMs += t - prevT;
        prevT = t;
        if (q.error) return;                         // already checked by qTLF

        var c = classify(q.exch_r);
        var call = String(q.call || "").toUpperCase();
        var pts = 0, key = "", type = "";
        if (/\/MM$/.test(call)) {
            pts = 3; mm++;
        } else if (c.kind === "FR" || c.kind === "DOM") {
            pts = (c.cont === myCont) ? 6 : 15;
            key = c.code;
            type = c.kind === "DOM" ? "dom" : (c.code === "00" ? "ref" : "dept");
        } else if (c.kind === "DX") {
            var cont = q.cont || "";
            if (!cont) { unknownCont++; cont = myCont; }
            pts = (cont === myCont) ? 1 : 2;
            var ent = q.country || q.dxcc || "";
            if (ent) {
                if (!isFrenchEntity(q)) key = "DX:" + ent;
            } else {
                var m = qtlf.baseCall(call).match(/^[0-9]?[A-Z]+/);
                var pfx = m ? m[0] : "";
                if (pfx && !/^(F|TK)/.test(pfx)) { key = "DX:" + pfx; unknownDxcc++; }
            }
            if (key) type = "dxcc";
        }

        if (tenMin) {
            if (curBand === "") { curBand = q.band; lastChange = t; }
            else if (q.band !== curBand) {
                if (t - lastChange < 600000) { status[q.id] = "10 MIN"; penalty += 5 * pts; return; }
                curBand = q.band; lastChange = t;
            }
        }

        b.valid++;
        b.points += pts;
        points += pts;
        if (key && !b.mults[key]) { b.mults[key] = true; b[type]++; }
    });

    var list = [], mults = 0, tot = { dept: 0, ref: 0, dom: 0, dxcc: 0 };
    contest.bands.forEach(function (name) {
        var b = bands[name], n = qtlf.count(b.mults);
        mults += n;
        tot.dept += b.dept; tot.ref += b.ref; tot.dom += b.dom; tot.dxcc += b.dxcc;
        list.push({ band: name, qsos: b.qsos, valid: b.valid, points: b.points, mults: n,
                    dept: b.dept, ref: b.ref, dom: b.dom, dxcc: b.dxcc,
                    multList: Object.keys(b.mults).sort() });
    });

    var net = Math.max(0, points - penalty);
    return {
        points: net, multipliers: mults, total: net * mults,
        rawPoints: points, penalty: penalty, status: status, bands: list,
        multDetail: tot, myCont: myCont, mm: mm,
        unknownCont: unknownCont, unknownDxcc: unknownDxcc,
        singleOp: !multiOp, tenMinRule: tenMin, opMinutes: Math.round(opMs / 60000)
    };
}
