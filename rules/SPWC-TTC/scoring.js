
function score(qsos, contest) {
    var bandStats = qtlf.perBand(contest, function (band) {
        return {
            band: band,
            qsos: 0,
            points: 0,
            mults: {}
        };
    });

    var stageNames = [
        "Stage I",
        "Stage II",
        "Stage III",
        "Stage IV"
    ];

    var stages = [];

    for (var i = 0; i < 4; i++) {
        var stageBands = {};

        contest.bands.forEach(function (band) {
            stageBands[band] = {
                band: band,
                qsos: 0,
                points: 0
            };
        });

        stages.push({
            stage: i + 1,
            label: stageNames[i],
            bands: contest.bands.map(function (band) {
                return stageBands[band];
            }),
            _bands: stageBands
        });
    }

    var worked = {};
    var status = {};

    var points = 0;
    var validQsos = 0;

    var startTime = Date.parse(contest.start);

    qsos.forEach(function (q) {
        var b = bandStats[q.band];

        if (!b) return;

        b.qsos++;

        // Generic qTLF errors are never overridden.
        if (q.error) return;

        // Determine the stage from the UTC timestamp.
        var qTime = Date.parse(q.datetime);

        if (isNaN(qTime) || isNaN(startTime)) return;

        var elapsed = qTime - startTime;

        var stageIndex = Math.floor(elapsed / 900000);

        if (stageIndex < 0 || stageIndex >= 4) return;

        var stage = stages[stageIndex];
        var stageBand = stage._bands[q.band];

        if (!stageBand) return;

        stageBand.qsos++;

        // Normalize the callsign using the qTLF dupe helper.
        var call = qtlf.stationCall(q.call).toUpperCase();

        if (!call) return;

        // A station may be worked once per band per stage.
        var dupeKey = call + "|" + q.band + "|" + stageIndex;

        if (worked[dupeKey]) {
            status[q.id] = "DUPE " + stageNames[stageIndex];
            return;
        }

        worked[dupeKey] = true;

        // One point for each valid QSO.
        var pts = 1;

        b.points += pts;
        stageBand.points += pts;

        points += pts;
        validQsos++;

        // Global multiplier: each callsign counts only once.
        b.mults[call] = true;
    });

    // Count unique callsigns across all bands and stages.
    var uniqueCalls = {};

    Object.keys(bandStats).forEach(function (band) {
        Object.keys(bandStats[band].mults).forEach(function (call) {
            uniqueCalls[call] = true;
        });
    });

    var multipliers = qtlf.count(uniqueCalls);

    // Build the band summary.
    var bands = [];

    contest.bands.forEach(function (band) {
        var b = bandStats[band];

        bands.push({
            band: band,
            qsos: b.qsos,
            points: b.points,
            mults: qtlf.count(b.mults),
            multList: Object.keys(b.mults).sort()
        });
    });

    // Remove internal stage data before returning.
    var stageResults = stages.map(function (stage) {
        return {
            stage: stage.stage,
            label: stage.label,
            bands: stage.bands,
            qsos: stage.bands.reduce(function (sum, b) {
                return sum + b.qsos;
            }, 0),
            points: stage.bands.reduce(function (sum, b) {
                return sum + b.points;
            }, 0)
        };
    });

    return {
        points: points,
        multipliers: multipliers,
        total: points * multipliers,

        validQsos: validQsos,

        bands: bands,
        stages: stageResults,

        uniqueCalls: Object.keys(uniqueCalls).sort(),

        status: status
    };
}

