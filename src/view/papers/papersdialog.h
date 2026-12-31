#pragma once

#include <QDialog>
#include <QJsonObject>

class ImportQueue;
class QListWidget;
class QPushButton;
class QLabel;

class PapersDialog final : public QDialog
{
    Q_OBJECT

public:
    /*! Lists all committed papers and unfinished jobs for the locked library. */
    PapersDialog(const QString &root, ImportQueue &queue, const QString &summary, QWidget *parent);

    /*! Returns a single retry, all failed imports or the jobs selected for resumption. */
    QStringList retryIds() const;

    /*! Returns the selected paper ID while this dialog is visible. */
    QString selectedPaperId() const;

    /*! Returns the publication explicitly offered to a local review. */
    QString reviewPaperId() const;

private:
    /*! Preserves the selection while a new job starts or finishes. */
    void refresh();

    /*! Shows the selected job's issues and applicable recovery action. */
    void describe();

    QString m_root;
    ImportQueue &m_queue;
    QList<QJsonObject> m_records;
    QLabel *m_heading;
    QPushButton *m_removed;
    QListWidget *m_list;
    QLabel *m_detail;
    QPushButton *m_view;
    QPushButton *m_review;
    QString m_reviewId;
    QPushButton *m_retry;
    QPushButton *m_skip;
    QPushButton *m_retryFailed;
    QPushButton *m_resume;
    QStringList m_failedIds;
    QStringList m_resumeIds;
    QStringList m_ids;
};
