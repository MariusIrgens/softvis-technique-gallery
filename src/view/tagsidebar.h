#pragma once

#include <QFrame>
#include <QSet>

class QCheckBox;
class QJsonObject;
class QScrollArea;
class QVBoxLayout;

class TagSidebar final : public QFrame
{
    Q_OBJECT

public:
    /*! Builds a collapsible, scrollable set of tag groups. */
    TagSidebar();

    /*! Refreshes counts without forgetting expanded groups or scroll position. */
    void display(const QJsonObject &overview, bool papers, bool mixed);

signals:
    /*! Requests the current counts for a newly opened category. */
    void expanded();

    /*! Toggles a category-local term, either positively or negatively. */
    void toggled(const QString &key, const QString &id, bool exclude);

    /*! Includes or omits the bundled example in a research library. */
    void sampleChanged(bool include);

private:
    /*! Adds a checkable category and its available terms. */
    void addCategory(QVBoxLayout *layout, const QJsonObject &category, bool papers);

    QScrollArea *m_scroll;
    QCheckBox *m_sample;
    QSet<QString> m_expanded{"datasetType", "actionTarget"};
};
