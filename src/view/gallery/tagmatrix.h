#pragma once

#include <QWidget>

class QComboBox;
class QTableWidget;
class TagExplorer;

class TagMatrix final : public QWidget
{
    Q_OBJECT

public:
    /*! Builds interchangeable row and column selectors and a scrollable count grid. */
    TagMatrix();

    /*! Lists the available dimensions using the current library vocabulary. */
    void reset(const TagExplorer &explorer);

    /*! Applies the active filter and count unit to the matrix. */
    void display(const TagExplorer &explorer, bool papers);

    /*! Identifies the category on the vertical axis. */
    QString rowKey() const;

    /*! Identifies the category on the horizontal axis. */
    QString columnKey() const;

signals:
    /*! Requests an updated table after a dimension changes. */
    void axesChanged();

    /*! Opens the matching cards with both axis terms applied. */
    void chosen(const QString &rowId, const QString &columnId);

private:
    /*! Swaps a conflicting second dimension and updates both selectors once. */
    void changeAxis(QComboBox *edited, QComboBox *other);

    QComboBox *m_rows;
    QComboBox *m_columns;
    QTableWidget *m_grid;
};
