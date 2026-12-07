//
// Created by zr on 23-2-8.
//

#ifndef TANK_TROUBLE_LOCAL_CONTROLLER_H
#define TANK_TROUBLE_LOCAL_CONTROLLER_H
#include <atomic>
#include <memory>
#include <vector>
#include <unordered_map>
#include "Controller.h"
#include "Object.h"
#include "util/Vec.h"
#include "Maze.h"
#include "defs.h"
#include "smithAI/DodgeStrategy.h"
#include "smithAI/ContactStrategy.h"
#include "smithAI/AttackStrategy.h"
#include "smithAI/AStar.h"

#define UPWARDS             0
#define UPWARDS_LEFT        1
#define LEFT                2
#define DOWNWARDS_LEFT      3
#define DOWNWARDS           4
#define DOWNWARDS_RIGHT     5
#define RIGHT               6
#define UPWARDS_RIGHT       7

#define PLAYER_TANK_ID      1
#define AI_TANK_ID          2

namespace TankTrouble
{
    class AgentSmith;

    enum class SoloMode { Practice, Easy, Standard };

    class LocalController : public Controller {
    public:
        explicit LocalController(SoloMode mode = SoloMode::Standard);
        ~LocalController() override;
        void start() override;
        // Predict a simulation step for a tank in this arena, on the simulation thread.
        Object::PosInfo nextTankPosition(const Object::PosInfo& current, int movingStatus) const;
        bool canPause() const override {return true;}
        void setPaused(bool pause) override;
        std::optional<PracticeStage> getPracticeStage() const override;

    private:
        void restartRound();
        void initAll();
        void run();
        void moveAll();
        void controlEventHandler(ev::Event* event);
        void updateStrategy(Strategy* strategy);
        void fire(Tank* tank);

        int checkShellCollision(const Object::PosInfo& curPos, const Object::PosInfo& nextPos);
        int checkShellBlockCollision(const Object::PosInfo& curPos, const Object::PosInfo& nextPos);
        int checkShellTankCollision(const Object::PosInfo& curPos, const Object::PosInfo& nextPos);

        bool tankHitsWall(const Object::PosInfo& pose, util::Vec* separation = nullptr) const;
        Object::PosInfo getBouncedPosition(const Object::PosInfo& cur, const Object::PosInfo& next, int blockId);

        void initBlocks();
        struct PairHash
        {
            template<typename T1, typename T2>
            size_t operator()(const std::pair<T1, T2>& p) const
            {
                return std::hash<T1>()(p.first) ^ std::hash<T2>()(p.second);
            }
        };
        static std::vector<Object::PosInfo> getRandomPositions(int num);
        bool getSmithPosition(Object::PosInfo& pos);
        bool getMyPosition(Object::PosInfo& pos);

        const SoloMode mode;
        std::atomic<PracticeStage> practiceStage{PracticeStage::Direct};
        Maze maze;
        std::vector<int> deletedObjs;
        ObjectList objects;
        std::vector<int> shellPossibleCollisionBlocks[HORIZON_GRID_NUMBER][VERTICAL_GRID_NUMBER][8];
        std::vector<int> tankPossibleCollisionBlocks[HORIZON_GRID_NUMBER][VERTICAL_GRID_NUMBER];
        uint64_t globalSteps;
        bool paused = false;
        int roundRestartTicks = 0;

        friend class AgentSmith;
        friend class DodgeStrategy;
        friend class ContactStrategy;
        friend class AttackStrategy;
        friend class PracticeCourseTest;
        std::unique_ptr<AgentSmith> smith;
        int danger;
        std::unique_ptr<DodgeStrategy> smithDodgeStrategy;
        std::unique_ptr<ContactStrategy> smithContactStrategy;
        std::unique_ptr<AttackStrategy> smithAttackStrategy;
    };
}

#endif //TANK_TROUBLE_LOCAL_CONTROLLER_H
