#ifndef TANK_TROUBLE_KNOCKOUT_EFFECTS_H
#define TANK_TROUBLE_KNOCKOUT_EFFECTS_H

#include "util/Vec.h"
#include <chrono>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace TankTrouble
{
    struct KnockoutMark
    {
        int tankId;
        util::Vec center;
        double progress;
    };

    class KnockoutEffects
    {
    public:
        using Clock = std::chrono::steady_clock;
        using TankPositions = std::map<int, util::Vec>;
        static constexpr std::chrono::milliseconds Duration{400};

        // Supply complete tank rosters from one arena. Reset when the map or session changes.
        std::vector<KnockoutMark> update(const TankPositions& tanks, Clock::time_point now, bool paused = false);
        void reset();

    private:
        struct ActiveMark
        {
            int tankId;
            util::Vec center;
            Clock::duration age;
        };

        TankPositions previousTanks;
        std::set<int> markedThisRound;
        std::vector<ActiveMark> active;
        std::optional<Clock::time_point> lastUpdate;
        bool wasPaused = false;
    };
}

#endif
