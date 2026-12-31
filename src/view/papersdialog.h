#pragma once

#include <QDialog>
#include <QJsonObject>

class ImportQueue;
class QListWidget;
class QPushButton;
class QLabel;

class PapersDialog final : public QDialog
{
public:
    /*! Lists all committed papers and unfinished jobs for the locked library. */
    PapersDialog(const QString &root, ImportQueue &queue, const QString &summary, QWidget *parent);

    /*! Returns the job chosen for a retry or the paused batch. */
    QStringList retryIds() const;

private:
    /*! Preserves the selection while a new job starts or finishes. */
    void refresh();

    /*! Shows the selected job's issues and applicable recovery action. */
    void describe();

    QString m_root;
    ImportQueue &m_queue;
    QList<QJsonObject> m_records;
    QListWidget *m_list;
    QLabel *m_detail;
    QPushButton *m_view;
    QPushButton *m_retry;
    QPushButton *m_resume;
    QStringList m_ids;
};
