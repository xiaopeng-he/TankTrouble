#ifndef TANK_TROUBLE_PRACTICE_LAYOUT_H
#define TANK_TROUBLE_PRACTICE_LAYOUT_H

#include "Controller.h"

namespace TankTrouble
{
    struct PracticeLayout
    {
        Object::PosInfo player;
        Object::PosInfo target;
        std::optional<util::Vec> bouncePoint;
    };

    // Free practice uses the same random maze and spawns as a duel.
    std::optional<PracticeLayout> practiceLayout(PracticeStage stage);
}

#endif
