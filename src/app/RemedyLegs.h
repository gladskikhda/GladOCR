#pragma once

#include <QList>

#include "app/BlockWorkList.h"

namespace gladocr {

// The legs of one remedy run and their order (ADR 344): the fix leg first,
// the read leg second. The class is the plan, not the runner: it says what
// comes next and forgets the leg that has run.
class RemedyLegs
{
public:
    // One leg: the protocol and the blocks it takes.
    struct Leg {
        BlockWorkList::RemedyLeg protocol = BlockWorkList::RemedyLeg::Fix;
        QList<BlockWorkList::Task> tasks;
    };

    explicit RemedyLegs(const BlockWorkList::RemedyWork &work);

    // The next leg, taken out of the plan.
    bool takeNext(Leg &leg);
    bool hasNext() const { return !m_legs.isEmpty(); }
    // The stop dropped the leg that had not started yet.
    void dropPending() { m_legs.clear(); }

private:
    QList<Leg> m_legs;
};

}  // namespace gladocr
