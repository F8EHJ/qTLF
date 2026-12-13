#include "ContestSelectDialog.h"
#include "TableStyle.h"
#include "DialogFit.h"
#include <QScrollArea>

#include "Translations.h"
#include "CwConfig.h"

#include "CabrilloFieldsForm.h"
#include "Database.h"

#include <QComboBox>
#include <QDateEdit>
#include <QSet>
#include <QCheckBox>
#include <QTextDocument>

#include <cmath>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QFileDialog>
#include <QSettings>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

ContestSelectDialog::ContestSelectDialog(Database *db, const QString &rulesRoot, QWidget *parent)
    : QDialog(parent), m_db(db)
{
    setWindowTitle(tr("qTLF — Select contest"));
    QStringList errors;
    m_rules = ContestRules::discover(rulesRoot, &errors);

    auto *lay = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);
    lay->addWidget(m_tabs);

    // ---- existing contests
    auto *openPage = new QWidget;
    auto *ol = new QVBoxLayout(openPage);
    m_table = new QTableWidget(0, 6, openPage);
    TableStyle::apply(m_table);
    m_table->setHorizontalHeaderLabels({tr("Contest"), tr("Rules"), tr("Date"), tr("Call"), tr("Category"), tr("QSOs")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &ContestSelectDialog::openSelected);
    ol->addWidget(m_table);
    auto *ob = new QHBoxLayout;
    auto *del = new QPushButton(tr("Delete…"), openPage);
    auto *open = new QPushButton(tr("Open"), openPage);
    open->setDefault(true);
    del->setAutoDefault(false);
    connect(m_table, &QTableWidget::activated, this, &ContestSelectDialog::openSelected);
    connect(del, &QPushButton::clicked, this, &ContestSelectDialog::deleteSelected);
    connect(open, &QPushButton::clicked, this, &ContestSelectDialog::openSelected);
    ob->addWidget(del);
    ob->addStretch();
    ob->addWidget(open);
    ol->addLayout(ob);
    m_tabs->addTab(openPage, tr("Open existing contest"));

    // ---- new contest
    // the form scrolls (many Cabrillo fields on a small screen); the buttons stay at the bottom
    auto *newPage = new QWidget;
    auto *pageLay = new QVBoxLayout(newPage);
    auto *newContent = new QWidget;
    auto *nl = new QVBoxLayout(newContent);
    nl->setContentsMargins(0, 0, 0, 0);
    auto *form = new QFormLayout;
    m_rulesCombo = new QComboBox(newPage);
    m_rulesCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_rulesCombo->setMinimumContentsLength(24);     // long contest names do not widen the window
    for (const ContestRules &r : m_rules)
        m_rulesCombo->addItem(QString("%1  (%2)").arg(r.name, r.id), r.id);
    m_rulesInfo = new QLabel(newPage);
    m_rulesInfo->setWordWrap(true);
    m_rulesInfo->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    DialogFit::heightFollowsWidth(m_rulesInfo);
    m_rulesInfo->setTextInteractionFlags(Qt::TextBrowserInteraction);
    m_rulesInfo->setOpenExternalLinks(true);
    m_date = new QDateEdit(QDate::currentDate(), newPage);
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat("yyyy-MM-dd");
    m_name = new QLineEdit(newPage);
    m_call = new QLineEdit(QSettings().value("station/call").toString(), newPage);
    m_exch = new QLineEdit(newPage);
    m_exchLabel = new QLabel(newPage);
    for (QLineEdit *e : {m_call, m_exch}) {
        connect(e, &QLineEdit::textEdited, e, [e](const QString &t) {
            const int p = e->cursorPosition();
            e->setText(t.toUpper());
            e->setCursorPosition(p);
        });
    }
    form->addRow(tr("Contest rules"), m_rulesCombo);
    form->addRow(QString(), m_rulesInfo);
    form->addRow(tr("Contest date"), m_date);
    // periods of the contest with their week days, and the start-day hint (schedule.start_weekday)
    m_schedule = new QLabel(newPage);
    m_schedule->setWordWrap(false);            // one line per period (the page scrolls)
    m_schedule->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_schedule->setTextFormat(Qt::RichText);
    form->addRow(QString(), m_schedule);
    form->addRow(tr("Log name"), m_name);
    form->addRow(tr("My callsign"), m_call);
    form->addRow(m_exchLabel, m_exch);
    m_fields = new CabrilloFieldsForm(form, newPage);  // Cabrillo fields of the contest (cabrillo.fields)
    // cw_messages of the contest: replace F1… (and the INI) only if the operator asks for it
    m_importCw = new QCheckBox(newPage);
    m_importCw->setToolTip(tr("Your messages (Configuration › CW messages) are replaced by those of the contest. "
                              "They can be imported again later from Configuration › CW messages."));
    nl->addLayout(form);
    nl->addWidget(m_importCw);
    nl->addStretch();
    if (m_rules.isEmpty()) {
        // the contest folders are not part of qTLF: tell where to put them
        auto *none = new QLabel(tr("No contest found in the rules folder:\n%1\n\n"
                                   "The contest folders (rules) are installed separately from qTLF: copy them "
                                   "into this folder, or choose their folder with the button Rules folder… below.").arg(rulesRoot), newPage);
        none->setStyleSheet("color: #dc3545;");
        none->setWordWrap(true);
        none->setTextInteractionFlags(Qt::TextSelectableByMouse);
        nl->addWidget(none);
    }
    if (!errors.isEmpty()) {
        auto *err = new QLabel(tr("Some rules could not be loaded:\n%1").arg(errors.join('\n')), newPage);
        err->setStyleSheet("color: #dc3545;");
        err->setWordWrap(true);
        nl->addWidget(err);
    }
    auto *nb = new QHBoxLayout;
    auto *rulesDir = new QLabel(tr("Rules folder: %1").arg(rulesRoot), newPage);
    rulesDir->setEnabled(false);
    rulesDir->setToolTip(rulesRoot);
    rulesDir->setMinimumWidth(40);             // a long path does not widen the window (clipped, full path in the tooltip)
    // the contest folders are not part of qTLF: their folder can be chosen here (no contest needed)
    auto *pickRules = new QPushButton(tr("Rules folder…"), newPage);
    pickRules->setAutoDefault(false);
    pickRules->setToolTip(tr("Choose the folder that contains the contest folders (same as Configuration › "
                             "Paths › Rules folder)"));
    connect(pickRules, &QPushButton::clicked, this, [this, rulesRoot] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Rules folder"), rulesRoot);
        if (d.isEmpty())
            return;
        QSettings().setValue("paths/rules", d);
        done(RulesFolderChanged);               // main.cpp shows the dialog again with this folder
    });
    auto *create = new QPushButton(tr("Create && open"), newPage);
    connect(create, &QPushButton::clicked, this, &ContestSelectDialog::createContest);
    nb->addWidget(rulesDir, 1);
    nb->addWidget(pickRules);
    nb->addWidget(create);
    pageLay->addWidget(DialogFit::scroll(newContent), 1);
    pageLay->addLayout(nb);
    m_tabs->addTab(newPage, tr("New contest"));

    connect(m_rulesCombo, &QComboBox::currentIndexChanged, this, &ContestSelectDialog::onRulesChanged);
    connect(m_date, &QDateEdit::dateChanged, this, [this] {
        if (const ContestRules *r = currentRules())
            m_name->setText(QString("%1 %2").arg(r->shortName).arg(m_date->date().year()));
        updateSchedule();
    });

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(bb);

    refreshExisting();
    onRulesChanged();
    m_tabs->setCurrentIndex(m_table->rowCount() > 0 ? 0 : 1);
    if (m_table->rowCount() > 0)
        m_table->setFocus();
    else
        m_call->setFocus();
    // as high as the new-contest form needs, never more than the screen (then: scroll bar)
    DialogFit::fit(this, QSize(820, qMax(520, newContent->sizeHint().height() + 170)));
}

const ContestRules *ContestSelectDialog::currentRules() const
{
    const QString id = m_rulesCombo->currentData().toString();
    for (const ContestRules &r : m_rules)
        if (r.id == id)
            return &r;
    return nullptr;
}

void ContestSelectDialog::refreshExisting()
{
    const auto list = m_db->contests();
    m_table->setRowCount(list.size());
    int row = 0;
    for (const ContestInfo &c : list) {
        const QStringList cells = {c.name, c.rulesId, c.date.toString("yyyy-MM-dd"), c.myCall, c.category,
                                   QString::number(c.qsoCount)};
        for (int col = 0; col < cells.size(); ++col) {
            auto *it = new QTableWidgetItem(cells[col]);
            it->setData(Qt::UserRole, c.id);
            m_table->setItem(row, col, it);
        }
        ++row;
    }
    if (row > 0)
        m_table->selectRow(0);
}

void ContestSelectDialog::onRulesChanged()
{
    const ContestRules *r = currentRules();
    if (!r) {
        m_rulesInfo->setText(tr("No contest definition found in the rules folder."));
        return;
    }
    QString info = r->description.toHtmlEscaped();
    if (!r->url.isEmpty())
        info += QString("<br><a href=\"%1\">%1</a>").arg(r->url.toHtmlEscaped());
    m_rulesInfo->setText(info);
    DialogFit::updateHeight(m_rulesInfo);       // other contest, same width: new height now
    m_fields->setFields(r->cabrilloFields);
    m_date->setDate(r->nextDefaultDate(QDate::currentDate()));
    m_name->setText(QString("%1 %2").arg(r->shortName).arg(m_date->date().year()));
    updateSchedule();
    const bool fixed = r->exchSentType == "fixed";
    m_exchLabel->setText(fixed ? r->exchSentLabel : tr("Exchange sent"));
    m_importCw->setVisible(!r->cwMessages.isEmpty());
    m_importCw->setChecked(false);
    if (!r->cwMessages.isEmpty()) {
        QStringList keys;
        for (auto it = r->cwMessages.cbegin(); it != r->cwMessages.cend(); ++it)
            keys << CwConfig::messageName(it.key());
        m_importCw->setText(tr("Import the %n CW message(s) of this contest — they replace yours", nullptr,
                               int(r->cwMessages.size())));
        m_importCw->setToolTip(tr("%1\n\nYour messages (Configuration › CW messages) are replaced by those of the "
                                  "contest. They can be imported again later from Configuration › CW messages.")
                                   .arg(keys.join(", ")));
    }
    m_exch->setEnabled(fixed);
    m_exch->setPlaceholderText(fixed ? r->exchSentPrompt
                                     : tr("serial number starting at %1").arg(r->formatSerial(r->serialStart)));
    if (!fixed)
        m_exch->clear();
}

void ContestSelectDialog::updateSchedule()
{
    const ContestRules *r = currentRules();
    if (!r || r->periods.isEmpty()) {
        m_schedule->clear();
        m_schedule->hide();
        return;
    }
    const QDate d = m_date->date();
    const QDateTime day0(r->day0(d), QTime(0, 0), Qt::UTC);     // start_weekday: the contest's day 1
    const int span = r->spanDays();
    auto when = [](const QDateTime &t) {
        return QString("%1 %2").arg(Translations::dayName(t.date().dayOfWeek(), true), t.toString("yyyy-MM-dd HH:mm"));
    };
    QStringList lines;
    const auto periods = r->periodsUtc(d);
    QSet<QDate> startDays;                     // "Day n:" only when the periods start on several days
    for (const auto &p : periods)
        startDays.insert(p.first.date());
    const bool numbered = span > 1 && startDays.size() > 1;
    for (const auto &p : periods) {
        const int day = int(day0.daysTo(QDateTime(p.first.date(), QTime(0, 0), Qt::UTC))) + 1;
        const QString range = p.first.date() == p.second.addSecs(-1).date()
                                  ? QString("%1–%2").arg(when(p.first), p.second.toString("HH:mm"))
                                  : QString("%1 → %2").arg(when(p.first), when(p.second));
        lines << (numbered ? tr("Day %1: %2 UTC").arg(day).arg(range) : tr("%1 UTC").arg(range));
    }
    QString html = lines.join("<br>").toHtmlEscaped().replace("&lt;br&gt;", "<br>");
    // start_weekday: nothing is moved, the operator is only told where his date is in the contest
    const QDate start = r->day0(d);
    if (start != d) {
        const QString startDay = Translations::dayName(start.dayOfWeek(), false, false);
        const int n = r->contestDay(d);
        const QString msg = n > 0
            ? tr("%1 %2 is day %3 of this contest (it started on %4 %5):\nyour log does not start on the first day.")
                  .arg(Translations::dayName(d.dayOfWeek()), d.toString("yyyy-MM-dd")).arg(n)
                  .arg(startDay, start.toString("yyyy-MM-dd"))
            : tr("%1 %2 is not a day of this contest (it starts on a %3):\nevery QSO will be OUT OF PERIOD.\n"
                 "Choose a day of the contest, or remove start_weekday from contest.json.")
                  .arg(Translations::dayName(d.dayOfWeek()), d.toString("yyyy-MM-dd"), startDay);
        html += QString("<br><span style='color:%1'><b>%2</b></span>")
                    .arg(n > 0 ? "#b8860b" : "#dc3545", msg.toHtmlEscaped().replace("\n", "<br>"));
    }
    m_schedule->setText(html);
    m_schedule->show();
    // room for every line, and the dialog grows if needed (the tab page does not ask for it)
    QTextDocument doc;                         // exact height of the rich text (one line per entry)
    doc.setDefaultFont(m_schedule->font());
    doc.setDocumentMargin(0);
    doc.setHtml(html);
    m_schedule->setFixedHeight(int(std::ceil(doc.size().height())) + 6);   // the page scrolls if needed
}

void ContestSelectDialog::openSelected()
{
    const auto items = m_table->selectedItems();
    if (items.isEmpty())
        return;
    m_selected = items.first()->data(Qt::UserRole).toInt();
    accept();
}

void ContestSelectDialog::deleteSelected()
{
    const auto items = m_table->selectedItems();
    if (items.isEmpty())
        return;
    const int id = items.first()->data(Qt::UserRole).toInt();
    const QString name = m_table->item(items.first()->row(), 0)->text();
    const QString n = m_table->item(items.first()->row(), 5)->text();
    if (QMessageBox::warning(this, tr("Delete contest"),
                             tr("Delete contest \"%1\" and its %2 QSO(s)?\nThis cannot be undone.").arg(name, n),
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    if (!m_db->deleteContest(id))
        QMessageBox::critical(this, tr("Database error"), m_db->lastError());
    refreshExisting();
}

void ContestSelectDialog::createContest()
{
    const ContestRules *r = currentRules();
    if (!r)
        return;
    ContestInfo c;
    c.rulesId = r->id;
    c.name = m_name->text().trimmed();
    c.date = m_date->date();
    c.myCall = m_call->text().trimmed().toUpper();
    c.fields = m_fields->values();
    QStringList cat;                                   // short summary for the contest list
    for (auto it = c.fields.cbegin(); it != c.fields.cend(); ++it)
        if (it.key().startsWith("CATEGORY-") && !it.value().toString().isEmpty())
            cat << it.value().toString();
    c.category = cat.join(' ');
    c.exchSent = m_exch->text().trimmed().toUpper();
    if (c.myCall.isEmpty()) {
        QMessageBox::warning(this, tr("New contest"), tr("Please enter your callsign."));
        m_call->setFocus();
        return;
    }
    if (r->exchSentType == "fixed" && c.exchSent.isEmpty()) {
        QMessageBox::warning(this, tr("New contest"), tr("Please enter: %1").arg(r->exchSentLabel));
        m_exch->setFocus();
        return;
    }
    if (c.name.isEmpty())
        c.name = QString("%1 %2").arg(r->shortName).arg(c.date.year());
    const int id = m_db->createContest(c);
    if (id <= 0) {
        QMessageBox::critical(this, tr("Database error"), m_db->lastError());
        return;
    }
    QSettings().setValue("station/call", c.myCall);
    if (!r->cwMessages.isEmpty() && m_importCw->isChecked()) {
        CwConfig cw = CwConfig::load();
        cw.importMessages(r->cwMessages);
        cw.save();                                     // qTLF.ini: the new window starts with them
    }
    m_selected = id;
    accept();
}
