#include "starterchecks.h"
#include "model/sampledata.h"

#include <QtTest/QTest>

/*!
    \class StarterChecks
    \brief The StarterChecks class verifies the starter model.

    Use this example to test your application's data independently of its view.
*/

void StarterChecks::sampleValues()
{
    const SampleData data;
    const QList<int> expected{3, 6, 4};
    QCOMPARE(data.values(), expected);
}

QTEST_GUILESS_MAIN(StarterChecks)
