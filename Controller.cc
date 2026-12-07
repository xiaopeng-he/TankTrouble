//
// Created by zr on 23-3-9.
//
#include "Controller.h"

namespace TankTrouble
{
    Controller::Controller():
        started(false),
        controlLoop(nullptr),
        snapshot(new ObjectList) {}

    Controller::ObjectListPtr Controller::getObjects()
    {
        std::lock_guard<std::mutex> lg(mu);
        return snapshot;
    }

    Controller::ArenaFrame Controller::getArenaFrame()
    {
        std::lock_guard<std::mutex> lock(mu);
        return {snapshot, arenaGeneration, knockoutTrackingReady};
    }

    void Controller::dispatchEvent(ev::Event* event) {controlLoop->dispatchEvent(event);}

    void Controller::drawBlocks(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        std::lock_guard<std::mutex> lock(blocksMu);
        for(const auto& entry : blocks)
            entry.second.draw(cr);
    }

    std::vector<PlayerInfo> Controller::getPlaysInfo()
    {
        std::vector<PlayerInfo> info;
        std::lock_guard<std::mutex> lg(playersInfoMu);
        for(const auto& entry: playersInfo)
        {
            info.push_back(entry.second);
            info.back().isLocalPlayer_ = entry.first == localTankId;
        }
        return info;
    }

    int Controller::getLocalTankId()
    {
        std::lock_guard<std::mutex> lg(playersInfoMu);
        return localTankId;
    }

    std::optional<int> Controller::getLocalAmmo()
    {
        const auto objects = getObjects();
        const auto tank = objects->find(getLocalTankId());
        if(tank != objects->end())
            return static_cast<const Tank&>(*tank->second).remainShells();
        return std::nullopt;
    }

    Controller::~Controller()
    {
        if(controlThread.joinable())
        {
            controlLoop->quit();
            controlThread.join();
        }
    }
}
