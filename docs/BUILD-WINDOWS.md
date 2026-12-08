# Building and deploying qTLF on Windows

## 1. Tools

* **Qt 6** (6.2 or newer) with the online installer (https://www.qt.io/download-qt-installer),
  kit **MinGW 64-bit**, plus the *Qt Quick* / *Qt Declarative* modules (default) and the
  *MinGW* compiler and *CMake* from "Developer and Designer Tools".
* **Hamlib for Windows**, for TRX control: `hamlib-w64-4.x.x.zip` from
  https://github.com/Hamlib/Hamlib/releases (e.g. `hamlib-w64-4.5.5.zip`), unzipped for example to
  `C:\hamlib-w64-4.5.5`. A 64-bit qTLF needs the **w64** version (the w32 DLL gives
  "Windows error 193").

No Hamlib SDK is needed to *build* qTLF: `libhamlib-4.dll` is loaded when qTLF starts.

## 2. Build + deploy (one command)

**CMake missing?** (`ERROR: CMake not found`) Install it once, then run the script again in a new console:

* `C:\Qt\MaintenanceTool.exe` › *Add or remove components* › Qt › *Developer and Designer Tools* › tick **CMake** and **Ninja**; or
* `winget install Kitware.CMake Ninja-build.Ninja`; or
* https://cmake.org/download — *Windows x64 Installer*, option "Add CMake to the PATH".

In the qTLF folder, run (from any console, or by double-click without the Hamlib argument):

```bat
deploy-windows.bat C:\hamlib-w64-4.5.5\bin
```

The script finds Qt (`C:\Qt\6.x\mingw_64`), the MinGW compiler (`C:\Qt\Tools\mingw*_64`), CMake
(`C:\Qt\Tools\CMake*`, `C:\Program Files\CMake`, Visual Studio…) and Ninja (`C:\Qt\Tools\Ninja`) by itself, even when they are not in the
PATH (the "Qt 6.x (MinGW 64-bit)" console does not add CMake). Qt is found in `X:\Qt` on any drive (C:, D:, G:…); another folder: `set QT_ROOT=D:\MyQt` first.
It shows the tools found, then `[1/3] Configure`, `[2/3] Compile`, `[3/3] Deploy`, and on error which
step failed and why.

Result: `build-win\qtlf-deploy\` with `qtlf.exe`, the Qt DLLs, the QML modules, Qt's translations
(`translations\qtbase_fr.qm`… for the OK / Cancel buttons) and the
Hamlib DLLs (`libhamlib-4.dll`, `libusb-1.0.dll`, `libwinpthread-1.dll`, `libgcc_s_*.dll`).
Zip that folder: it runs on any Windows 10/11 PC without installing anything.

Without the argument the Hamlib DLLs are not copied (qTLF works, TRX control says the DLL is missing).

Manual equivalent:

```bat
cmake -S . -B build-win -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DQTLF_HAMLIB_BIN=C:\hamlib-w64-4.5.5\bin
cmake --build build-win
cmake --build build-win --target deploy_qtlf
```

In Qt Creator: open `CMakeLists.txt`, set `QTLF_HAMLIB_BIN` in *Projects › Build › CMake*, and build
the target **deploy_qtlf**.

## 3. TRX control (Hamlib) on Windows

qTLF looks for `libhamlib-4.dll`, in this order:

1. the file set in *Configuration › TRX › Hamlib library* (INI `[trx] hamlib_library`);
2. next to `qtlf.exe` (what `deploy-windows.bat` does);
3. `C:\Program Files\hamlib*\bin\`, `C:\hamlib*\bin\`, `%USERPROFILE%\hamlib*\bin\` (newest first);
4. the folders of the `PATH`.

The DLLs that `libhamlib-4.dll` needs are searched in its own folder, so pointing the setting to
`C:\hamlib-w64-4.5.5\bin\libhamlib-4.dll` is enough.

Settings (*Configuration › TRX control…*):

| Field | Example |
|---|---|
| Rig model (RIGMODEL) | `3073` Icom IC-7300, `1035` Yaesu FT-991 — type part of the name to search |
| Speed (RIGSPEED) | `115200` (IC-7300 USB), must match the rig menu (CI-V / CAT rate) |
| Port (RIGPORT) | `COM5` — see *Device Manager › Ports (COM & LPT)*; the list shows the ports present |

The tab shows `Hamlib 4.5.5 — 274 rigs — <file>` when the DLL is loaded, otherwise the reason.
**Test connection** reads the frequency once.

Check with Hamlib alone first (same folder): `rigctl -m 3073 -s 115200 -r COM5 f`

* **Only one program can open a COM port.** To share the rig with WSJT-X, N1MM, fldigi…: run
  `rigctld -m 3073 -s 115200 -r COM5` and set every program, qTLF included, to model **2
  "NET rigctl"**, port `localhost:4532`.
* Icom: USB driver from Icom (Silicon Labs CP210x), *CI-V USB Echo Back* OFF, *CI-V Transceive* ON.
* Hamlib traces: `set QTLF_HAMLIB_DEBUG=5` then start `qtlf.exe` from that console.

## 4. CW keyer on Windows

*Configuration › Keyer*:

* **WinKeyer** (K1EL WKUSB, WKmini, RigExpert TI-5000 "WinKey" port…): its own COM port (Device
  Manager › Ports), nothing else to set. To diagnose, start qTLF from a console after
  `set QTLF_WINKEYER_LOG=C:\temp\wk.txt`: every byte exchanged with the WinKeyer is logged.
* **Serial port DTR / RTS**: qTLF makes the Morse and switches the line.
  * on the **rig's USB port, shared with TRX control** (IC-7300, IC-9700, IC-705…): tick
    *Use the TRX port*, key line **DTR**, and in the rig *USB Keying (CW)* = DTR, *USB SEND* = OFF.
    TRX control must be Hamlib with the same COM port (a COM port can be opened by one program only).
  * on a **dedicated port** (second USB-serial adapter + transistor / opto-coupler on DTR or RTS):
    choose that COM port, *not* the TRX port.
* Timing: speed (PARIS), weight, dash / dot ratio, element / letter / word spaces; button
  *ITU standard* = 3 / 1 / 3 / 7. The keyer thread uses a 1 ms Windows timer (winmm).

## 5. Configuration and data

* Configuration: `%APPDATA%\qTLF\qTLF.ini`
* Logs database: `%LOCALAPPDATA%\qTLF\qTLF\qtlf.sqlite` (always the log of this PC, also with
  the remote server)
* Contests (not part of qTLF, not deployed): a `rules\` folder next to `qtlf.exe`, or the folder
  chosen in Configuration › Paths › Rules folder

## 6. Remote server (MariaDB / MySQL) on Windows

The remote server of *Configuration › Network* needs Qt's MariaDB / MySQL driver. Binary builds
of Qt only ship the SQLite (and ODBC, PostgreSQL) drivers: `qsqlmysql.dll` must be built once
for your Qt version (without it qTLF works, the remote server says the driver is missing).

1. **MariaDB Connector/C** (64-bit, <https://mariadb.com/downloads/connectors/>): install it, then
   **copy its `include\` and `lib\` folders to a path without spaces**, e.g. `G:\mariadb\` — with
   `C:\Program Files\…` the MinGW compiler stops with
   `cc1.exe: fatal error: Files/MariaDB/MariaDB\: No such file or directory`:
   ```bat
   xcopy /e /i "C:\Program Files\MariaDB\MariaDB Connector C 64-bit\include" G:\mariadb\include
   xcopy /e /i "C:\Program Files\MariaDB\MariaDB Connector C 64-bit\lib" G:\mariadb\lib
   ```
2. **Qt sources** of **exactly** your Qt version: Qt MaintenanceTool › Add or remove components ›
   Qt 6.x › *Sources*; or, if the tool does not offer them, only the qtbase archive
   `https://download.qt.io/official_releases/qt/6.x/6.x.y/submodules/qtbase-everywhere-src-6.x.y.zip`
   (older versions: `…/archive/qt/…`), unzipped to a short path. Only its
   `src\plugins\sqldrivers` folder is used: it builds against your installed Qt (seconds, not
   the whole Qt — if the build takes an hour, the wrong `CMakeLists.txt` was opened).
3. In the "Qt 6.x (MinGW 64-bit)" console (an empty build folder each time):
   ```bat
   set PATH=C:\Qt\Tools\Ninja;C:\Qt\Tools\CMake_64\bin;%PATH%
   mkdir C:\build-sqldrivers && cd /d C:\build-sqldrivers
   C:\Qt\6.x\mingw_64\bin\qt-cmake.bat -G Ninja C:\Qt\6.x\Src\qtbase\src\plugins\sqldrivers ^
       -DCMAKE_BUILD_TYPE=Release -DFEATURE_sql_odbc=OFF -DFEATURE_sql_psql=OFF ^
       -DMySQL_INCLUDE_DIR=G:/mariadb/include -DMySQL_LIBRARY=G:/mariadb/lib/libmariadb.lib
   findstr /i "mysql" config.summary
   cmake --build .
   copy plugins\sqldrivers\qsqlmysql.dll C:\Qt\6.x\mingw_64\plugins\sqldrivers\
   ```
   `config.summary` must say *MySql ... yes* (recent Qt versions write the summary only to this
   file). If linking fails (`undefined reference to mysql_…`), use
   `-DMySQL_LIBRARY=G:/mariadb/lib/libmariadb.dll`.
4. Deploy with the connector DLL, given as **second argument** (works in cmd and in PowerShell;
   the two arguments may come in any order):
   ```bat
   deploy-windows.bat C:\hamlib-w64-4.5.5\bin G:\mariadb\lib\libmariadb.dll
   ```
   Without this argument the script uses the variable `QTLF_MARIADB_DLL` — in cmd
   `set "QTLF_MARIADB_DLL=G:\mariadb\lib\libmariadb.dll"`, in **PowerShell**
   `$env:QTLF_MARIADB_DLL = "G:\mariadb\lib\libmariadb.dll"` (PowerShell's `set` creates no
   environment variable) — else it searches `build\MariaDB\lib`, `MariaDB\lib`, `X:\mariadb\lib`
   and `Program Files\MariaDB\MariaDB Connector C 64-bit\lib`. A `.lib` given by mistake is
   replaced by the `.dll` of the same folder; a missing file stops the script with a clear error.
   windeployqt copies `sqldrivers\qsqlmysql.dll`, the script copies `libmariadb.dll` next to
   `qtlf.exe`. *Configuration › Network › Test connection* checks everything.

Setting up the server itself (Synology NAS step by step, or MariaDB on a Linux PC), the qTLF
settings and the troubleshooting table: **[REMOTE-SERVER.md](REMOTE-SERVER.md)**
([version française](REMOTE-SERVER.fr.md)).

