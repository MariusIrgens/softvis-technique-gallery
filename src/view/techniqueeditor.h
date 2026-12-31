#pragma once

#include <QDialog>
#include <QJsonObject>
#include <QMap>

class GalleryLibrary;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;

class TechniqueEditor final : public QDialog
{
public:
    /*! Edits a local draft and optionally starts with the tags tab. */
    TechniqueEditor(GalleryLibrary &library, int row, bool tagsFirst, QWidget *parent);

private:
    /*! Rebuilds the terms for the selected category from the draft. */
    void showTerms(int index);

    /*! Records a checked term and enforces exclusive verified absence. */
    void changeTerm(QListWidgetItem *item);

    /*! Shows the current number of assignments beside a category. */
    void updateCount(int index);

    /*! Commits the complete draft or leaves it open on failure. */
    void save();

    GalleryLibrary &m_library;
    int m_row;
    QJsonObject m_tags;
    QLineEdit *m_name;
    QMap<QString, QPlainTextEdit *> m_text;
    QListWidget *m_categories;
    QListWidget *m_terms;
    QLabel *m_hint;
};
