// ICWC Medium Speed Test (MST) - scoring for qTLF
//
// Each MST session (Mon 1300Z, Mon 1900Z, Tue 0300Z) is an independent contest:
//   - 1 point per valid QSO
//   - a station counts only once per band IN THE SESSION
//   - session score = QSO points x unique callsigns worked in the session
//
// contest.json uses "dupe": "none" because qTLF cannot reset dupes at each period:
// the per-session / per-band dupe check is done here and shown as status "DUPE".
// The status bar and CLAIMED-SCORE show the LATEST session that has QSOs
// (scores are reported per session to 3830scores.com).
// Country data (cty.dat) is not used for the score: works with or without it.

var DAYS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];

function pad2(n) { return (n < 10 ? "0" : "") + n; }

function score(qsos, contest) {
    var periods = contest.periods || [];
    var sessions = [];
    var i;

    for (i = 0; i < periods.length; i++) {
        var st = Date.parse(periods[i].start);
        var en = Date.parse(periods[i].end);
        var d = new Date(st);
        sessions.push({
            index: i,
            label: DAYS[d.getUTCDay()] + " " + pad2(d.getUTCHours()) + pad2(d.getUTCMinutes()) + "Z",
            startMs: st, endMs: en,
            qsos: 0, points: 0, first: 0, last: 0,
            worked: {},          // "band|call" already counted in this session
            calls: {},           // unique callsigns of the session (multiplier)
            bands: qtlf.perBand(contest, function (b) {
                return { band: b, qsos: 0, points: 0, calls: {} };
            })
        });
    }

    var status = {};
    var dupes = 0, outside = 0;

    qsos.forEach(function (q) {
        var t = Date.parse(q.datetime);
        var s = null;
        for (var k = 0; k < sessions.length; k++) {
            if (t >= sessions[k].startMs && t < sessions[k].endMs) { s = sessions[k]; break; }
        }
        if (!s) { outside++; return; }            // OUT OF PERIOD (already flagged by qTLF)

        // Operating time: first to last QSO logged in the session
        s.qsos++;
        if (!s.first || t < s.first) s.first = t;
        if (t > s.last) s.last = t;

        var b = s.bands[q.band];
        if (b) b.qsos++;
        if (q.error || !b) return;                // generic error from qTLF: 0 point

        var call = qtlf.stationCall(String(q.call || "").toUpperCase());
        var key = q.band + "|" + call;
        if (s.worked[key]) {                      // same station, same band, same session
            status[q.id] = "DUPE";
            dupes++;
            return;
        }
        s.worked[key] = true;
        s.points++;
        b.points++;
        b.calls[call] = true;
        s.calls[call] = true;
    });

    // Build plain output objects for the windows
    var out = [];
    var current = -1, totalMinutes = 0;
    var parts = [];

    sessions.forEach(function (s) {
        var nCalls = qtlf.count(s.calls);
        var minutes = s.qsos > 0 ? Math.round((s.last - s.first) / 60000) : 0;
        var bandList = [];
        contest.bands.forEach(function (name) {
            var b = s.bands[name];
            bandList.push({ band: name, qsos: b.qsos, points: b.points, calls: qtlf.count(b.calls) });
        });
        out.push({
            index: s.index, label: s.label,
            qsos: s.qsos, points: s.points, calls: nCalls,
            score: s.points * nCalls, minutes: minutes,
            bands: bandList
        });
        totalMinutes += minutes;
        if (s.qsos > 0) {
            current = s.index;
            parts.push(s.label + ": " + s.points + "x" + nCalls + "=" + (s.points * nCalls));
        }
    });

    var cur = current >= 0 ? out[current] : { points: 0, calls: 0, score: 0 };

    return {
        points: cur.points,
        multipliers: cur.calls,
        total: cur.score,
        summary: parts.length ? parts.join("  |  ") : "No QSO in an MST session",
        status: status,
        sessions: out,
        current: current,
        dupes: dupes,
        outside: outside,
        totalMinutes: totalMinutes
    };
}
