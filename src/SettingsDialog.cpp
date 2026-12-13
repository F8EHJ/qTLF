#include "SettingsDialog.h"

#include "CabrilloFieldsForm.h"
#include "ContestRules.h"
#include "CwConfig.h"
#include "Translations.h"
#include "Keyer.h"
#include "SerialPort.h"
#include "UpdateCheck.h"
#include "Lan.h"
#include "DialogFit.h"
#include "RemoteSync.h"
#include <QGroupBox>
#include "Trx.h"
#ifdef QTLF_HAVE_HAMLIB
#include "HamlibTrx.h"
#endif

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QPushButton>
#include <QRegularExpression>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(QWidget *parent, int initialTab, const ContestRules *rules,
                               const QVariantMap &contestFields)
    : QDialog(parent)
{
    setWindowTitle(tr("qTLF configuration"));
    QSettings s;
    const CwConfig cw = CwConfig::load();
    auto *lay = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);
    lay->addWidget(tabs);

    // ---------------- Contest options (Cabrillo header options of the open contest)
    auto *contestPage = new QWidget;
    auto *cl = new QVBoxLayout(contestPage);
    if (rules && !rules->cabrilloFields.isEmpty()) {
        m_contestForm = new CabrilloFieldsForm(contestPage);
        m_contestForm->setFields(rules->cabrilloFields, contestFields);
        cl->addWidget(m_contestForm);
        auto *note = new QLabel(tr("Options of the Cabrillo header of this contest (%1). The date, the call, "
                                   "the exchange sent and the QSOs are not changed here.").arg(rules->name.toHtmlEscaped()),
                                contestPage);
        note->setWordWrap(true);
        note->setEnabled(false);
        cl->addWidget(note);
    } else {
        auto *none = new QLabel(rules ? tr("The rules of this contest define no Cabrillo options.")
                                      : tr("No contest open."), contestPage);
        none->setEnabled(false);
        cl->addWidget(none);
    }
    cl->addStretch(1);
    tabs->addTab(contestPage, tr("Contest options"));

    // ---------------- Station
    auto *station = new QWidget;
    auto *sf = new QFormLayout(station);
    m_call = new QLineEdit(s.value("station/call").toString(), station);
    m_call->setToolTip(tr("Used by the % macro of the CW messages"));
    m_name = new QLineEdit(s.value("station/name").toString(), station);
    m_email = new QLineEdit(s.value("station/email").toString(), station);
    m_locator = new QLineEdit(s.value("station/locator").toString(), station);
    sf->addRow(tr("My callsign"), m_call);
    sf->addRow(tr("Name"), m_name);
    sf->addRow(tr("E-mail"), m_email);
    m_address = new QPlainTextEdit(s.value("station/address").toString(), station);
    m_address->setPlaceholderText(tr("Street\nPostcode Town\nCountry  (one ADDRESS line each in the Cabrillo log)"));
    m_address->setTabChangesFocus(true);
    m_address->setMaximumHeight(QFontMetrics(m_address->font()).lineSpacing() * 5 + 12);
    sf->addRow(tr("Locator"), m_locator);
    sf->addRow(tr("Address"), m_address);
    tabs->addTab(station, tr("Station"));

    // ---------------- Keyer
    auto *keyer = new QWidget;
    auto *kf = new QFormLayout(keyer);
    m_keyerForm = kf;
    m_keyerType = new QComboBox(keyer);
    m_keyerType->addItem(tr("None"), "none");
    m_keyerType->addItem(tr("cwdaemon (UDP, Linux)"), "cwdaemon");
    m_keyerType->addItem(tr("WinKeyer (K1EL, serial port)"), "winkeyer");
    m_keyerType->addItem(tr("Serial port DTR / RTS (qTLF makes the Morse)"), "serial");
    m_keyerType->setCurrentIndex(qMax(0, m_keyerType->findData(cw.keyerType)));
    m_keyerAddress = new QLineEdit(cw.address, keyer);
    m_port = new QSpinBox(keyer);
    m_port->setRange(1, 65535);
    m_port->setValue(cw.port);
    m_initHex = new QLineEdit(cw.initHex, keyer);
    m_initHex->setPlaceholderText(tr("empty — e.g. 1B 30 (ESC 0 = reset cwdaemon)"));
    m_initHex->setToolTip(tr("Bytes sent to the keyer once, when qTLF starts or the configuration changes"));

    m_keyerSerial = new QComboBox(keyer);
    m_keyerSerial->setEditable(true);
    m_keyerSerial->addItems(SerialPort::available());
    m_keyerSerial->setEditText(cw.serialPort);
    m_keyerSerial->setToolTip(tr("Serial port of the keyer (COM4, /dev/ttyUSB1…). Not the TRX port: "
                                 "only one program can open a port — use \"Use the TRX port\" for that."));
    m_keyLine = new QComboBox(keyer);
    m_keyLine->addItem("DTR", "DTR");
    m_keyLine->addItem("RTS", "RTS");
    m_keyLine->setCurrentIndex(qMax(0, m_keyLine->findData(cw.keyLine)));
    m_keyLine->setToolTip(tr("Line that keys the transmitter: ON = key down"));
    m_useTrxPort = new QCheckBox(tr("Use the TRX port (through Hamlib)"), keyer);
    m_useTrxPort->setChecked(cw.useTrxPort);
    m_useTrxPort->setToolTip(tr("Keys the DTR / RTS line of the port already opened by TRX control, e.g. the USB "
                                "port of an IC-7300 (menu: USB Keying (CW) = DTR). The frequency polling is "
                                "paused while CW is sent."));

    m_speed = new QSpinBox(keyer);
    m_speed->setRange(4, 60);
    m_speed->setSuffix(" WPM");
    m_speed->setValue(cw.defaultSpeed);
    m_speed->setToolTip(tr("Words per minute, standard word PARIS (50 dot units): 1 dot = 1200 / WPM ms"));
    m_weight = new QSpinBox(keyer);
    m_weight->setRange(-50, 50);
    m_weight->setSuffix(" %");
    m_weight->setValue(cw.weight);
    m_weight->setToolTip(tr("Like cwdaemon: each dot and dash is longer by this % of a dot, the following "
                            "space shorter by the same amount (0 = standard)"));
    auto units = [keyer](double lo, double hi, double v, const QString &tip) {
        auto *b = new QDoubleSpinBox(keyer);
        b->setRange(lo, hi);
        b->setDecimals(1);
        b->setSingleStep(0.1);
        b->setValue(v);
        b->setToolTip(tip);
        return b;
    };
    m_dashRatio = units(2.0, 5.0, cw.dashRatio, tr("Length of a dash in dots (ITU: 3)"));
    m_elementSpace = units(0.5, 3.0, cw.elementSpace, tr("Space between the dots and dashes of a character, in dots (ITU: 1)"));
    m_letterSpace = units(1.0, 10.0, cw.letterSpace, tr("Space between two characters, in dots (ITU: 3)"));
    m_wordSpace = units(2.0, 20.0, cw.wordSpace, tr("Space between two words, in dots (ITU: 7)"));
    m_timingDefaults = new QPushButton(tr("ITU standard (M.1677-1)"), keyer);
    connect(m_timingDefaults, &QPushButton::clicked, this, [this] {
        m_weight->setValue(0);
        m_dashRatio->setValue(3.0);
        m_elementSpace->setValue(1.0);
        m_letterSpace->setValue(3.0);
        m_wordSpace->setValue(7.0);
    });

    m_autoCq = new QSpinBox(keyer);
    m_autoCq->setRange(500, 50000);
    m_autoCq->setSingleStep(500);
    m_autoCq->setSuffix(" ms");
    m_autoCq->setValue(cw.autoCqMs);
    m_autoCq->setToolTip(tr("Pause between the end of an auto-CQ message (F12) and the next one"));
    kf->addRow(tr("Keyer type"), m_keyerType);
    kf->addRow(tr("Address"), m_keyerAddress);
    kf->addRow(tr("Keyer port"), m_port);
    kf->addRow(tr("Hex bytes to keyer at init"), m_initHex);
    kf->addRow(QString(), m_useTrxPort);
    kf->addRow(tr("Serial port"), m_keyerSerial);
    kf->addRow(tr("Key line"), m_keyLine);
    kf->addRow(tr("Default CW speed"), m_speed);
    kf->addRow(tr("Weight"), m_weight);
    kf->addRow(tr("Dash / dot ratio"), m_dashRatio);
    kf->addRow(tr("Element space"), m_elementSpace);
    kf->addRow(tr("Letter space"), m_letterSpace);
    kf->addRow(tr("Word space"), m_wordSpace);
    kf->addRow(QString(), m_timingDefaults);
    kf->addRow(tr("Auto-CQ delay (F12)"), m_autoCq);
    m_escTxOnly = new QCheckBox(tr("ESC only stops the CW (Call and exchange are not cleared)"), keyer);
    m_escTxOnly->setChecked(cw.escStopsTxOnly);
    m_escTxOnly->setToolTip(tr("Like TLF's ESC_STOPS_TX_ONLY. ESC always stops the CW and auto-CQ, wherever the "
                               "cursor is; without this option it then clears Call or the exchange."));
    kf->addRow(QString(), m_escTxOnly);
    m_keyerNote = new QLabel(keyer);
    m_keyerNote->setWordWrap(true);
    m_keyerNote->setEnabled(false);
    kf->addRow(m_keyerNote);
    connect(m_keyerType, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateKeyerFields);
    connect(m_useTrxPort, &QCheckBox::toggled, this, &SettingsDialog::updateKeyerFields);
    auto *keyerScroll = new QScrollArea;
    keyerScroll->setWidgetResizable(true);
    keyerScroll->setFrameShape(QFrame::NoFrame);
    keyerScroll->setWidget(keyer);
    tabs->addTab(keyerScroll, tr("Keyer"));

    // ---------------- CW messages
    auto *msgPage = new QWidget;
    auto *mv = new QVBoxLayout(msgPage);
    auto *legend = new QLabel(tr("<b>%</b> my call &nbsp; <b>@</b> his call (? if empty) &nbsp; <b>#</b> exchange sent "
                                 "&nbsp; <b>[</b> RST sent &nbsp; <b>$</b> greeting (field below)<br>"
                                 "<b>+</b> / <b>-</b> speed ±2 WPM &nbsp; <b>*</b> AR &nbsp; <b>=</b> BT &nbsp; <b>&lt;</b> SK &nbsp; <b>(</b> KN &nbsp; "
                                 "<b>!</b> SN &nbsp; <b>&amp;</b> AS &nbsp; <b>&gt;</b> BK &nbsp; (TLF standard, every keyer)"),
                              msgPage);
    legend->setWordWrap(true);
    mv->addWidget(legend);
    {
        // greeting: the text sent in place of $ (GM, GE, BJR…)
        auto *row = new QHBoxLayout;
        auto *name = new QLabel(tr("<b>$</b> Greeting"), msgPage);
        m_greeting = new QLineEdit(cw.greeting, msgPage);
        m_greeting->setPlaceholderText(tr("GM, GE…"));
        m_greeting->setToolTip(tr("Sent in place of $ in the CW messages (e.g. \"$ DE %\" → GM DE F8EHJ)"));
        m_greeting->setMaxLength(20);
        QFont f = m_greeting->font();
        f.setFamily("monospace");
        m_greeting->setFont(f);
        m_greeting->setFixedWidth(m_greeting->fontMetrics().horizontalAdvance("MMMMMMMMMM") + 16);
        auto *hl = new QLabel(tr("sent in place of $ in the messages"), msgPage);
        hl->setEnabled(false);
        row->addWidget(name);
        row->addWidget(m_greeting);
        row->addWidget(hl, 1);
        mv->addLayout(row);
    }
    auto *scroll = new QScrollArea(msgPage);
    scroll->setWidgetResizable(true);
    auto *grid = new QWidget;
    auto *gl = new QGridLayout(grid);
    for (int i = 0; i < CwConfig::MessageCount; ++i) {
        auto *name = new QLabel(QString("<b>%1</b>").arg(CwConfig::messageName(i).toHtmlEscaped()), grid);
        auto *edit = new QLineEdit(cw.messages.value(i), grid);
        edit->setPlaceholderText(CwConfig::messageHint(i));
        edit->setToolTip(CwConfig::messageHint(i));
        QFont f = edit->font();
        f.setFamily("monospace");
        edit->setFont(f);
        auto *hint = new QLabel(CwConfig::messageHint(i), grid);
        hint->setEnabled(false);
        gl->addWidget(name, i, 0);
        gl->addWidget(edit, i, 1);
        gl->addWidget(hint, i, 2);
        m_messages << edit;
    }
    gl->setColumnStretch(1, 1);
    scroll->setWidget(grid);
    mv->addWidget(scroll, 1);
    // messages of the contest (contest.json "cw_messages"): contest.json is read again at the click
    // (it may have changed since the contest was opened), copied into the fields, saved with OK
    auto *importRow = new QHBoxLayout;
    auto *importBtn = new QPushButton(tr("Import the messages of the contest…"), msgPage);
    importBtn->setEnabled(rules != nullptr);
    importBtn->setToolTip(tr("Reads \"cw_messages\" in the contest.json of this contest and replaces the "
                             "messages it defines. Saved with OK."));
    if (rules) {
        const QString dir = rules->dir;
        connect(importBtn, &QPushButton::clicked, this, [this, dir] {
            ContestRules fresh;
            QString err;
            if (!fresh.load(dir, &err)) {
                QMessageBox::warning(this, tr("CW messages"), tr("Cannot read the rules:\n%1").arg(err));
                return;
            }
            if (fresh.cwMessages.isEmpty()) {
                QMessageBox::information(this, tr("CW messages"),
                                         tr("The rules of %1 define no CW messages (\"cw_messages\" in contest.json).")
                                             .arg(fresh.name));
                return;
            }
            QStringList keys;
            for (auto it = fresh.cwMessages.cbegin(); it != fresh.cwMessages.cend(); ++it)
                keys << CwConfig::messageName(it.key());
            if (QMessageBox::question(this, tr("CW messages"),
                                      tr("Replace %1 with the messages of %2?\n(Saved when you click OK.)")
                                          .arg(keys.join(", "), fresh.name)) != QMessageBox::Yes)
                return;
            for (auto it = fresh.cwMessages.cbegin(); it != fresh.cwMessages.cend(); ++it)
                if (it.key() >= 0 && it.key() < m_messages.size())
                    m_messages[it.key()]->setText(it.value());
                else if (it.key() == CwConfig::Greeting)
                    m_greeting->setText(it.value());
        });
    }
    importRow->addWidget(importBtn);
    importRow->addStretch();
    mv->addLayout(importRow);
    tabs->addTab(msgPage, tr("CW messages"));

    // ---------------- TRX control
    buildTrxTab(tabs);

    // ---------------- Network between stations (LAN)
    {
        const LanConfig lan = LanConfig::load();
        auto *net = new QWidget;
        auto *nf = new QFormLayout(net);
        m_lanEnabled = new QCheckBox(tr("Connect this qTLF to the other stations of the local network"), net);
        m_lanEnabled->setChecked(lan.enabled);
        m_lanNode = new QLineEdit(lan.node, net);
        m_lanNode->setMaxLength(16);
        m_lanNode->setPlaceholderText(LanConfig::defaultNode());
        m_lanNode->setToolTip(tr("Name of this station for the others (RUN, MULT, SPECTATOR…): different on each PC"));
        m_lanPort = new QSpinBox(net);
        m_lanPort->setRange(1024, 65535);
        m_lanPort->setValue(lan.port);
        m_lanPort->setToolTip(tr("UDP port, the same on every station (default 7373)"));
        m_lanPeers = new QLineEdit(lan.peers, net);
        m_lanPeers->setPlaceholderText(tr("empty = automatic (broadcast on the local network)"));
        m_lanPeers->setToolTip(tr("IP addresses of the other stations, separated by spaces, optionally with "
                                  ":port (192.168.1.12 192.168.1.13:7374). Needed only when broadcasts do "
                                  "not pass (Wi-Fi isolation, VPN…)."));
        nf->addRow(m_lanEnabled);
        nf->addRow(tr("Station name"), m_lanNode);
        nf->addRow(tr("UDP port"), m_lanPort);
        nf->addRow(tr("Other stations"), m_lanPeers);
        auto *note = new QLabel(tr("The stations send each other the QSOs (logged, edited, deleted), their "
                                   "frequency, band and mode, the serial numbers used and chat messages "
                                   "(window Windows › Network, or <b>:msg text</b> in the Call field). Every "
                                   "station keeps a complete log; a station started late gets the missing QSOs "
                                   "by itself.<br><br>"
                                   "Every station must open <b>the same contest</b>: same rules, same date and "
                                   "same callsign. The PC clocks must be right (NTP). A spectator PC is simply a "
                                   "qTLF on which nobody logs."), net);
        note->setWordWrap(true);
        note->setEnabled(false);
        nf->addRow(note);
        auto updateFields = [this] {
            const bool on = m_lanEnabled->isChecked();
            m_lanNode->setEnabled(on);
            m_lanPort->setEnabled(on);
            m_lanPeers->setEnabled(on);
        };
        connect(m_lanEnabled, &QCheckBox::toggled, this, updateFields);
        updateFields();

        // remote server (MariaDB / MySQL): journal of every station, also reachable from far away
        const ServerConfig srv = ServerConfig::load();
        auto *box = new QGroupBox(tr("Remote server (MariaDB / MySQL, e.g. on a NAS)"), net);
        auto *sf = new QFormLayout(box);
        m_srvEnabled = new QCheckBox(tr("Share the QSOs through this server"), box);
        m_srvEnabled->setChecked(srv.enabled);
        m_srvHost = new QLineEdit(srv.host, box);
        m_srvHost->setPlaceholderText(tr("IP address or name, e.g. 192.168.1.10"));
        m_srvPort = new QSpinBox(box);
        m_srvPort->setRange(1, 65535);
        m_srvPort->setValue(srv.port);
        m_srvDb = new QLineEdit(srv.database, box);
        m_srvUser = new QLineEdit(srv.user, box);
        m_srvPassword = new QLineEdit(srv.password, box);
        m_srvPassword->setEchoMode(QLineEdit::Password);
        m_srvPassword->setToolTip(tr("Stored in qTLF.ini (plain text): give this user rights on this database only"));
        auto *testRow = new QHBoxLayout;
        auto *testBtn = new QPushButton(tr("Test connection"), box);
        testBtn->setAutoDefault(false);
        m_srvResult = new QLabel(box);
        m_srvResult->setWordWrap(true);
        testRow->addWidget(testBtn);
        testRow->addWidget(m_srvResult, 1);
        connect(testBtn, &QPushButton::clicked, this, [this] {
            ServerConfig c;
            c.host = m_srvHost->text().trimmed();
            c.port = m_srvPort->value();
            c.database = m_srvDb->text().trimmed();
            c.user = m_srvUser->text().trimmed();
            c.password = m_srvPassword->text();
            m_srvResult->setText(tr("Connecting…"));
            m_srvResult->setStyleSheet(QString());
            QApplication::setOverrideCursor(Qt::WaitCursor);
            QApplication::processEvents();
            const QString err = ServerConfig::test(c);
            QApplication::restoreOverrideCursor();
            m_srvResult->setText(err.isEmpty() ? tr("Connection OK (tables ready)") : err);
            m_srvResult->setStyleSheet(err.isEmpty() ? "color: #198754;" : "color: #dc3545;");
        });
        sf->addRow(m_srvEnabled);
        sf->addRow(tr("Server"), m_srvHost);
        sf->addRow(tr("Port"), m_srvPort);
        sf->addRow(tr("Database"), m_srvDb);
        sf->addRow(tr("User"), m_srvUser);
        sf->addRow(tr("Password"), m_srvPassword);
        sf->addRow(testRow);
        auto *srvNote = new QLabel(tr("Every QSO is kept on this PC and copied to the server; every station reads "
                                      "the QSOs of the others from it (every 5 s) and gets what it missed when the "
                                      "server comes back. Works with or without the local network above (a PC far "
                                      "away: through a VPN, never an open port on the Internet). The database and "
                                      "the user must exist; qTLF creates its tables."), box);
        srvNote->setWordWrap(true);
        srvNote->setEnabled(false);
        sf->addRow(srvNote);
        if (!ServerConfig::driverAvailable()) {
            auto *drv = new QLabel(ServerConfig::driverHelp(), box);
            drv->setWordWrap(true);
            drv->setStyleSheet("color: #dc3545;");
            sf->addRow(drv);
        }
        auto updateSrv = [this, testBtn] {
            const bool on = m_srvEnabled->isChecked();
            for (QWidget *w : {static_cast<QWidget *>(m_srvHost), static_cast<QWidget *>(m_srvPort),
                               static_cast<QWidget *>(m_srvDb), static_cast<QWidget *>(m_srvUser),
                               static_cast<QWidget *>(m_srvPassword), static_cast<QWidget *>(testBtn)})
                w->setEnabled(on);
        };
        connect(m_srvEnabled, &QCheckBox::toggled, this, updateSrv);
        updateSrv();
        nf->addRow(box);

        auto *netScroll = new QScrollArea;
        netScroll->setWidgetResizable(true);
        netScroll->setFrameShape(QFrame::NoFrame);
        netScroll->setWidget(net);
        tabs->addTab(netScroll, tr("Network"));
    }

    // ---------------- Paths
    auto *paths = new QWidget;
    auto *pf = new QFormLayout(paths);
    m_rulesPath = new QLineEdit(s.value("paths/rules").toString(), paths);
    m_rulesPath->setPlaceholderText(tr("automatic (rules/ next to the program)"));
    m_dbPath = new QLineEdit(s.value("database/path").toString(), paths);
    m_dbPath->setPlaceholderText(tr("automatic (user data folder)/qtlf.sqlite"));
    pf->addRow(tr("Rules folder"), m_rulesPath);
    pf->addRow(tr("SQLite database"), m_dbPath);
    auto *restart = new QLabel(tr("Changes to the paths need a restart of qTLF."), paths);
    restart->setEnabled(false);
    pf->addRow(restart);
    m_checkUpdates = new QCheckBox(tr("Check for a new version of qTLF at start-up (GitHub, at most once a day)"), paths);
    m_checkUpdates->setChecked(UpdateCheck::enabled());
    m_checkUpdates->setToolTip(tr("Only tells you (status bar); nothing is downloaded or installed. "
                                  "Help › Check for updates asks at any time."));
    pf->addRow(m_checkUpdates);
    tabs->addTab(paths, tr("Paths"));

    // ---------------- Language (user interface)
    auto *langPage = new QWidget;
    auto *lf = new QFormLayout(langPage);
    m_language = new QComboBox(langPage);
    for (const Translations::Language &l : Translations::available())
        m_language->addItem(l.name, l.code);
    m_language->setCurrentIndex(qMax(0, m_language->findData(Translations::configured())));
    lf->addRow(tr("Language of the user interface"), m_language);
    auto *langNote = new QLabel(tr("Takes effect when qTLF is restarted. Contest rules, QML windows and status codes "
                                   "(DUPE, OUT OF PERIOD…) are not translated."), langPage);
    langNote->setWordWrap(true);
    langNote->setEnabled(false);
    lf->addRow(langNote);
    tabs->addTab(langPage, tr("Language"));

    auto *ini = new QLabel(tr("Configuration file: %1").arg(s.fileName()), this);
    ini->setTextInteractionFlags(Qt::TextSelectableByMouse);
    ini->setEnabled(false);
    lay->addWidget(ini);

    // small screens: every page scrolls, the window fits on the screen
    DialogFit::scrollTabs(tabs);
    int pageHeight = 0;
    for (int i = 0; i < tabs->count(); ++i)
        if (auto *sa = qobject_cast<QScrollArea *>(tabs->widget(i)); sa && sa->widget())
            pageHeight = qMax(pageHeight, sa->widget()->sizeHint().height());

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(bb);

    tabs->setCurrentIndex(initialTab);
    updateKeyerFields();
    updateTrxFields();
    DialogFit::fit(this, QSize(680, qMax(520, pageHeight + 130)));
}

void SettingsDialog::updateKeyerFields()
{
    const QString type = m_keyerType->currentData().toString();
    const bool cwd = type == "cwdaemon", wk = type == "winkeyer", ser = type == "serial";
    auto show = [this](QWidget *w, bool on) { m_keyerForm->setRowVisible(w, on); };
    show(m_keyerAddress, cwd);
    show(m_port, cwd);
    show(m_initHex, cwd);
    show(m_useTrxPort, ser);
    show(m_keyerSerial, wk || (ser && !m_useTrxPort->isChecked()));
    show(m_keyLine, ser);
    show(m_weight, type != "none");
    show(m_dashRatio, wk || ser);
    for (QWidget *w : {static_cast<QWidget *>(m_elementSpace), static_cast<QWidget *>(m_letterSpace),
                       static_cast<QWidget *>(m_wordSpace), static_cast<QWidget *>(m_timingDefaults)})
        show(w, ser);
    QString note;
    if (cwd)
        note = tr("cwdaemon receives one UDP datagram per message; speed = &lt;ESC&gt;2&lt;wpm&gt;, weight = "
                  "&lt;ESC&gt;7, stop = &lt;ESC&gt;4. In the messages, + and - (or ^ and ~) change the speed by 2 WPM.");
    else if (wk)
        note = tr("The WinKeyer makes the Morse with its own spacing; qTLF sets the speed, the weight and the "
                  "dash / dot ratio. In the messages, ^ and ~ change the speed by 2 WPM; + and - are sent as "
                  "the signs .-.-. and -....-");
    else if (ser)
        note = tr("qTLF makes the Morse in its own thread and switches the line: ON = key down. Speed based on "
                  "PARIS. In the messages, ^ and ~ change the speed by 2 WPM; + and - are sent as the signs "
                  ".-.-. and -....-. On the TRX port, Hamlib switches the line (Hamlib PTT on DTR / RTS); with "
                  "rigctld (model 2) start it with -P DTR or -P RTS.");
    m_keyerNote->setText(note);
    m_keyerForm->setRowVisible(m_keyerNote, !note.isEmpty());
}

void SettingsDialog::accept()
{
    bool hexOk = true;
    CwDaemonKeyer::parseHex(m_initHex->text(), &hexOk);
    if (!hexOk) {
        QMessageBox::warning(this, windowTitle(),
                             tr("'Hex bytes to keyer at init' must be pairs of hexadecimal digits, e.g. 1B 30"));
        return;
    }

    bool trxOk = true;
    const TrxConfig trx = trxFromFields(&trxOk);
    if (!trxOk) {
        QMessageBox::warning(this, windowTitle(), tr("TRX: choose a rig model from the list (or type its Hamlib number)."));
        return;
    }
    const QString kt = m_keyerType->currentData().toString();
    const bool ownPort = kt == "winkeyer" || (kt == "serial" && !m_useTrxPort->isChecked());
    if (ownPort && m_keyerSerial->currentText().trimmed().isEmpty()) {
        QMessageBox::warning(this, windowTitle(), tr("Keyer: choose its serial port."));
        return;
    }
    if (ownPort && trx.type == "hamlib"
        && m_keyerSerial->currentText().trimmed().compare(trx.rigPort.trimmed(), Qt::CaseInsensitive) == 0) {
        QMessageBox::warning(this, windowTitle(),
                             tr("Keyer: %1 is already the TRX port. Only one program can open a port: for the "
                                "serial keyer tick \"Use the TRX port\", otherwise choose another port.")
                                 .arg(trx.rigPort));
        return;
    }
    if (kt == "serial" && m_useTrxPort->isChecked() && trx.type != "hamlib") {
        QMessageBox::warning(this, windowTitle(),
                             tr("Keyer: \"Use the TRX port\" needs TRX control with Hamlib (TRX tab)."));
        return;
    }

    QSettings s;
    s.setValue("station/call", m_call->text().trimmed().toUpper());
    s.setValue("station/name", m_name->text().trimmed());
    s.setValue("station/email", m_email->text().trimmed());
    s.setValue("station/locator", m_locator->text().trimmed().toUpper());
    s.setValue("station/address", m_address->toPlainText().trimmed());
    s.setValue("paths/rules", m_rulesPath->text().trimmed());
    UpdateCheck::setEnabled(m_checkUpdates->isChecked());
    s.setValue("database/path", m_dbPath->text().trimmed());

    CwConfig cw;
    cw.keyerType = m_keyerType->currentData().toString();
    cw.address = m_keyerAddress->text().trimmed();
    cw.port = m_port->value();
    cw.initHex = m_initHex->text().trimmed();
    cw.serialPort = m_keyerSerial->currentText().trimmed();
    cw.keyLine = m_keyLine->currentData().toString();
    cw.useTrxPort = m_useTrxPort->isChecked();
    cw.weight = m_weight->value();
    cw.dashRatio = m_dashRatio->value();
    cw.elementSpace = m_elementSpace->value();
    cw.letterSpace = m_letterSpace->value();
    cw.wordSpace = m_wordSpace->value();
    cw.defaultSpeed = m_speed->value();
    cw.autoCqMs = (m_autoCq->value() + 250) / 500 * 500;
    cw.escStopsTxOnly = m_escTxOnly->isChecked();
    for (QLineEdit *e : m_messages)
        cw.messages << e->text();
    cw.greeting = m_greeting->text().trimmed();
    cw.save();
    LanConfig lan;
    lan.enabled = m_lanEnabled->isChecked();
    lan.node = m_lanNode->text().trimmed().toUpper();
    if (lan.node.isEmpty())
        lan.node = LanConfig::defaultNode();
    lan.port = m_lanPort->value();
    lan.peers = m_lanPeers->text().trimmed();
    lan.save();
    ServerConfig srv;
    srv.enabled = m_srvEnabled->isChecked();
    srv.host = m_srvHost->text().trimmed();
    srv.port = m_srvPort->value();
    srv.database = m_srvDb->text().trimmed();
    srv.user = m_srvUser->text().trimmed();
    srv.password = m_srvPassword->text();
    srv.save();
    trx.save();
    const QString lang = m_language->currentData().toString();
    if (lang != Translations::configured()) {
        Translations::setConfigured(lang);
        QMessageBox::information(this, windowTitle(), tr("The new language will be used the next time qTLF is started."));
    }
    QDialog::accept();
}

// ===================================================================== TRX control

void SettingsDialog::buildTrxTab(QTabWidget *tabs)
{
    const TrxConfig t = TrxConfig::load();
    auto *page = new QWidget;
    auto *f = new QFormLayout(page);

    m_trxType = new QComboBox(page);
    for (const Trx::Backend &b : Trx::backends()) {
        m_trxType->addItem(b.name, b.id);
        if (!b.available)
            m_trxType->setItemData(m_trxType->count() - 1, 0, Qt::UserRole - 1);   // disabled item
    }
    m_trxType->setCurrentIndex(qMax(0, m_trxType->findData(t.type)));

    // Hamlib library (libhamlib-4.dll / libhamlib.so.4), empty = automatic
    m_hamlibLib = new QLineEdit(t.hamlibLibrary, page);
#ifdef Q_OS_WIN
    m_hamlibLib->setPlaceholderText(tr("automatic: libhamlib-4.dll next to qtlf.exe, in C:\\Program Files\\hamlib-w64-*\\bin or in the PATH"));
#else
    m_hamlibLib->setPlaceholderText(tr("automatic: libhamlib.so.4 (package libhamlib4)"));
#endif
    auto *browse = new QPushButton(tr("Browse…"), page);
    connect(browse, &QPushButton::clicked, this, [this] {
#ifdef Q_OS_WIN
        const QString filter = tr("Hamlib library (libhamlib-4.dll);;DLL (*.dll)");
#else
        const QString filter = tr("Hamlib library (libhamlib.so* libhamlib*.dylib);;All files (*)");
#endif
        const QString f = QFileDialog::getOpenFileName(this, tr("Hamlib library"), m_hamlibLib->text(), filter);
        if (!f.isEmpty()) {
            m_hamlibLib->setText(QDir::toNativeSeparators(f));
            reloadRigModels();
        }
    });
    connect(m_hamlibLib, &QLineEdit::editingFinished, this, &SettingsDialog::reloadRigModels);
    auto *libRow = new QHBoxLayout;
    libRow->addWidget(m_hamlibLib, 1);
    libRow->addWidget(browse);
    m_hamlibStatus = new QLabel(page);
    m_hamlibStatus->setWordWrap(true);
    m_hamlibStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);

    // RIGMODEL: every rig known by the loaded Hamlib ("rigctl -l"), type to filter
    m_rigModel = new QComboBox(page);
    m_rigModel->setEditable(true);
    m_rigModel->setInsertPolicy(QComboBox::NoInsert);
    reloadRigModels();
    m_rigModel->completer()->setFilterMode(Qt::MatchContains);
    m_rigModel->completer()->setCompletionMode(QCompleter::PopupCompletion);
    m_rigModel->setMaxVisibleItems(20);
    m_rigModel->setToolTip(tr("RIGMODEL — Hamlib model number, as in rigctl -m (list: rigctl -l). "
                              "Type part of the name to search, e.g. 7300 or FT-991."));

    // RIGSPEED
    m_rigSpeed = new QComboBox(page);
    m_rigSpeed->setEditable(true);
    for (int b : {4800, 9600, 19200, 38400, 57600, 115200})
        m_rigSpeed->addItem(QString::number(b));
    m_rigSpeed->setEditText(QString::number(t.rigSpeed));
    m_rigSpeed->setToolTip(tr("RIGSPEED — serial speed in baud, as in rigctl -s. Must match the CAT/CI-V "
                              "speed set in the rig's menu. 0 = Hamlib default for this rig."));

    // RIGPORT
    m_rigPort = new QComboBox(page);
    m_rigPort->setEditable(true);
    fillPorts();
    m_rigPort->setEditText(t.rigPort);
    m_rigPort->setToolTip(tr("RIGPORT — serial device, as in rigctl -r. /dev/serial/by-id/… names do not "
                             "change when USB cables are plugged in another order. "
                             "For model 2 (NET rigctl): host:port of rigctld, e.g. localhost:4532."));
    auto *refresh = new QPushButton(tr("Refresh"), page);
    connect(refresh, &QPushButton::clicked, this, [this] {
        const QString cur = m_rigPort->currentText();
        fillPorts();
        m_rigPort->setEditText(cur);
    });
    auto *portRow = new QHBoxLayout;
    portRow->addWidget(m_rigPort, 1);
    portRow->addWidget(refresh);

    m_pollMs = new QSpinBox(page);
    m_pollMs->setRange(100, 10000);
    m_pollMs->setSingleStep(100);
    m_pollMs->setSuffix(" ms");
    m_pollMs->setValue(t.pollMs);
    m_pollMs->setToolTip(tr("How often qTLF reads the rig frequency"));
    m_setFreq = new QCheckBox(tr("A frequency typed in qTLF (Freq field, 7025 in the Call field) tunes the rig"), page);
    m_setFreq->setChecked(t.setFreq);
    m_followMode = new QCheckBox(tr("The rig mode selects the qTLF mode (CW, SSB…) when the contest allows it"), page);
    m_followMode->setChecked(t.followMode);

    m_trxTest = new QPushButton(tr("Test connection"), page);
    m_trxResult = new QLabel(page);
    m_trxResult->setWordWrap(true);
    m_trxResult->setTextInteractionFlags(Qt::TextSelectableByMouse);
    connect(m_trxTest, &QPushButton::clicked, this, &SettingsDialog::testTrx);
    auto *testRow = new QHBoxLayout;
    testRow->addWidget(m_trxTest);
    testRow->addWidget(m_trxResult, 1);

    f->addRow(tr("TRX control"), m_trxType);
    f->addRow(tr("Hamlib library"), libRow);
    f->addRow(QString(), m_hamlibStatus);
    f->addRow(tr("Rig model (RIGMODEL)"), m_rigModel);
    f->addRow(tr("Speed (RIGSPEED)"), m_rigSpeed);
    f->addRow(tr("Port (RIGPORT)"), portRow);
    f->addRow(tr("Poll interval"), m_pollMs);
    f->addRow(QString(), m_setFreq);
    f->addRow(QString(), m_followMode);
    f->addRow(testRow);
#ifdef Q_OS_WIN
    auto *note = new QLabel(tr("Same options as <tt>rigctl -m RIGMODEL -s RIGSPEED -r RIGPORT</tt>. "
                               "Hamlib for Windows: <tt>hamlib-w64-4.x.zip</tt> from github.com/Hamlib/Hamlib/releases "
                               "(64-bit qTLF needs w64); copy the DLLs of its <tt>bin</tt> folder next to qtlf.exe "
                               "or set the library above. RIGPORT = COM port (Device Manager › Ports). "
                               "To share the rig with other programs, run <tt>rigctld</tt> and choose "
                               "model 2 \"NET rigctl\" with port <tt>localhost:4532</tt>."),
                            page);
#else
    auto *note = new QLabel(tr("Same options as <tt>rigctl -m RIGMODEL -s RIGSPEED -r RIGPORT</tt>. "
                               "Serial ports need the <tt>dialout</tt> group "
                               "(<tt>sudo usermod -aG dialout $USER</tt>, then log out and in). "
                               "To share the rig with other programs, run <tt>rigctld</tt> and choose "
                               "model 2 \"NET rigctl\" with port <tt>localhost:4532</tt>."),
                            page);
#endif
    note->setWordWrap(true);
    note->setEnabled(false);
    f->addRow(note);
    connect(m_trxType, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateTrxFields);
    tabs->addTab(page, tr("TRX"));
}

void SettingsDialog::reloadRigModels()
{
    const QString keep = m_rigModel->count() > 0 ? m_rigModel->currentText() : QString();
    const int keepId = m_rigModel->count() > 0 ? m_rigModel->currentData().toInt() : TrxConfig::load().rigModel;
    m_rigModel->clear();
#ifdef QTLF_HAVE_HAMLIB
    QString err;
    if (HamlibTrx::loadLibrary(m_hamlibLib->text(), &err)) {
        for (const HamlibTrx::Model &m : HamlibTrx::models(m_hamlibLib->text()))
            m_rigModel->addItem(QString("%1 %2  (%3)%4").arg(m.mfg, m.name).arg(m.id)
                                    .arg(m.status == "Stable" || m.status.isEmpty() ? QString() : "  — " + m.status),
                                m.id);
        m_hamlibStatus->setText(tr("<span style='color:#28a745'>Hamlib %1</span> — %2 rigs — %3")
                                    .arg(HamlibTrx::version()).arg(m_rigModel->count())
                                    .arg(HamlibTrx::libraryPath().toHtmlEscaped()));
    } else {
        m_hamlibStatus->setText(QString("<span style='color:#dc3545'>%1</span>").arg(err.toHtmlEscaped()));
    }
#else
    m_hamlibStatus->setText(tr("Built without Hamlib."));
#endif
    const int mi = m_rigModel->findData(keepId);
    if (mi >= 0) m_rigModel->setCurrentIndex(mi);
    else m_rigModel->setEditText(keepId > 0 ? QString::number(keepId) : keep);
}

void SettingsDialog::fillPorts()
{
    m_rigPort->clear();
    QStringList ports = SerialPort::available();
    ports << "localhost:4532";
    m_rigPort->addItems(ports);
}

void SettingsDialog::updateTrxFields()
{
    const bool on = m_trxType->currentData().toString() != "none";
    for (QWidget *w : std::initializer_list<QWidget *>{m_hamlibLib, m_rigModel, m_rigSpeed, m_rigPort, m_pollMs,
                                                       m_setFreq, m_followMode, m_trxTest})
        w->setEnabled(on);
}

TrxConfig SettingsDialog::trxFromFields(bool *ok) const
{
    TrxConfig t;
    *ok = true;
    t.type = m_trxType->currentData().toString();
    // model: the selected list item, or a number typed by hand ("3073" or "... (3073)")
    const QString txt = m_rigModel->currentText().trimmed();
    const int idx = m_rigModel->findText(txt);
    if (idx >= 0) {
        t.rigModel = m_rigModel->itemData(idx).toInt();
    } else {
        static const QRegularExpression num(R"(^(\d+)$|\((\d+)\))");
        const auto m = num.match(txt);
        t.rigModel = m.hasMatch() ? (m.captured(1) + m.captured(2)).toInt() : 0;
        if (t.rigModel <= 0 && t.type != "none")
            *ok = false;
    }
    t.rigSpeed = m_rigSpeed->currentText().trimmed().toInt();
    t.rigPort = m_rigPort->currentText().trimmed();
    t.pollMs = m_pollMs->value();
    t.setFreq = m_setFreq->isChecked();
    t.followMode = m_followMode->isChecked();
    t.hamlibLibrary = m_hamlibLib->text().trimmed();
    return t;
}

void SettingsDialog::testTrx()
{
#ifdef QTLF_HAVE_HAMLIB
    bool ok = true;
    const TrxConfig t = trxFromFields(&ok);
    if (!ok) {
        m_trxResult->setText(tr("<span style='color:#dc3545'>Choose a rig model.</span>"));
        return;
    }
    m_trxResult->setText(tr("Connecting…"));
    m_trxResult->repaint();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    double khz = 0;
    QString mode, err;
    ok = HamlibTrx::probe(t, &khz, &mode, &err);
    QApplication::restoreOverrideCursor();
    m_trxResult->setText(ok ? tr("<span style='color:#28a745'><b>OK</b></span> — %1 kHz %2")
                                  .arg(QString::number(khz, 'f', 1), mode)
                            : tr("<span style='color:#dc3545'><b>Failed</b></span> — %1").arg(err.toHtmlEscaped()));
#endif
}

QVariantMap SettingsDialog::contestFields() const
{
    return m_contestForm ? m_contestForm->values() : QVariantMap();
}
