#include <QtTest>

#include "app/RemedyLegs.h"

using namespace gladocr;

namespace {

BlockWorkList::Task task(int page, int box)
{
    return BlockWorkList::Task{page, box};
}

}  // namespace

// The plan of a remedy run: the fix leg first, the read leg second
// (ADR 344).
class TestRemedyLegs : public QObject
{
    Q_OBJECT

private slots:
    void theFixLegComesFirst();
    void theReadLegRunsAlone();
    void anEmptyWorkHasNoLegs();
    void theStopDropsThePendingLeg();
};

void TestRemedyLegs::theFixLegComesFirst()
{
    BlockWorkList::RemedyWork work;
    work.fix = {task(0, 1)};
    work.read = {task(0, 2), task(1, 0)};

    RemedyLegs legs(work);
    QVERIFY(legs.hasNext());

    RemedyLegs::Leg leg;
    QVERIFY(legs.takeNext(leg));
    QCOMPARE(int(leg.protocol), int(BlockWorkList::RemedyLeg::Fix));
    QCOMPARE(leg.tasks.size(), 1);
    QCOMPARE(leg.tasks.first().box, 1);

    QVERIFY(legs.hasNext());
    QVERIFY(legs.takeNext(leg));
    QCOMPARE(int(leg.protocol), int(BlockWorkList::RemedyLeg::Read));
    QCOMPARE(leg.tasks.size(), 2);

    QVERIFY(!legs.hasNext());
    QVERIFY(!legs.takeNext(leg));
}

void TestRemedyLegs::theReadLegRunsAlone()
{
    BlockWorkList::RemedyWork work;
    work.read = {task(0, 0)};

    RemedyLegs legs(work);
    RemedyLegs::Leg leg;
    QVERIFY(legs.takeNext(leg));
    QCOMPARE(int(leg.protocol), int(BlockWorkList::RemedyLeg::Read));
    QVERIFY(!legs.hasNext());
}

void TestRemedyLegs::anEmptyWorkHasNoLegs()
{
    RemedyLegs legs(BlockWorkList::RemedyWork{});
    QVERIFY(!legs.hasNext());
    RemedyLegs::Leg leg;
    QVERIFY(!legs.takeNext(leg));
}

void TestRemedyLegs::theStopDropsThePendingLeg()
{
    BlockWorkList::RemedyWork work;
    work.fix = {task(0, 0)};
    work.read = {task(0, 1)};

    RemedyLegs legs(work);
    legs.dropPending();
    QVERIFY(!legs.hasNext());
}

QTEST_MAIN(TestRemedyLegs)

#include "test_remedy_legs.moc"
