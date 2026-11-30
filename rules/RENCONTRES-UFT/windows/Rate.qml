import QtQuick
import QtQuick.Layouts

// Rate window — the same file in every contest folder (copy it unchanged into a new contest and
// add { "id": "rate", "title": "Rate", "qml": "windows/Rate.qml", "area": "bottom" } to "windows").
// It needs nothing from scoring.js: everything is computed here from contest.qsos and the
// contest periods (contest.info.start / end).
//
// Cumulative number of valid QSOs (no generic error: DUPE, OUT OF PERIOD… are not counted),
// sampled every 15 minutes from the start to the end of the contest.
// Buttons: Current (band of the entry line), one per contest band, All — each shows / hides its
// curve, several at the same time. Below: time between the last two logged QSOs (dupes included:
// it is the operator's pace).
// Without periods in contest.json: from the hour of the first QSO, at least 24 h.
Rectangle {
    id: root
    color: pal.window
    implicitWidth: 340
    implicitHeight: 320

    SystemPalette { id: pal; colorGroup: SystemPalette.Active }

    readonly property int slotMin: 15
    readonly property var bandNames: (contest.info || {}).bands || []
    readonly property var keys: ["current"].concat(bandNames).concat(["all"])
    property var selected: ({ "current": true, "all": true })

    // computed by recompute()
    property double startMs: NaN
    property int nSlots: 96
    property var perBand: ({})          // band -> QSOs per slot
    property var allSlots: []
    property int lastSlot: -1           // slot of the last counted QSO (the curves stop there)
    property int gapSec: -1             // seconds between the last two QSOs, -1 = n/a
    property bool fromPeriods: true

    readonly property var bandColors: ({
        "160m": "#8e44ad", "80m": "#c0392b", "60m": "#d35400", "40m": "#e67e22", "30m": "#b7950b",
        "20m": "#27ae60", "17m": "#1e8449", "15m": "#2980b9", "12m": "#1f618d", "10m": "#16a085",
        "6m": "#7d3c98", "4m": "#a04000", "2m": "#c2185b", "70cm": "#5d6d7e", "23cm": "#34495e"
    })
    readonly property var spareColors: ["#8e44ad", "#c0392b", "#e67e22", "#27ae60", "#2980b9", "#16a085", "#c2185b"]

    function label(key) {
        if (key === "current") return "Current" + (contest.currentBand ? " (" + contest.currentBand + ")" : "");
        if (key === "all") return "All";
        return key;
    }

    function colorOf(key) {
        if (key === "current") return pal.highlight;
        if (key === "all") return pal.windowText;
        if (bandColors[key]) return bandColors[key];
        var i = bandNames.indexOf(key);
        return spareColors[(i < 0 ? 0 : i) % spareColors.length];
    }

    function rgba(c, a) {
        var col = Qt.lighter(c, 1.0);
        return "rgba(" + Math.round(col.r * 255) + "," + Math.round(col.g * 255) + "," +
               Math.round(col.b * 255) + "," + a + ")";
    }

    function dataOf(key) {
        var src;
        if (key === "all") src = allSlots;
        else if (key === "current") src = perBand[contest.currentBand] || [];
        else src = perBand[key] || [];
        var out = [], sum = 0;
        for (var i = 0; i <= lastSlot && i < nSlots; i++) { sum += src[i] || 0; out.push(sum); }
        return out;
    }

    function toggle(key) {
        var n = {};
        for (var k in selected) n[k] = selected[k];
        n[key] = !n[key];
        selected = n;
        chart.requestPaint();
    }

    function recompute() {
        var info = contest.info || {};
        var list = contest.qsos || [];
        var times = [];                                  // every logged QSO (pace)
        for (var i = 0; i < list.length; i++) {
            var t = Date.parse(list[i].datetime);
            if (!isNaN(t)) times.push(t);
        }
        times.sort(function (a, b) { return a - b; });
        gapSec = times.length >= 2 ? Math.round((times[times.length - 1] - times[times.length - 2]) / 1000) : -1;

        // time axis: the contest periods, else from the hour of the first QSO (24 h minimum)
        var st = Date.parse(info.start || ""), en = Date.parse(info.end || "");
        fromPeriods = !isNaN(st) && !isNaN(en) && en > st;
        if (!fromPeriods) {
            st = times.length ? Math.floor(times[0] / 3600000) * 3600000 : NaN;
            en = isNaN(st) ? NaN : Math.max(st + 24 * 3600000, Math.ceil((times[times.length - 1] + 1) / 3600000) * 3600000);
        }
        startMs = st;
        nSlots = isNaN(st) ? 96 : Math.max(1, Math.ceil((en - st) / (slotMin * 60000)));

        var pb = {}, all = [], last = -1;
        for (var s = 0; s < nSlots; s++) all.push(0);
        for (var b = 0; b < bandNames.length; b++) {
            var a = [];
            for (var s2 = 0; s2 < nSlots; s2++) a.push(0);
            pb[bandNames[b]] = a;
        }
        if (!isNaN(st)) {
            for (var q = 0; q < list.length; q++) {
                var qso = list[q];
                if (qso.error) continue;                 // DUPE, OUT OF PERIOD, BAD EXCH…: not counted
                var tq = Date.parse(qso.datetime);
                if (isNaN(tq)) continue;
                var h = Math.floor((tq - st) / (slotMin * 60000));
                if (h < 0 || h >= nSlots) continue;
                all[h]++;
                if (pb[qso.band]) pb[qso.band][h]++;
                if (h > last) last = h;
            }
        }
        perBand = pb;
        allSlots = all;
        lastSlot = last;
        chart.requestPaint();
    }

    function gapText() {
        if (gapSec < 0) return "—";
        var m = Math.floor(gapSec / 60), sec = gapSec % 60;
        return m + " min " + (sec < 10 ? "0" : "") + sec + " s";
    }

    Connections {
        target: contest
        function onUpdated() { root.recompute() }
        function onCurrentBandChanged() { root.recompute() }
    }
    Component.onCompleted: recompute()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 4

        Text {
            Layout.fillWidth: true
            text: "Rate — cumulative QSOs (15 min steps)"
            color: pal.windowText
            font.bold: true
            elide: Text.ElideRight
        }

        // ---- Band buttons (bold outline when selected) ------------------------
        Flow {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: root.keys
                delegate: Rectangle {
                    id: btn
                    required property var modelData
                    readonly property bool on: !!root.selected[modelData]
                    readonly property color c: root.colorOf(modelData)
                    width: btnRow.implicitWidth + 16
                    height: btnText.implicitHeight + 8
                    radius: 4
                    color: "transparent"
                    border.width: on ? 2 : 1
                    border.color: on ? pal.windowText : pal.mid
                    Row {
                        id: btnRow
                        anchors.centerIn: parent
                        spacing: 4
                        Rectangle {
                            width: 8; height: 8; radius: 4
                            anchors.verticalCenter: parent.verticalCenter
                            color: btn.c
                            visible: btn.on
                        }
                        Text {
                            id: btnText
                            text: root.label(btn.modelData)
                            color: pal.windowText
                            opacity: btn.on ? 1 : 0.6
                            font.pixelSize: 11
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.toggle(btn.modelData)
                    }
                }
            }
        }

        // ---- Time since the previous QSO ----------------------------------------
        RowLayout {
            Layout.fillWidth: true
            Text { text: "Time since previous QSO"; color: pal.windowText; Layout.fillWidth: true; elide: Text.ElideRight }
            Text { text: root.gapText(); color: pal.windowText; font.family: "monospace"; font.bold: true }
        }

        Text {
            Layout.fillWidth: true
            visible: !root.fromPeriods
            text: isNaN(root.startMs) ? "No contest period defined and no QSO yet: no rate data."
                                      : "No contest period defined: axis from the first QSO."
            color: pal.windowText
            opacity: 0.7
            wrapMode: Text.WordWrap
        }

        // ---- Chart: cumulative QSOs, 15-minute steps ------------------------------------
        Canvas {
            id: chart
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 100

            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            // Curve through the end of each 15-min slot (from 0 at the start), optional fill
            function drawCurve(ctx, data, left, top, cw, ch, ymax, stroke, width, fill) {
                var n = data.length, bw = cw / root.nSlots;
                if (n === 0) return;
                function px(i) { return left + (i + 1) * bw; }
                function py(v) { return top + ch - Math.min(v, ymax) / ymax * ch; }
                if (fill) {
                    ctx.beginPath();
                    ctx.moveTo(left, top + ch);
                    for (var i = 0; i < n; i++) ctx.lineTo(px(i), py(data[i]));
                    ctx.lineTo(px(n - 1), top + ch);
                    ctx.closePath();
                    ctx.fillStyle = fill;
                    ctx.fill();
                }
                ctx.beginPath();
                ctx.moveTo(left, top + ch);
                for (var k = 0; k < n; k++) ctx.lineTo(px(k), py(data[k]));
                ctx.strokeStyle = stroke;
                ctx.lineWidth = width;
                ctx.lineJoin = "round";
                ctx.stroke();
            }

            onPaint: {
                var ctx = getContext("2d");
                ctx.reset();
                var W = width, H = height;
                var left = 30, bottom = 16, top = 4, right = 4;
                var cw = W - left - right, ch = H - top - bottom;
                if (cw <= 10 || ch <= 10) return;

                var n = root.nSlots;
                var series = [], max = 0;
                for (var i = 0; i < root.keys.length; i++) {
                    var key = root.keys[i];
                    if (!root.selected[key]) continue;
                    var d = root.dataOf(key);
                    for (var h = 0; h < d.length; h++) if (d[h] > max) max = d[h];
                    series.push({ key: key, data: d });
                }
                // Nice scale: about 5 grid lines (1, 2, 5 x 10^k)
                var raw = Math.max(1, max / 5), mag = Math.pow(10, Math.floor(Math.log(raw) / Math.LN10));
                var step = raw <= mag ? mag : raw <= 2 * mag ? 2 * mag : raw <= 5 * mag ? 5 * mag : 10 * mag;
                var ymax = Math.max(step, Math.ceil(max / step) * step);

                var txt = root.rgba(pal.windowText, 0.75);
                ctx.font = "9px monospace";
                ctx.lineWidth = 1;

                // Grid + y labels (cumulative QSOs)
                ctx.textAlign = "right";
                for (var y = 0; y <= ymax; y += step) {
                    var gy = top + ch - (y / ymax) * ch;
                    ctx.strokeStyle = root.rgba(pal.windowText, 0.12);
                    ctx.beginPath(); ctx.moveTo(left, gy + 0.5); ctx.lineTo(left + cw, gy + 0.5); ctx.stroke();
                    ctx.fillStyle = txt;
                    ctx.fillText(String(y), left - 3, gy + 3);
                }

                // X axis (UTC): midnight separator; hour labels every 1, 2, 3 or 6 h by length
                var perHour = 60 / root.slotMin;
                var bw = cw / n;
                var hours = n / perHour;
                var every = hours <= 6 ? 1 : hours <= 12 ? 2 : hours <= 24 ? 3 : 6;
                var h0 = isNaN(root.startMs) ? 0 : new Date(root.startMs).getUTCHours();
                ctx.textAlign = "center";
                for (var t = 0; t <= n; t += perHour) {
                    var hod = (h0 + t / perHour) % 24, gx = left + t * bw;
                    if (hod === 0 && t > 0 && t < n) {
                        ctx.strokeStyle = root.rgba(pal.windowText, 0.35);
                        ctx.lineWidth = 1;
                        ctx.beginPath(); ctx.moveTo(gx + 0.5, top); ctx.lineTo(gx + 0.5, top + ch); ctx.stroke();
                    }
                    if (hod % every === 0 && t < n) {
                        ctx.fillStyle = txt;
                        ctx.fillText((hod < 10 ? "0" : "") + hod, gx, H - 4);
                    }
                }

                // "all" first (filled), bands next, "current" last (on top)
                var order = ["all"].concat(root.bandNames).concat(["current"]);
                for (var o = 0; o < order.length; o++) {
                    for (var s2 = 0; s2 < series.length; s2++) {
                        if (series[s2].key !== order[o]) continue;
                        var k2 = series[s2].key, c = root.colorOf(k2);
                        if (k2 === "all")
                            drawCurve(ctx, series[s2].data, left, top, cw, ch, ymax,
                                      root.rgba(c, 0.9), 1.5, root.rgba(c, 0.07));
                        else if (k2 === "current")
                            drawCurve(ctx, series[s2].data, left, top, cw, ch, ymax,
                                      root.rgba(c, 1), 2, root.rgba(c, 0.15));
                        else
                            drawCurve(ctx, series[s2].data, left, top, cw, ch, ymax,
                                      root.rgba(c, 1), 1.2, "");
                    }
                }

                ctx.strokeStyle = root.rgba(pal.windowText, 0.5);
                ctx.lineWidth = 1;
                ctx.beginPath(); ctx.moveTo(left, top + ch + 0.5); ctx.lineTo(left + cw, top + ch + 0.5); ctx.stroke();
            }
        }
    }
}
