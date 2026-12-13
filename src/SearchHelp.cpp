#include "SearchHelp.h"

#include <QCoreApplication>

// Help › Search syntax: what LogFilterProxy understands (one translatable text per section).
// Generated from the same table as the translations: keep it in step with LogFilterProxy.cpp.
QString SearchHelp::html()
{
    QString h;
    h += QCoreApplication::translate("SearchHelp",
        "<h3>Search the log</h3><p><b>Ctrl+F</b> or a click in <b>Find</b>. Type one or more terms separated "
        "by spaces: a QSO must match <b>all</b> of them (AND, there is no OR). Upper and lower case are the s"
        "ame.</p><ul><li><b>-</b> before a term excludes it: <code>-band:80m</code></li><li>Wildcards: <b>*</"
        "b> = any characters, <b>?</b> = one character</li><li>Quotes for a text with a space: <code>\"BAD EX"
        "CH\"</code> (free text only)</li><li><b>ESC</b> in the field clears it; <b>Ctrl+L</b> clears the ent"
        "ry line and the search</li><li><code>:find text</code> typed in Call does the same search</li></ul>");
    h += QCoreApplication::translate("SearchHelp",
        "<h3>Free text</h3><p><code>HA6</code> is searched anywhere in: call, band, frequency, mode, date, ti"
        "me, RST sent and received, exchanges sent and received, comment and status. Wildcards work too: <cod"
        "e>F5*A</code>.</p>");
    h += QCoreApplication::translate("SearchHelp",
        "<h3>Search a field: <code>key:value</code></h3><table cellspacing=4 cellpadding=2><tr><th align=left"
        ">Key</th><th align=left>Short</th><th align=left>Field</th></tr><tr><td><code>call</code></td><td><c"
        "ode>c</code></td><td>Call</td></tr><tr><td><code>band</code></td><td><code>b</code></td><td>Band</td"
        "></tr><tr><td><code>freq</code></td><td><code>f · qrg</code></td><td>Frequency (kHz)</td></tr><tr><t"
        "d><code>mode</code></td><td><code>m</code></td><td>Mode</td></tr><tr><td><code>date</code></td><td><"
        "code>d</code></td><td>Date (YYYY-MM-DD)</td></tr><tr><td><code>time</code></td><td><code>t · utc</co"
        "de></td><td>Time UTC</td></tr><tr><td><code>rst</code></td><td></td><td>RST sent <b>or</b> received<"
        "/td></tr><tr><td><code>rsts</code></td><td></td><td>RST sent</td></tr><tr><td><code>rstr</code></td>"
        "<td></td><td>RST received</td></tr><tr><td><code>exch</code></td><td><code>x</code></td><td>Exchange"
        " sent <b>or</b> received</td></tr><tr><td><code>exchs</code></td><td><code>sent</code></td><td>Excha"
        "nge sent</td></tr><tr><td><code>exchr</code></td><td><code>rcvd · sk</code></td><td>Exchange receive"
        "d</td></tr><tr><td><code>comment</code></td><td><code>note</code></td><td>Comment</td></tr><tr><td><"
        "code>status</code></td><td><code>s</code></td><td>Status (OK, DUPE, OUT OF PERIOD, BAD EXCH…)</td></"
        "tr><tr><td><code>nr</code></td><td></td><td>Line number of the QSO</td></tr><tr><td><code>station</c"
        "ode></td><td><code>stn · node</code></td><td>Station that logged the QSO (network)</td></tr></table>");
    h += QCoreApplication::translate("SearchHelp",
        "<ul><li><b>Without a wildcard</b>, the value is searched <b>inside</b> the field: <code>call:F5</cod"
        "e> finds F5ABC but also TF5X.</li><li><b>With a wildcard</b>, the <b>whole</b> field must match for "
        "call, mode, rst, exch, station and nr: <code>call:DL*</code> = begins with DL, <code>call:*/P</code>"
        " = ends with /P, <code>call:F?ABC</code> = F, one character, then ABC.</li><li>For band, freq, date,"
        " time, comment and status, a wildcard may match anywhere in the field.</li><li>An unknown key (<code"
        ">foo:bar</code>) is searched as free text.</li><li><code>station</code> is not part of the free text"
        ": write <code>station:RUN</code>.</li></ul>");
    h += QCoreApplication::translate("SearchHelp",
        "<h3>Comparisons: <code>&gt;  &lt;  &gt;=  &lt;=  =</code></h3><table cellspacing=4 cellpadding=2><tr"
        "><td><code>freq&gt;7020</code> <code>freq&lt;=3560</code></td><td>Frequency in kHz; below 100 the va"
        "lue is read in MHz (<code>freq&gt;7.02</code> = 7020 kHz). QSOs without frequency are excluded.</td>"
        "</tr><tr><td><code>time&gt;=06:30</code> <code>time&lt;0700</code></td><td>Time HH:MM; <code>0630</c"
        "ode>, <code>06:30</code> and <code>063000</code> are accepted.</td></tr><tr><td><code>date=2026-11-0"
        "1</code> <code>date&gt;2026-10-31</code></td><td>Date YYYY-MM-DD.</td></tr><tr><td><code>nr&gt;100</"
        "code> <code>nr&lt;=50</code></td><td>Line number.</td></tr></table><p>With the other keys, <b>=</b> "
        "works like <b>:</b>.</p>");
    h += QCoreApplication::translate("SearchHelp",
        "<h3>States: <code>is:</code></h3><table cellspacing=4 cellpadding=2><tr><td><code>tagged</code> · <c"
        "ode>is:tagged</code> · <code>is:tag</code></td><td>Tagged QSOs (Tag box)</td></tr><tr><td><code>is:d"
        "upe</code></td><td>Status DUPE</td></tr><tr><td><code>is:ok</code> · <code>is:valid</code></td><td>S"
        "tatus OK</td></tr><tr><td><code>is:invalid</code></td><td>Every status other than OK: DUPE, OUT OF P"
        "ERIOD, BAND CHANGE, BAD EXCH, status of the script…</td></tr></table><p>Another value after <b>is:</"
        "b> finds no QSO.</p>");
    h += QCoreApplication::translate("SearchHelp",
        "<h3>Examples</h3><table cellspacing=4 cellpadding=2><tr><td><code>band:40 is:invalid</code></td><td>"
        "QSOs in error on 40m</td></tr><tr><td><code>call:DL* -is:dupe</code></td><td>The DL stations, withou"
        "t the dupes</td></tr><tr><td><code>time&gt;=06:00 time&lt;07:00 band:80</code></td><td>80m between 0"
        "6:00 and 07:00</td></tr><tr><td><code>tagged -comment:ok</code></td><td>Tagged QSOs without \"ok\" i"
        "n the comment</td></tr><tr><td><code>station:RUN freq&gt;3550</code></td><td>QSOs of the station RUN"
        " above 3550 kHz</td></tr></table>");
    return h;
}
