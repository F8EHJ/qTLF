# Remote server (MariaDB / MySQL) for qTLF

*Version française : [REMOTE-SERVER.fr.md](REMOTE-SERVER.fr.md)*

The remote server of qTLF (*Configuration › Network… › Remote server*) keeps and shares the QSOs
of every station. The log of each PC stays its own SQLite database: logging never waits for the
server. qTLF only needs **a database and a user**; it creates its tables itself (`qtlf_qso`,
`qtlf_rev`).

Contents:
1. [Synology NAS (DSM 7)](#1-synology-nas-dsm-7)
2. [MariaDB on a Linux PC / Raspberry Pi](#2-mariadb-on-a-linux-pc--raspberry-pi)
3. [qTLF settings](#3-qtlf-settings)
4. [Troubleshooting](#4-troubleshooting)
5. [Security](#5-security)
6. [How it works: stations and server](#6-how-it-works-stations-and-server)
7. [Time of the PCs (NTP)](#7-time-of-the-pcs-ntp)

---

## 1. Synology NAS (DSM 7)

> **Port**: on a Synology, MariaDB 10 usually listens on port **3307** (3306 was MariaDB 5).
> Use the port shown in the MariaDB 10 application.

### 1.1 Install MariaDB 10
1. **Package Center** › search **MariaDB 10** › *Install*.
2. During the installation DSM asks for a **root password for MariaDB**. Write it down: it is
   used to create the database (it is not your DSM account password).

### 1.2 Allow network connections (mandatory)
By default MariaDB 10 often refuses connections from other PCs.
1. Open the **MariaDB 10** application (DSM main menu or Package Center › Open).
2. Tick **Enable TCP/IP connection**.
3. **Note the port** shown (usually **3307**).
4. *Apply*.

### 1.3 Create the database and the user (phpMyAdmin, no command line)
1. **Package Center** › search **phpMyAdmin** › *Install* (DSM installs Web Station, PHP… if
   needed).
2. Open **phpMyAdmin**, log in as **root** with the MariaDB root password (1.1).
3. **Database**: tab *Databases* › name `qtlf`, collation `utf8mb4_general_ci` › *Create*.
4. **User**: tab *User accounts* › *Add user account*:
   * User name: `qtlf`
   * Host name: `192.168.1.%` — the first three numbers of the addresses of your PCs followed by
     `%`: only the PCs of your local network can connect.
   * Password: a password used nowhere else.
   * Do **not** tick *Global privileges*. *Go*.
5. **Rights on the qtlf database only**: account `qtlf` › *Edit privileges* › *Database* ›
   choose `qtlf` › *Go* › *Check all* › *Go*.

Or all at once in the **SQL** tab of phpMyAdmin:
```sql
CREATE DATABASE qtlf CHARACTER SET utf8mb4;
CREATE USER 'qtlf'@'192.168.1.%' IDENTIFIED BY 'your_password';
GRANT ALL ON qtlf.* TO 'qtlf'@'192.168.1.%';
```

### 1.4 Synology firewall (if enabled)
**Control Panel › Security › Firewall** › *Edit rules*: allow the MariaDB port (**3307**, or the
one of 1.2), TCP, **from your local subnet only** (e.g. 192.168.1.0 / 255.255.255.0).

**Never forward this port on your Internet box.** For a PC outside your home, use a VPN
(Synology *VPN Server* package, Tailscale…).

### 1.5 Backup
**Hyper Backup** › create a data backup task and choose **MariaDB 10** among the applications.

---

## 2. MariaDB on a Linux PC / Raspberry Pi

```sh
sudo apt install mariadb-server          # Debian / Ubuntu / Raspberry Pi OS
sudo mysql                               # as root, no password needed with sudo
```
```sql
CREATE DATABASE qtlf CHARACTER SET utf8mb4;
CREATE USER 'qtlf'@'192.168.1.%' IDENTIFIED BY 'your_password';
GRANT ALL ON qtlf.* TO 'qtlf'@'192.168.1.%';
```
By default MariaDB only listens on the PC itself (127.0.0.1). To accept the other PCs, in
`/etc/mysql/mariadb.conf.d/50-server.cnf` set `bind-address = 0.0.0.0`, then
`sudo systemctl restart mariadb`. The port is **3306**. Firewall (if `ufw` is used):
`sudo ufw allow from 192.168.1.0/24 to any port 3306 proto tcp`.

---

## 3. qTLF settings

On **every PC**: **Configuration › Network… › Remote server**:

| Field | Value |
|---|---|
| Share the QSOs through this server | ticked |
| Server | IP address of the NAS / PC, e.g. `192.168.1.10` |
| Port | **3307** on a Synology (the one shown in MariaDB 10), **3306** on Linux |
| Database | `qtlf` |
| User | `qtlf` |
| Password | the password of the user `qtlf` |

**Test connection** must answer *Connection OK (tables ready)*. Then *OK*: the status bar shows
*Server 192.168.1.10: OK* (green). Every station must open **the same contest** (same rules, date
and callsign).

The PC needs Qt's MariaDB driver: Linux `libqt6sql6-mysql` (installed by `build-linux.sh --deps`),
Windows `sqldrivers\qsqlmysql.dll` + `libmariadb.dll` next to `qtlf.exe`
(see [BUILD-WINDOWS.md](BUILD-WINDOWS.md) §6).

---

## 4. Troubleshooting

| Message in qTLF | Probable cause |
|---|---|
| *Can't connect to server… (111)*, or time-out | TCP/IP not enabled (1.2), wrong port (3306 instead of 3307), firewall (1.4), wrong address |
| *Access denied for user 'qtlf'@'192.168.1.23'* | wrong password, or the host name of the user does not cover the address of this PC (1.3) |
| *Unknown database 'qtlf'* | database not created, or another name in qTLF |
| *The MariaDB / MySQL driver of Qt is missing* | driver not installed on this PC (section 3) |
| *TLS/SSL error: SSL is required, but the server does not support it* | MariaDB Connector/C ≥ 3.4 requires TLS by default; qTLF ≥ 0.13.3 sets `MARIADB_TLS_DISABLE_PEER_VERIFICATION=1` itself. With an older qTLF: set this environment variable to 1 |
| *Server …: unreachable* (red) during the contest | NAS asleep / rebooting, network cut: qTLF keeps logging and tries again every 15 s; the missing QSOs are exchanged when the server is back |

To check from a Linux PC: `mariadb -h 192.168.1.10 -P 3307 -u qtlf -p qtlf`.

---

## 5. Security

The password is stored **in plain text** in `qTLF.ini`. Hence:
* a user (`qtlf`) with rights **on the qtlf database only**, never `root`;
* allowed **from the local network only** (`'qtlf'@'192.168.1.%'`);
* a password used nowhere else;
* the MariaDB port **never open on the Internet** (VPN for a PC far away).

---

## 6. How it works: stations and server

### 6.1 No conductor
**No station synchronises for the others, and the server does nothing by itself.** The MariaDB
server is a **passive shared notebook**: two tables, no qTLF program runs on the NAS. **Every qTLF
synchronises itself** with the server: it writes its own changes there and reads those of the
others.

```
        Station A (RUN)                         Station B (MULT)
   ┌─────────────────────┐    UDP (at once)   ┌─────────────────────┐
   │ local SQLite (log)  │◄──────────────────►│ local SQLite (log)  │
   └──────────┬──────────┘                    └──────────┬──────────┘
     writes its changes                         writes its changes
     reads the others' (5 s)                    reads the others' (5 s)
              │                                          │
              └──────────►   MariaDB server   ◄──────────┘
                            (qtlf_qso, qtlf_rev)
```

The local SQLite database of each PC stays **the log of that PC**: logging never waits for the
network or the server (the server is reached in a thread of its own, with short time-outs).

### 6.2 The server tables
* **`qtlf_qso`**: **one row per QSO** (or per deletion), updated in place: uuid, contest key
  (rules + date + callsign), **revision** number, time of the last change, deleted flag, station
  name, the whole QSO (JSON). One server can hold several contests: each station only reads the
  contest it has opened.
* **`qtlf_rev`**: one counter. Every write takes the next number (1, 2, 3…) for its row. To know
  what changed, a station asks for "every row with a revision above the last one I saw".

### 6.3 The three merge rules
1. **Every QSO has a unique id** (uuid), created by the station that logged it: the same QSO has
   the same id on A, on B and on the server.
2. **Every QSO carries the time of its last change** (`updated`, in milliseconds). When two versions
   of the same QSO meet, **the newest wins** — on every station and on the server; an older or
   identical version is ignored. Hence the PC clocks must be right (section 7). (Two edits of the
   same QSO at exactly the same millisecond are practically impossible; the server and the
   stations could then keep different versions until the next edit.)
3. **A deletion is remembered** ("tombstone"): on each station (`qso_deleted`) and on the server
   (row with `deleted = 1`). Otherwise a station that still has the QSO would send it back and it
   would come back to life.

### 6.4 What each station does, and when

| When | Towards the server |
|---|---|
| QSO **logged / edited / deleted on this station** | **sent at once** (this change only) |
| **every 5 s** | **reads** the changes since the last revision seen → applied to the local log |
| **on connection** (start, contest opened, server back) | **full comparison**: sends everything the server lacks or has older, then reads the **whole** contest |
| **every minute** | the same comparison, reading only the new changes |
| **server unreachable** | red status, **new attempt every 15 s**; logging goes on |

**Writing one change** is one transaction: the server checks whether it already has this QSO in a
version as new or newer — then nothing is written; otherwise the change takes the next revision and
is stored. The counter row stays locked until the commit, so revisions are committed in order and a
reader never skips one.

On the local network (UDP), in parallel: QSOs sent at once; every 10 s each station announces its
frequency and a fingerprint of its log; two stations whose fingerprints differ exchange their logs
(at most once per 30 s).

### 6.5 Scenarios
1. **A logs a QSO** (network and server up): A writes it to its SQLite (instant) → sends it by
   **UDP to B** (B has it in less than a second) → sends it **to the server** (revision 42, say).
   Within 5 s B reads the server, finds it, already has it in the same version: **ignored**. B does
   not send it back (a station sends at once only **its own** changes).
2. **Edit / deletion**: the same path, with a newer time or the deleted flag.
3. **The server stops during the contest** (NAS asleep, reboot): A and B keep logging and exchanging
   QSOs by UDP; their writes to the server fail (red status). When the server is back (≤ 15 s), each
   station does a full comparison and sends what is missing. If A and B send the same QSO, the
   server keeps the first one and ignores the second (identical): never a duplicate.
4. **The local network is cut, the server answers**: QSOs go **through the server**, at most 5 s
   late. **Chat, frequencies and serial-number reservations do not**: they only exist on UDP.
5. **B starts late** (or was off): when the contest is opened, B reads the **whole** contest from
   the server and sends what only it would have; at the same time A and B see by UDP that their logs
   differ and exchange them. Both ways bring the same QSOs: duplicates ignored.
6. **A station without the server** (A has no server configured, B has): A sends its QSOs to B by
   UDP; at its comparison of every minute, B sees that the server lacks them and **sends them
   itself**. The server has everything as soon as **at least one** station reaches it.
7. **A PC far away, through a VPN, server only**: it gets the QSOs of the others at most 5 s late,
   and the others get its QSOs as late; no chat, no frequencies. **Serial numbers**: the next number
   comes from the highest number in the log, so during those 5 s two stations could give the same
   number (on the local network the UDP reservation avoids it).
8. **Two operators edit the same QSO almost at the same time**: both versions go to the server,
   which keeps **the newest**; every station reads it back and takes it — within seconds everyone
   has the same version. With clocks out of time, the offset decides: hence NTP.

### 6.6 Not on the server
* chat, frequencies, list of stations, reserved serial numbers (local network only);
* CW messages, keyer, configuration (each PC keeps its own);
* the local database of each PC stays **the reference** for that PC: the server is a shared copy.

### 6.7 Current limits
* Deletions are never purged (server and stations): a few rows, no harm.
* Reading takes at most 5000 changes at a time: a very big contest catches up in several passes
  (5 s each).
* No history: the server keeps the last version of each QSO, not the list of its changes.

---

## 7. Time of the PCs (NTP)

All the PCs (and the NAS) must have **the same time, within one second**, and preferably the exact
UTC time. The merge rule uses it (6.3), and so does the log itself (time of each QSO, contest
periods).

### 7.1 Simplest: the Synology as the clock of the station
All the PCs take their time from the NAS, which takes it from the Internet. Even if the Internet
falls during the contest, all the stations stay in agreement — which is what the synchronisation
needs.

**On the Synology (DSM 7)**
1. *Control Panel › Regional Options › Time*: **Synchronize with NTP server** (e.g. `pool.ntp.org`).
2. Tab **NTP Service**: tick **Enable NTP service** — the NAS becomes the time server of the LAN.
3. Synology firewall (if enabled): allow **UDP port 123** from the local network.

**On each Windows PC** (command prompt **as administrator**; replace the address of the NAS):
```bat
w32tm /config /manualpeerlist:"192.168.1.10,0x9" /syncfromflags:manual /reliable:no /update
net stop w32time && net start w32time
w32tm /resync
w32tm /query /status
```
* Outside a company domain, Windows resynchronises only **once a week** by default: the clock may
  drift by seconds. Every hour: registry value `SpecialPollInterval` (DWORD) = `3600` in
  `HKLM\SYSTEM\CurrentControlSet\Services\W32Time\TimeProviders\NtpClient`, then restart the service.
* Offset with the NAS (should stay under ±0.1 s):
  `w32tm /stripchart /computer:192.168.1.10 /samples:5 /dataonly`

**On each Linux PC / Raspberry Pi**
* Check: `timedatectl` → *System clock synchronized: yes*, *NTP service: active*.
* **systemd-timesyncd** (Debian, Ubuntu, Raspberry Pi OS): `NTP=192.168.1.10` in
  `/etc/systemd/timesyncd.conf`, then
  `sudo systemctl restart systemd-timesyncd && timedatectl timesync-status`.
* **chrony**: `server 192.168.1.10 iburst` in `/etc/chrony/chrony.conf`, then
  `sudo systemctl restart chrony && chronyc tracking`.
* **Raspberry Pi**: no battery-backed clock; started without network it has a wrong time. Wait for
  `timedatectl` to say *synchronized: yes* before opening qTLF.

### 7.2 A PC without Internet
* **On the local network, without Internet**: no problem — NTP needs a time server on the LAN, not
  the Internet. Point the PC to the NAS (7.1). Only **one** machine of the station needs the exact
  time: the NAS if it has the Internet, otherwise any PC with the Internet or a GPS that serves the
  time to the others (Linux chrony: `allow 192.168.1.0/24` and `local stratum 10`).
* **Connected to nothing** (no LAN, no Internet): it cannot be synchronised with the others — but
  qTLF shares nothing with it either (no UDP, no server). It only needs **the exact UTC time for its
  log**:
  * **USB GPS receiver**: UTC within a second, anywhere. Windows: a utility that sets the clock from
    the GPS (e.g. *NMEATime2*, or *Meinberg NTP* set up for a GPS); Linux: `gpsd` + `chrony`
    (`refclock SHM 0`).
  * **DCF77 receiver** (German time signal, received in most of Europe): USB sticks with their
    software.
  * **By hand** just before the contest from a reliable reference (a phone's time, from the mobile
    network): enough for a log right to the minute; check again during a long contest (a PC clock
    may drift by seconds a day).
* **The whole station without Internet** (portable, Field Day): one **GPS on one PC (or Raspberry
  Pi)** that serves the time to the others over the LAN: exact UTC and stations in agreement.

### 7.3 Precision needed
* **qTLF synchronisation**: one second is plenty — the time only decides between two versions of
  the same QSO edited almost at the same time on two stations, which is rare.
* **Log and Cabrillo**: the time of each QSO must be right to the minute; the organisers cross-check
  the logs, and minutes of offset can lose QSOs.
