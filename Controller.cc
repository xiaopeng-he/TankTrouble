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

    void Controller::dispatchEvent(ev::Event* event) {controlLoop->dispatchEvent(event);}

    Controller::BlockList* Controller::getBlocks()
    {
        std::lock_guard<std::mutex> lg(blocksMu);
        return &blocks;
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