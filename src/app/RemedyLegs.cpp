#include "app/RemedyLegs.h"

namespace gladocr {

RemedyLegs::RemedyLegs(const BlockWorkList::RemedyWork &work)
{
    if (!work.fix.isEmpty())
        m_legs.append({BlockWorkList::RemedyLeg::Fix, work.fix});
    if (!work.read.isEmpty())
        m_legs.append({BlockWorkList::RemedyLeg::Read, work.read});
}

bool RemedyLegs::takeNext(Leg &leg)
{
    if (m_legs.isEmpty())
        return false;
    leg = m_legs.takeFirst();
    return true;
}

}  // namespace gladocr
