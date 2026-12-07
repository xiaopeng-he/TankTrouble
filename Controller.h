//
// Created by zr on 23-3-3.
//

#ifndef TANK_TROUBLE_CONTROLLER_H
#define TANK_TROUBLE_CONTROLLER_H

#include <memory>
#include <array>
#include <unordered_map>
#include <map>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>
#include "Tank.h"
#include "Block.h"
#include "controller/Data.h"
#include "reactor/EventLoop.h"

namespace TankTrouble
{
    enum class PracticeStage { Direct, Ricochet, Free };

    struct OnlineRoundStatus
    {
        std::size_t remainingTanks;
        bool localAlive;
    };

    struct LocalDuelStatus
    {
        enum class Result { Playing, PlayerOneWins, PlayerTwoWins, Draw };
        std::array<std::optional<int>, 2> ammo;
        Result result = Result::Playing;
        std::array<uint32_t, 2> scores{};
    };

    class Controller
    {
    public:
        typedef std::unique_ptr<Object> ObjectPtr;
        typedef std::unordered_map<int, ObjectPtr> ObjectList;
        typedef std::shared_ptr<ObjectList> ObjectListPtr;

        struct ArenaFrame
        {
            ObjectListPtr objects;
            uint64_t generation;
            bool knockoutTrackingReady;
        };

        typedef std::unordered_map<int, Block> BlockList;

        Controller();

        virtual void start() = 0;
        ObjectListPtr getObjects();
        ArenaFrame getArenaFrame();
        void dispatchEvent(ev::Event* event);
        void drawBlocks(const Cairo::RefPtr<Cairo::Context>& cr);
        std::vector<PlayerInfo> getPlaysInfo();
        int getLocalTankId();
        virtual std::optional<int> getLocalAmmo();
        virtual std::optional<OnlineRoundStatus> getOnlineRoundStatus() {return std::nullopt;}
        virtual std::optional<LocalDuelStatus> getLocalDuelStatus() {return std::nullopt;}
        virtual std::optional<PracticeStage> getPracticeStage() const {return std::nullopt;}
        virtual void quitGame() {}
        virtual bool canPause() const {return false;}
        virtual void setPaused(bool) {}

        virtual ~Controller();

    protected:
        ObjectListPtr snapshot;
        uint64_t arenaGeneration = 0;
        bool knockoutTrackingReady = true;

        BlockList blocks;
        std::mutex blocksMu;

        std::mutex playersInfoMu;
        std::map<int, PlayerInfo> playersInfo;
        int localTankId = 0;

        std::mutex mu;
        std::condition_variable cv;
        bool started;
        std::thread controlThread;
        ev::reactor::EventLoop* controlLoop;
    };
}

#endif //TANK_TROUBLE_CONTROLLER_H
