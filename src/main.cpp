#include "AppPaths.h"
#include "ContestRules.h"
#include "ContestSelectDialog.h"
#include "Database.h"
#include "MainWindow.h"
#include "Translations.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>
#include <QNetworkProxyFactory>
#include <QPointer>
#include <QSettings>
#include <QTimer>

int main(int argc, char *argv[])
{
    // Remote server: MariaDB Connector/C >= 3.4 (libmariadb) requires TLS by default and refuses a
    // server without TLS ("SSL is required, but the server does not support it"), e.g. MariaDB 10
    // on a Synology NAS. Qt's QMYSQL driver has no connect option to change that; this variable
    // of the connector does. Set before any connection; a value set by the user is kept.
    if (qEnvironmentVariableIsEmpty("MARIADB_TLS_DISABLE_PEER_VERIFICATION"))
        qputenv("MARIADB_TLS_DISABLE_PEER_VERIFICATION", "1");

    QApplication app(argc, argv);
    QApplication::setOrganizationName("qTLF");
    QApplication::setApplicationName("qTLF");
    QApplication::setApplicationVersion(QTLF_VERSION);
    // All the configuration goes to one INI file:
    //   Linux ~/.config/qTLF/qTLF.ini   Windows %APPDATA%\qTLF\qTLF.ini   macOS ~/.config/qTLF/qTLF.ini
    QSettings::setDefaultFormat(QSettings::IniFormat);
    // user-interface language: Configuration › Language ([ui] language=, "" = system language)
    Translations::install(app);

    // window + taskbar icon (all sizes, Qt picks the best one)
    QIcon icon;
    for (int s : {16, 24, 32, 48, 64, 128, 256, 512})
        icon.addFile(QString(":/icons/qtlf-%1.png").arg(s), QSize(s, s));
    QApplication::setWindowIcon(icon);
    QGuiApplication::setDesktopFileName("qtlf");   // Linux/Wayland: matches qtlf.desktop
    QNetworkProxyFactory::setUseSystemConfiguration(true);   // remote data files: honour the OS proxy

    Database db;
    QString err;
    if (!db.open(AppPaths::databasePath(), &err)) {
        QMessageBox::critical(nullptr, "qTLF", QObject::tr("Cannot open database %1:\n%2")
                                                   .arg(AppPaths::databasePath(), err));
        return 1;
    }

    QPointer<MainWindow> current;

    // Shows the contest selection dialog and opens the chosen contest.
    std::function<bool()> openContest = [&]() -> bool {
        const QString root = AppPaths::rulesRoot();
        ContestSelectDialog dlg(&db, root, current);
        const int result = dlg.exec();
        if (result == ContestSelectDialog::RulesFolderChanged)
            return openContest();               // same dialog, with the new rules folder
        if (result != QDialog::Accepted)
            return false;
        ContestInfo info;
        if (!db.contest(dlg.selectedContestId(), info)) {
            QMessageBox::critical(nullptr, "qTLF", QObject::tr("Contest not found in the database."));
            return false;
        }
        ContestRules rules;
        if (!rules.load(root + "/" + info.rulesId, &err)) {
            QMessageBox::critical(nullptr, "qTLF",
                                  QObject::tr("Cannot load the rules '%1':\n%2").arg(info.rulesId, err));
            return openContest();               // back to the contest list (fix the rules, or pick another)
        }
        auto *w = new MainWindow(&db, info, rules);
        w->setAttribute(Qt::WA_DeleteOnClose);
        QObject::connect(w, &MainWindow::switchContestRequested, w, [&, w] {
            QTimer::singleShot(0, [&, w] {
                QPointer<MainWindow> old = w;
                if (openContest() && old)
                    old->close();
            });
        });
        if (current)
            current->close();
        current = w;
        w->show();
        return true;
    };

    if (!openContest())
        return 0;
    return app.exec();
}
