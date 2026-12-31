#pragma once

#include <QObject>

class StarterChecks final : public QObject
{
    Q_OBJECT

private slots:
    /*! Checks that the sample values are returned in drawing order. */
    void sampleValues();
};
