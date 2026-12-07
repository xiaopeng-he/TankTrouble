#include "KnockoutEffects.h"
#include <algorithm>

namespace TankTrouble
{
    std::vector<KnockoutMark> KnockoutEffects::update(const TankPositions& tanks, Clock::time_point now, bool paused)
    {
        if(lastUpdate && !wasPaused)
        {
            const auto elapsed = now - *lastUpdate;
            for(auto& mark : active)
                mark.age += elapsed;
        }
        lastUpdate = now;
        wasPaused = paused;

        active.erase(std::remove_if(active.begin(), active.end(), [](const ActiveMark& mark) {
            return mark.age >= Duration;
        }), active.end());
        // A delayed network frame can briefly show an eliminated tank again.
        for(const auto& [id, center] : previousTanks)
            if(tanks.count(id) == 0 && markedThisRound.insert(id).second)
                active.push_back({id, center, Clock::duration::zero()});
        previousTanks = tanks;

        std::vector<KnockoutMark> visible;
        visible.reserve(active.size());
        for(const auto& mark : active)
            visible.push_back({mark.tankId, mark.center, std::chrono::duration<double>(mark.age) / Duration});
        return visible;
    }

    void KnockoutEffects::reset()
    {
        previousTanks.clear();
        markedThisRound.clear();
        active.clear();
        lastUpdate.reset();
        wasPaused = false;
    }
}
