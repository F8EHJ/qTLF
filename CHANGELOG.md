# qTLF — change history

## 0.13.9 — 2026-12-12

### Added
* **`contest.entryExch`** for the QML windows: the exchange received being typed (`""` if empty),
  updated when it is typed, pre-filled, chosen in the list or cleared, with the signal
  `entryChanged()` like `contest.entryCall`.
* **`"call_completion"`** (top-level key of contest.json): drop-down list of the Call field.
  * `"log"` — **default**, also when the key is absent: the calls of the log of this contest only,
    each shown with its worked bands (`F5ABC    80m 40m`); choosing a line inserts the call only.
  * `"all"` — the calls of the log first, then the calls of the `call_exchange` file.
  * `"none"` — no list.
  Another value stops the loading of the contest with a clear message. Documented in
  docs/RULES.md §1.3c and in docs/AI-PROMPT-CONTEST.txt.

* **Help › Search syntax** (**Ctrl+Shift+F**, or the **?** button at the right of the Find field):
  every option of the search — free text, `key:value` with all the keys and their short forms,
  wildcards, comparisons `> < >= <= =`, `is:` states, `-` and quotes, examples — in English, French,
  Italian, German and Spanish. The window has a scroll bar and stays open beside the log; the
  cursor goes back to the Find field, so the search can be typed while reading.

### Changed
* **Help › Keys and commands (Ctrl+F1)**: window with a scroll bar (it could be higher than a laptop
  screen), fitted to the screen, that stays open beside the log. Its short search paragraph is
  replaced by a pointer to the new Search syntax window.
* **Behaviour change**: before, the Call list always held the log then the `call_exchange` file. A
  contest with a `call_exchange` file and no `call_completion` key now lists the log only: add
  `"call_completion": "all"` to its contest.json to keep the calls of the file in the list. The
  file is still used for the pre-fill, `contest.callInfo` and the exchange list.

## 0.13.8 — 2026-12-12

### Fixed
* **Windows: the serial ports of the Device Manager were not listed** (TRX control › Port, Keyer ›
  serial port). The list is read from `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`, whose value names
  (`\Device\Serial0`, `\Device\VCP0`…) contain backslashes: QSettings took them for sub-keys and
  returned nothing. The key is now read with the Win32 API, completed by the `COMn` devices known to
  Windows (QueryDosDevice) for virtual port drivers. A port typed by hand still works.

## 0.13.7 — 2026-12-12

### Fixed
* **Contest selection window too high on a laptop** (1920x1080 at 125-150 %, 1366x768…): the top
  of the window, with the choice of the contest, was out of the screen. The window now takes the
  size of the screen where qTLF is (title bar always visible, at the top of the screen when it is
  almost as high as the screen), and the **New contest** form scrolls; **Rules folder…** and
  **Create & open** stay at the bottom. The contest description is shown entirely (it could be cut)
  and a long rules path no longer widens the window (full path in the tooltip).
* **Configuration window**: same fit to the screen; every tab scrolls when it is higher than the
  window and the fields of short tabs stay at the top.
* In a narrow window, a long label goes above its field instead of widening the window.

### Added
* `src/DialogFit.*`: fit of a dialog to the available area of its screen, scrolled pages, wrapped
  description that takes exactly its height.

## 0.13.6 — 2026-12-08

### Fixed
* **Cabrillo: QSO lines shifted by one column on 160 m / 80 m and on bands without frequency.**
  The frequency is right-aligned on 5 characters (` 3512`, ` 1830`, and for a QSO without
  frequency the `cabrillo` value of the band: `   50`, `  144`, ` 1.2G`), but the leading spaces
  were removed with the trailing ones. Only the spaces at the end of the line are removed now.

### Changed
* Cabrillo `qso_template`: a token without width gets the column of the Cabrillo 3.0 template
  (`QSO: ***** ** yyyy-mm-dd nnnn ************* nnn ****** ************* nnn ****** n`: freq 5
  right-aligned, mode 2, date 10, time 4, mycall / call 13, rst 3, exch 6), so a template written
  `{freq} {mode} … {call}` is aligned too. A width in the template wins; `{x:0}` = no width. A value
  longer than its column is still never cut. Checked with the six contest folders, a template
  without widths, and QSOs on 160 / 80 / 40 / 20 m, 6 m, 2 m, 23 cm (band only).

## 0.13.5 — 2026-12-06

### Changed
* `deploy-windows.bat`: `libmariadb.dll` (remote server) can be given as **argument**
  (`deploy-windows.bat C:\hamlib\bin G:\mariadb\lib\libmariadb.dll`, arguments in any order), which
  works in PowerShell too — there `set QTLF_MARIADB_DLL=…` creates no environment variable, so the
  DLL was silently not copied. Otherwise the variable `QTLF_MARIADB_DLL` is used, else the DLL is
  searched (`build\MariaDB\lib`, `MariaDB\lib`, `X:\mariadb\lib`, Program Files). A `.lib` is
  replaced by the `.dll` of the same folder, a missing file stops with a clear error, and a warning
  is shown when Qt has `qsqlmysql.dll` but no `libmariadb.dll` was found.

## 0.13.4 — 2026-12-06

### Changed
* **Tables look the same on Windows and Linux** (QSO log, contest list of the start-up dialog,
  stations of the Network window, QSOs per band): Qt's *Fusion* style for the tables only, so no
  rounded box around each cell, no colouring when the mouse passes over a cell and no blue bar in
  front of the selected cell (Windows 11 style); a light-blue selection over the whole row
  (#308cc6), also when the focus is in the entry fields, with white text — the callsign in bold
  becomes white bold. Buttons, menus and dialogs keep the look of the system.
* docs/REMOTE-SERVER.md / .fr.md: new sections *How it works* (passive server, data flow between
  stations and server, merge rules, timings, scenarios, limits) and *Time of the PCs (NTP)*
  (Synology as time server, Windows `w32tm`, Linux timesyncd / chrony, PC without Internet, GPS /
  DCF77, precision needed).

## 0.13.3 — 2026-12-06

### Fixed
* Remote server: *TLS/SSL error: SSL is required, but the server does not support it* with
  MariaDB Connector/C ≥ 3.4 (`libmariadb.dll` on Windows, recent Linux distributions) and a server
  without TLS such as MariaDB 10 on a Synology NAS. Qt's driver has no option for it: qTLF now sets
  the connector's variable `MARIADB_TLS_DISABLE_PEER_VERIFICATION=1` at start-up (a value already
  set by the user is kept). The connection stays unencrypted on the local network, as before.

### Changed
* docs/BUILD-WINDOWS.md §6: Connector/C copied to a path without spaces (MinGW error otherwise),
  qtbase sources downloadable alone, `config.summary` to check, ready-to-paste commands.

## 0.13.2 — 2026-12-06

### New
* **Remote server (MariaDB / MySQL)**, e.g. on a Synology NAS: central journal of the QSOs of every
  station, with or without the local network (a PC far away through a VPN). *Configuration ›
  Network… › Remote server*: address, port, database, user, password, *Test connection*.
  * The local SQLite database stays the log of each PC: logging never waits for the server
    (connection and queries in their own thread, short time-outs).
  * Each QSO logged / edited / deleted is sent at once; every 5 s the changes of the other stations
    are read (revision counter of the server); when the connection is (re)established and every
    minute the two logs are compared and each side gets what it missed (QSOs logged while the server
    was unreachable). The newest change of a QSO wins, as on the local network.
  * Tables created automatically: `qtlf_qso` (one row per QSO / deletion), `qtlf_rev`.
  * Status bar *Server …: OK / unreachable* (retried every 15 s), also in the Network window.
* Linux: `build-linux.sh --deps` installs Qt's MariaDB driver (`libqt6sql6-mysql`…). Windows:
  `deploy_qtlf` copies `libmariadb.dll` (`QTLF_MARIADB_DLL`); how to build `qsqlmysql.dll` in
  docs/BUILD-WINDOWS.md §6.
* **docs/REMOTE-SERVER.md** (+ REMOTE-SERVER.fr.md): setting up the server — Synology NAS step by
  step (MariaDB 10, *Enable TCP/IP connection*, port 3307, phpMyAdmin, user limited to the local
  network, DSM firewall, Hyper Backup), MariaDB on Linux, qTLF settings, troubleshooting, security.

## 0.13.1 — 2026-12-06

### Changed
* *Configuration › Network…* menu entry (opens the *Network* tab of the configuration).
* Network window simplified: columns Station, kHz, Band, Op (CQ / S&P), QSOs. The station name is
  dark green while the station is heard, red when it is not heard any more (35 s); the time since
  the last message is in the tooltip. Columns *Mode* and *Heard* removed.

## 0.13.0 — 2026-12-06

### New
* **Network between qTLF stations** (multi-operator, spectator PC), in the manner of TLF's LAN
  mode: no server, every station keeps a complete log and the stations send each other UDP
  datagrams (JSON). *Configuration › Network*: on / off, station name, UDP port (7373), other
  stations (empty = broadcast on the local network, or a list of IP[:port]). Shared:
  * QSOs logged, **edited and deleted** (every QSO has a uuid; the newest change wins);
  * serial numbers (a number sent in CW with `#`, or logged, is not given again);
  * frequency, band, mode and CQ / S&P of every station, and a **chat** — window
    *Windows › Network* (Ctrl+Shift+N), command `:msg text`;
  * **catch-up**: every 10 s each station announces a fingerprint of its log; stations whose logs
    differ exchange them (a station started late gets the missing QSOs and deletions by itself).
  Only stations with the same contest (rules + date + callsign) exchange QSOs. Status bar
  *LAN RUN: n other stations*; a second station with the same name is reported.
* Log: column *Station* (station that logged the QSO), search `station:RUN`; QML / scoring.js:
  `qso.station`.
* Start-up dialog: button *Rules folder…* (the rules folder can be chosen before any contest
  exists), and a clear message when the folder has no contest.

### Changed
* **The contest folders (rules) are no longer part of qTLF**: not in the sources, not installed
  (Linux), not deployed (Windows). They are distributed and installed separately; qTLF never
  replaces them. Rules folder: `$QTLF_RULES`, Configuration › Paths, `<exe>/rules`,
  `<exe>/../rules`, `<exe>/../share/qtlf/rules` (Linux `~/.local/share/qtlf/rules`), `./rules`.
  `uninstall-linux.sh` keeps them (except with `--all`). windeployqt reads the QML modules from
  `resources/qml-imports/`.
* Database: QSOs get `uuid`, `node` (station) and `updated`; deleted QSOs are remembered in
  `qso_deleted` (older databases are updated when opened).

## 0.12.0 — 2026-11-30

### New
* **CW messages of the contest** (`cw_messages` in contest.json, optional: F1 … F12, CQ_TU, SP_TU).
  Imported only on request: box *Import the N CW messages of this contest* when creating it (the
  messages given replace the operator's ones, in qTLF.ini too), or *Configuration › CW messages ›
  Import the messages of the contest…* after a change of contest.json (read again, saved with OK).
  Ctrl+R never imports them. GENERIC gives an example; the AI prompt has an optional "CW keys" part.
* **New version check**: at start-up (in the background, at most once a day) qTLF reads the latest
  GitHub release (`api.github.com/repos/f8ehj/qTLF/releases/latest`); if it is newer, the status
  bar shows *qTLF x.y.z available* (click = download page). *Help › Check for updates…* asks at any
  time; option in *Configuration › Paths*. Nothing is downloaded or installed. INI `[updates]`.
* Contests **ICWC-MST** (ICWC Medium Speed Test) and **SPWC-TTC** (Tuesday's Telegraphy Contest of
  the SP-CW Club) added to `rules/`.
* CW macro **`$` = greeting** (GM, GE, BJR…): its text is set in *Configuration › CW messages*
  (field *$ Greeting*, INI `[cw] greeting`) or given by the contest (`"$": "GM"` in `cw_messages`,
  imported like the other messages). The keyer sends the text of the field.

### Changed
* **CW macros = TLF / cwdaemon standard, the same on the three keyers** (cwdaemon, WinKeyer,
  serial port): `+` / `-` = speed ±2 WPM everywhere (before: speed with cwdaemon only, signs AR /
  hyphen with WinKeyer and the serial keyer), `*` AR, `=` BT, `<` SK, `(` KN, `!` SN, `&` AS, `>` BK.
  A message written for TLF works as is. The speed macros `^` / `~` of 0.10 … 0.11 still change the
  speed when sending (the messages are not rewritten); default messages, GENERIC and ICWC-MST use
  `+` / `-`. No hyphen can be sent any more (as in TLF): use `/`.
* Rate window (all the contests): every whole UTC hour is labelled on the X axis (ticks on the
  whole hours, also for a contest starting at 19:30); the line *Time since previous QSO* is removed.
* All the contest folders are uniform: the same standard Rate window everywhere (added to ICWC-MST
  and SPWC-TTC), and every Score window shows under its title the link *Contest rules (host)* to
  the rules page (`rulesUrl` in the QML, same address as `"url"` in contest.json; `""` hides it).
  RENCONTRES-UFT gets its `"url"` (<https://www.uft.net/activites-et-concours/rencontres-uft/>);
  GENERIC gets a template Score window.
* RENCONTRES-UFT: the member list `UFT_mini_2021.csv` is downloaded from the qTLF repository
  (`raw.githubusercontent.com/f8ehj/qTLF/main/rules/RENCONTRES-UFT/UFT_mini_2021.csv`) when the
  contest is opened or with Ctrl+U, like cty.dat; the local copy is kept if the download fails.
* AI prompt: the standard Rate window and the rules link in the Score window are included by
  default (two lines of part A, to delete if not wanted); RULES.md §3 documents the link block.
* Entry line: RST sent / received fields fixed to 4 digits; the frequency field keeps its fixed
  width (`144058.7`); the space left is shared by Call (2), exchange received (3) and exchange
  sent (2), so the exchange fields are wider.

### Fixed
* Changing or closing a contest no longer prints *TypeError: Cannot read property … of null* for
  each QML window (the windows are now destroyed before the object `contest`).

## 0.11.0 — 2026-11-30

### New
* `schedule.start_weekday` in `contest.json` (optional, `"monday"` … `"sunday"`): the week day of
  the contest's day 1. The date typed at creation is kept as it is (nothing is moved or proposed):
  * day 1 = the last `start_weekday` on or before that date, so the periods keep their real dates:
    a log created on the Sunday is day 2 (Saturday periods in the past, Sunday period valid);
  * the periods are listed under the date with their week days (*Day 2: Sun 2026-11-29 07:00–10:00 UTC*),
    with a warning when the date is not day 1 (*your log does not start on the first day*), or in
    red when it is no day of the contest (every QSO OUT OF PERIOD; remove `start_weekday` to use
    the date as day 1);
  * status bar, contests of several days: **Day 2/2 · Sunday** (UTC date) before the contest clock.
* Overlapping periods in `schedule.periods` are refused when the rules are loaded (message with
  the two periods); touching periods (08:00 end, 08:00 start) stay allowed. Before, they were
  accepted silently: a QSO in the common part belonged to the first period, the clock could show
  the wrong period and `contest.end` could be wrong.
* Rencontres UFT rules: `"start_weekday": "saturday"`.
* **Same Rate window in every contest** (`windows/Rate.qml`, reference copy in GENERIC): cumulative
  valid QSOs in 15-minute steps over the contest periods, curves per band / Current / All, time since
  the previous QSO. It computes everything itself (no data from `scoring.js`); added to SKM and
  RENCONTRES-UFT, replaces the old GENERIC window; the CQWW-CW script no longer computes rate data.
* New contest folder **CQWW-CW** (CQ WW DX Contest CW), with `"start_weekday": "saturday"`; its
  Score window no longer logs "Unable to assign [undefined] to bool" when cty.dat is missing.
* Week day names in the interface language (fr, it, de, es).

### Fixed
* WinKeyer: after a message with `^` / `~` (e.g. F3 `@ ^^5NN~~#`) the speed no longer changed with
  PgUp / PgDn or the mouse. The message ended with a buffered speed `0x1C`, which stays in force and
  hides the speed command `0x02`; it now ends with "cancel buffered speed change" `0x1E`. After a
  stop (ESC / F12, still `0x0A` alone), the `0x1E` is sent at the start of the next message.

## 0.10.0 — 2026-11-07

### New
* **WinKeyer** keyer (K1EL WK2 / WK3, WKUSB, WKmini, RigExpert TI-5000 WinKey port…), host mode
  1200 baud, own I/O thread with XOFF flow control.
* **Serial port DTR / RTS** keyer: qTLF builds the Morse itself in a high-priority thread
  (absolute schedule, Windows 1 ms timer) and switches DTR or RTS
  * on a dedicated serial port, or
  * on the TRX port already opened by Hamlib (*Use the TRX port*, e.g. IC-7300 *USB Keying (CW)* = DTR;
    rigctld with `-P DTR`); the frequency polling pauses while CW is sent.
* Morse timing in Configuration › Keyer: speed based on PARIS, weight −50…+50 % (like cwdaemon, also
  sent to cwdaemon `<ESC>7` and to the WinKeyer), dash / dot ratio, element / letter / word spaces,
  button *ITU standard* (M.1677-1: 3 / 1 / 3 / 7).
* Characters: letters (accents removed), digits, `= / , . + - ? ' : ; ( ) " @`, prosigns `* < ! & >`.
* Speed macros `^` (+2 WPM) and `~` (−2 WPM) for every keyer. With cwdaemon `+` / `-` still change
  the speed; with WinKeyer and serial they are the signs `.-.-.` and `-....-`. Old default messages
  (`++5NN--`, `+++TEST %---`) are converted.
* **ESC stops the CW and auto-CQ wherever the focus is** in the main window (search, log, lists,
  F keys, contest windows), as TLF's `stoptx()`; one stop per key press.
* Option *ESC only stops the CW* (TLF `ESC_STOPS_TX_ONLY`): Call and exchange are not cleared.
* `QTLF_WINKEYER_LOG=<file>`: logs every byte exchanged with the WinKeyer.

### Fixed
* WinKeyer kept the key down after ESC / F12 on the RigExpert TI-5000: the stop is now `0x0A` alone
  (nothing sent right after it), weighting / ratio are sent only when changed, punctuation is sent as
  merged letters, and `0x1E` is no longer used (normal speed restored with `0x1C`).
* Frequency field too narrow: `14058.7` / `144058.7` are shown completely.
* Main window could not be maximised to the full width on small screens (LG W1941S 1366×768, Linux
  Mint, bigger fonts): the entry line is in a horizontal scroll area, so the window minimum width no
  longer depends on it (a scroll bar appears only if the screen is narrower than the entry line).

### Other
* udpmon test tool removed; Inno Setup installer removed (`deploy-windows.bat` is enough).
* README in English and French, `docs/AI-PROMPT-CONTEST.txt` in English (part A in English or French).

## 0.9.x
* 0.9.3 — `deploy-windows.bat` finds Qt, MinGW, CMake and Ninja on any drive (`X:\Qt`), clear
  messages when a tool is missing.
* 0.9.2 — ADIF 3.1.8 export; user interface in English, French, Italian, German, Spanish.
* 0.9.0 / 0.9.1 — *Contest options* tab (Cabrillo header options only); `call_exchange.csv`,
  drop-down lists and pre-fill (log first, then CSV or cty.dat field); permanent "cty.dat missing"
  indicator; window kept inside the screen (multi-screen, small screens).

## 0.8.x
* Hamlib TRX control on Linux and Windows (library loaded at run time); `band_change` minimum time on
  a band; `end_day` for periods longer than 24 h; /P /M /MM ignored for dupes; keyboard sequences
  as TLF (S&P, F12, Ctrl+ENTER, Ctrl+L, ESC in the search).
