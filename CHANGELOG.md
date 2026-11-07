# qTLF — change history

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
