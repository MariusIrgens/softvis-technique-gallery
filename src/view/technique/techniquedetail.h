#pragma once

#include <QWidget>

class CanvasView;
class GalleryLibrary;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QScrollArea;

class TechniqueDetail final : public QWidget
{
    Q_OBJECT

public:
    enum class Mode { Browse, Suggestion };

    /*! Creates a figure viewer and an independently scrollable explanation. */
    explicit TechniqueDetail(GalleryLibrary &library, Mode mode = Mode::Browse, QWidget *parent = nullptr);

    /*! Opens a technique at its cover or the requested figure with an optional temporary explanation. */
    void open(int row, const QList<int> &results, int figure = -1, const QString &reason = {});

    /*! Returns the library row of the open card. */
    int currentRow() const;

    /*! Returns the filmstrip position independently of the saved cover. */
    int figureIndex() const;

signals:
    /*! Returns to the gallery with this row selected. */
    void back(int row);

    /*! Opens the publication list for a selected byline name. */
    void authorRequested(const QString &id);

    /*! Filters the gallery by an exact category and term identifier. */
    void tagRequested(const QString &category, const QString &id);

private:
    /*! Fills the side panel from the currently selected record. */
    void showExplanation();

    /*! Displays a figure, its caption and its page in the filmstrip. */
    void showFigure(int index);

    /*! Saves the displayed figure as the gallery cover. */
    void setCover();

    /*! Edits the selected record starting with summaries or tags. */
    void edit(bool tagsFirst);

    /*! Moves between techniques within the current query results. */
    void moveTechnique(int offset);

    GalleryLibrary &m_library;
    Mode m_mode;
    QString m_reason;
    QList<int> m_results;
    int m_row = -1;
    int m_index = -1;
    QLabel *m_title;
    QLabel *m_label;
    QLabel *m_caption;
    QLabel *m_position;
    QPushButton *m_cover;
    QPushButton *m_source;
    QPushButton *m_previous;
    QPushButton *m_next;
    QPushButton *m_earlier;
    QPushButton *m_later;
    QScrollArea *m_film;
    QHBoxLayout *m_strip;
    QList<QPushButton *> m_thumbnails;
    CanvasView *m_canvas;
    QScrollArea *m_explanation;
};
