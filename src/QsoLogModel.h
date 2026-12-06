#pragma once

#include "Types.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QVector>

class Database;
class ContestRules;

// Editable table model of the QSOs of one contest; every edit is written to the database.
class QsoLogModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column {
        ColNr, ColDate, ColTime, ColBand, ColFreq, ColMode, ColCall,
        ColRstS, ColRstR, ColExchR, ColExchS, ColStatus, ColTag, ColComment, ColStation, ColDelete,
        ColCount
    };
    static constexpr int SortRole = Qt::UserRole + 1;

    QsoLogModel(Database *db, const ContestRules *rules, QObject *parent = nullptr);

    void load(int contestId);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

    bool addQso(Qso q);
    int lastAddedId() const { return m_lastAddedId; }   // id of the QSO added by the last addQso()
    bool removeQsoAt(int row);
    bool setTag(int row, bool tagged, const QString &comment);

    const QVector<Qso> &qsos() const { return m_qsos; }
    const Qso &qsoAt(int row) const { return m_qsos.at(row); }
    QString statusOf(int qsoId) const { return m_status.value(qsoId); }
    void setStatuses(const QHash<int, QString> &status);
    int nextSerial() const;
    QString lastError() const { return m_error; }

    // ---- network (LAN)
    void setNode(const QString &node) { m_node = node; }   // name given to the QSOs logged here
    // QSO / deletion received from another station: applied if newer than what is known here.
    // Returns true if the log changed. Never emits localChange / localDelete.
    // notify = false: no logChanged (many QSOs at once: call notifyChanged() at the end)
    bool applyRemote(Qso q, bool notify = true);
    bool applyRemoteDelete(const QString &uuid, qint64 updated, bool notify = true);
    void notifyChanged() { emit logChanged(); }
    const QHash<QString, qint64> &tombstones() const { return m_tombstones; }
    QString digest() const;                // fingerprint of the log (uuid + updated of every QSO)
    void noteSerialUsed(int n);            // serial number used by another station (not reused)
    static qint64 nowMs();

signals:
    void logChanged();
    // a QSO added / edited / deleted on this PC (to be sent to the other stations)
    void localChange(const Qso &q);
    void localDelete(const QString &uuid, qint64 updated);

private:
    bool commit(int row, const Qso &updated);

    Database *m_db;
    const ContestRules *m_rules;
    int m_contestId = 0;
    QVector<Qso> m_qsos;
    QHash<int, QString> m_status;
    QString m_error;
    int m_lastAddedId = -1;
    QString m_node;
    QHash<QString, qint64> m_tombstones;
    int m_reservedSerial = 0;
    int rowOfUuid(const QString &uuid) const;
    void insertSorted(const Qso &q);
};
