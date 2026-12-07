//
// Created by zr on 23-2-8.
//

#include "defs.h"
#include "Data.h"
#include "LocalController.h"
#include "PracticeLayout.h"
#include "util/Math.h"
#include "util/Id.h"
#include "event/ControlEvent.h"
#include "Shell.h"
#include "smithAI/AgentSmith.h"
#include <thread>
#include <cmath>
#include <cassert>

namespace TankTrouble
{
    constexpr double SimulationStepSeconds = 0.01;
    constexpr int RoundRestartTicks = static_cast<int>(1.0 / SimulationStepSeconds);

    namespace
    {
        const util::Vec bankWallStart(300, 120);
        const util::Vec bankWallEnd(360, 120);

        using WallPositions = std::vector<std::pair<util::Vec, util::Vec>>;

        WallPositions practiceWalls(PracticeStage stage)
        {
            if(stage == PracticeStage::Ricochet)
                return {{bankWallStart, bankWallEnd}, {util::Vec(300, 180), util::Vec(300, 240)}};

            WallPositions walls;
            for(int x = 180; x < 420; x += static_cast<int>(GRID_SIZE))
                for(int y : {180, 240})
                    walls.emplace_back(util::Vec(x, y), util::Vec(x + GRID_SIZE, y));
            return walls;
        }
    }

    std::optional<PracticeLayout> practiceLayout(PracticeStage stage)
    {
        if(stage == PracticeStage::Direct)
            return PracticeLayout{{util::Vec(210, 210), 0}, {util::Vec(390, 210), 180}, std::nullopt};
        if(stage == PracticeStage::Ricochet)
        {
            const util::Vec player(258, 190);
            const double contactY = bankWallStart.y() + Block::BLOCK_WIDTH / 2.0 + Shell::RADIUS;
            const double rise = player.y() - contactY;
            return PracticeLayout{{player, 0}, {util::Vec(player.x() + 2 * rise, player.y()), 180},
                                  util::Vec(player.x() + rise, contactY)};
        }
        return std::nullopt;
    }

    static util::Vec topBorderCenter(static_cast<double>(GAME_VIEW_WIDTH) / 2, 2.0);
    static util::Vec leftBorderCenter(2.0, static_cast<double>(GAME_VIEW_HEIGHT) / 2);
    static util::Vec bottomBorderCenter(static_cast<double>(GAME_VIEW_WIDTH) / 2, 
                                        static_cast<double>(GAME_VIEW_HEIGHT) - 2 - 1);
    static util::Vec rightBorderCenter(static_cast<double>(GAME_VIEW_WIDTH) - 2 - 1, 
                                       static_cast<double>(GAME_VIEW_HEIGHT) / 2);

    LocalController::LocalController(SoloMode mode):
        Controller(),
        mode(mode),
        globalSteps(0),
        smith(mode == SoloMode::Practice ? nullptr : std::make_unique<AgentSmith>(this)),
        danger(0)
    {
        localTankId = PLAYER_TANK_ID;
        playersInfo[PLAYER_TANK_ID] = PlayerInfo("you", RED);
        const char* opponent = "Agent Smith";
        if(mode == SoloMode::Practice)
            opponent = "练习靶";
        else if(mode == SoloMode::Easy)
            opponent = "Agent Smith · 轻松";
        playersInfo[AI_TANK_ID] = PlayerInfo(opponent, GREY);
        initAll();
    }


    LocalController::~LocalController()
    {
        if(controlThread.joinable())
        {
            controlLoop->queueInLoop([this] {controlLoop->quit();});
            controlThread.join();
        }
        util::Id::reset();
    }

    void LocalController::start()
    {
        controlThread = std::thread(&LocalController::run, this);
        std::unique_lock<std::mutex> lk(mu);
        cv.wait(lk, [this] () -> bool {return this->started;});
    }

    void LocalController::setPaused(bool pause)
    {
        controlLoop->queueInLoop([this, pause] {
            paused = pause;
            if(paused)
            {
                const auto player = objects.find(PLAYER_TANK_ID);
                if(player != objects.end())
                    static_cast<Tank&>(*player->second).stop();
            }
        });
    }

    std::optional<PracticeStage> LocalController::getPracticeStage() const
    {
        if(mode == SoloMode::Practice)
            return practiceStage.load();
        return std::nullopt;
    }

    void LocalController::restartRound()
    {
        if(mode == SoloMode::Practice)
        {
            std::lock_guard<std::mutex> lock(playersInfoMu);
            const auto hits = playersInfo.at(PLAYER_TANK_ID).score_;
            practiceStage = hits == 0 ? PracticeStage::Direct :
                            hits == 1 ? PracticeStage::Ricochet : PracticeStage::Free;
        }
        globalSteps = 0;
        objects.clear();
        deletedObjs.clear();
        for(int i = 0; i < HORIZON_GRID_NUMBER; i++)
            for(int j = 0; j < VERTICAL_GRID_NUMBER; j++)
            {
                tankPossibleCollisionBlocks[i][j].clear();
                for(int k = 0; k < 8; k++)
                    shellPossibleCollisionBlocks[i][j][k].clear();
            }
        smithDodgeStrategy.reset(nullptr);
        smithContactStrategy.reset(nullptr);
        smithAttackStrategy.reset(nullptr);
        util::Id::reset();
        initAll();
    }

    void LocalController::initAll()
    {
        initBlocks();
        const auto layout = mode == SoloMode::Practice ? practiceLayout(practiceStage) : std::nullopt;
        std::vector<Object::PosInfo> pos = layout ?
                std::vector<Object::PosInfo>{layout->player, layout->target} : getRandomPositions(2);
        std::unique_ptr<Object> tank(new Tank(util::Id::getTankId(), pos[0].pos, pos[0].angle, RED));
        objects[tank->id()] = std::move(tank);
        std::unique_ptr<Object> smithTank(new Tank(util::Id::getTankId(), pos[1].pos, pos[1].angle, GREY));
        objects[smithTank->id()] = std::move(smithTank);
        danger = 0;
        if(smith)
            smith->initAStar(&blocks);
    }

    void LocalController::run()
    {
        ev::reactor::EventLoop loop;
        controlLoop = &loop;
        {
            std::unique_lock<std::mutex> lk(mu);
            started = true;
            cv.notify_all();
        }

        auto* controlEvent = new ControlEvent;
        loop.addEventListener(controlEvent,
                              [this](ev::Event* event){this->controlEventHandler(event);});

        loop.runEvery(SimulationStepSeconds, [this]{this->moveAll();});

        if(smith)
        {
            const bool easy = mode == SoloMode::Easy;
            loop.runEvery(easy ? 0.45 : 0.1, [this]() -> void {
                Object::PosInfo smithPos;
                if(!getSmithPosition(smithPos)) return;
                AgentSmith::PredictingShellList shells = smith->getIncomingShells(smithPos);
                smith->ballisticsPredict(shells, globalSteps);
                smith->getDodgeStrategy(smithPos, globalSteps);
            });

            loop.runEvery(easy ? 1.6 : 0.8, [this] () -> void {
                Object::PosInfo smithPos, myPos;
                if(!getSmithPosition(smithPos) || !getMyPosition(myPos)) return;
                smith->attack(smithPos, myPos, globalSteps);
            });
        }

        loop.loop();
        controlLoop = nullptr;
    }

    bool LocalController::getSmithPosition(Object::PosInfo& pos)
    {
        if(paused || roundRestartTicks > 0 || objects.find(AI_TANK_ID) == objects.end()) return false;
        Tank* smithTank = dynamic_cast<Tank*>(objects[AI_TANK_ID].get());
        pos = smithTank->getCurrentPosition();
        return true;
    }

    bool LocalController::getMyPosition(Object::PosInfo& pos)
    {
        if(objects.find(PLAYER_TANK_ID) == objects.end()) return false;
        Tank* me = dynamic_cast<Tank*>(objects[PLAYER_TANK_ID].get());
        pos = me->getCurrentPosition();
        return true;
    }

    std::vector<Object::PosInfo> LocalController::getRandomPositions(int num)
    {
        std::vector<Object::PosInfo> pos;
        std::unordered_set<std::pair<int, int>, PairHash> s;
        while(s.size() < num)
        {
            int x = util::getRandomNumber(0, HORIZON_GRID_NUMBER - 1);
            int y = util::getRandomNumber(0, VERTICAL_GRID_NUMBER - 1);
            s.insert(std::make_pair(x, y));
        }
        for(const auto& p: s)
        {
            int i = util::getRandomNumber(0, 3);
            pos.emplace_back(util::Vec(MAP_GRID_TO_REAL(p.first, p.second)), i * 90.0);
        }
        return pos;
    }

    void LocalController::controlEventHandler(ev::Event *event)
    {
        if(paused || roundRestartTicks > 0 || objects.find(PLAYER_TANK_ID) == objects.end()) return;
        auto* ce = dynamic_cast<ControlEvent*>(event);
        Tank* me = dynamic_cast<Tank*>(objects[PLAYER_TANK_ID].get());
        switch (ce->operation())
        {
            case ControlEvent::Forward: me->forward(true); break;
            case ControlEvent::Backward: me->backward(true); break;
            case ControlEvent::RotateCW: me->rotateCW(true); break;
            case ControlEvent::RotateCCW: me->rotateCCW(true); break;
            case ControlEvent::StopForward: me->forward(false); break;
            case ControlEvent::StopBackward: me->backward(false); break;
            case ControlEvent::StopRotateCW: me->rotateCW(false); break;
            case ControlEvent::StopRotateCCW: me->rotateCCW(false); break;
            case ControlEvent::Fire: fire(me); break;
        }
    }

    void LocalController::updateStrategy(Strategy* strategy)
    {
        if(strategy->type() == Strategy::Dodge)
            smithDodgeStrategy.reset(dynamic_cast<DodgeStrategy*>(strategy));
        else if(strategy->type() == Strategy::Contact)
            smithContactStrategy.reset(dynamic_cast<ContactStrategy*>(strategy));
        else smithAttackStrategy.reset(dynamic_cast<AttackStrategy*>(strategy));
    }

    void LocalController::fire(Tank *tank)
    {
        if(tank->remainShells() == 0)
            return;
        std::unique_ptr<Object> shell(tank->makeShell());
        objects[shell->id()] = std::move(shell);

        if(!smith || mode == SoloMode::Easy || objects.find(AI_TANK_ID) == objects.end()) return;
        Tank* smithTank = dynamic_cast<Tank*>(objects[AI_TANK_ID].get());
        AgentSmith::PredictingShellList shells = smith->getIncomingShells(smithTank->getCurrentPosition());
        smith->ballisticsPredict(shells, globalSteps);
    }

    void LocalController::moveAll()
    {
        if(paused)
            return;
        if(roundRestartTicks > 0)
        {
            if(--roundRestartTicks > 0)
                return;
            restartRound();
        }
        ev::Timestamp before = ev::Timestamp::now();
        globalSteps++;
        deletedObjs.clear();
        bool attacking = false;
        for(auto& entry: objects)
        {
            std::unique_ptr<Object>& obj = entry.second;
            if(obj->id() == AI_TANK_ID)
            {
                auto* smithTank = dynamic_cast<Tank*>(obj.get());
                if(smithDodgeStrategy)
                {
                    if(smithDodgeStrategy->update(this, smithTank, globalSteps))
                    {
                        if(smithAttackStrategy) smithAttackStrategy->cancelAttack();
                        danger = 50;
                    }
                    else danger = danger == 0 ? danger : danger - 1;
                }
                if(smithAttackStrategy && !danger)
                {
                    if(smithAttackStrategy->update(this, smithTank, globalSteps))
                        attacking = true;
                }
                if(smithContactStrategy && !danger && !attacking)
                    smithContactStrategy->update(this, smithTank, globalSteps);
            }
            Object::PosInfo cur = obj->getCurrentPosition();
            bool countdown = false;
            if(obj->type() == OBJ_SHELL)
            {
                const auto next = obj->getNextPosition(0, 0);
                auto* shell = dynamic_cast<Shell*>(obj.get());
                int id = checkShellCollision(cur, next);
                if(id < 0 || id > MAX_TANK_ID)
                {
                    obj->resetNextPosition(getBouncedPosition(cur, next, id));
                    countdown = true;
                }
                else if(id)
                {
                    if((id != shell->tankId() || shell->ttl() < Shell::INITIAL_TTL))
                    {
                        if(mode == SoloMode::Practice && practiceStage == PracticeStage::Ricochet &&
                           id == AI_TANK_ID && shell->ttl() == Shell::INITIAL_TTL)
                        {
                            // A direct shot at this target is a miss. Keep it in play for another try.
                            deletedObjs.push_back(shell->id());
                            static_cast<Tank&>(*objects.at(PLAYER_TANK_ID)).getRemainShell();
                            continue;
                        }
                        deletedObjs.push_back(id);
                        deletedObjs.push_back(shell->id());
                        if(mode != SoloMode::Practice || id == AI_TANK_ID)
                        {
                            std::lock_guard<std::mutex> lock(playersInfoMu);
                            const int scorer = id == PLAYER_TANK_ID ? AI_TANK_ID : PLAYER_TANK_ID;
                            playersInfo[scorer].score_++;
                        }
                        roundRestartTicks = RoundRestartTicks;
                        break;
                    }
                }
                if(countdown && shell->countDown() <= 0)
                {
                    deletedObjs.push_back(shell->id());
                    if(objects.find(shell->tankId()) != objects.end())
                        dynamic_cast<Tank*>(objects[shell->tankId()].get())->getRemainShell();
                }
            }
            else
            {
                obj->resetNextPosition(nextTankPosition(cur, obj->getMovingStatus()));
            }
            obj->moveToNextPosition();
        }
        for(int id: deletedObjs)
            objects.erase(id);
        std::lock_guard<std::mutex> lg(mu);
        if(!snapshot.unique())
            snapshot.reset(new ObjectList);
        assert(snapshot.unique());
        snapshot->clear();
        for(auto& entry: objects)
        {
            std::unique_ptr<Object>& obj = entry.second;
            if(obj->type() == OBJ_TANK)
                (*snapshot)[obj->id()] = std::unique_ptr<Object>(
                        new Tank(*dynamic_cast<Tank*>(obj.get())));
            else
                (*snapshot)[obj->id()] = std::unique_ptr<Object>(
                        new Shell(*dynamic_cast<Shell*>(obj.get())));
        }
        ev::Timestamp after = ev::Timestamp::now();
        //std::cout << (after - before)<< std::endl;
    }

    int LocalController::checkShellCollision(const Object::PosInfo& curPos, const Object::PosInfo& nextPos)
    {
        int collisionBlock = checkShellBlockCollision(curPos, nextPos);
        if(collisionBlock) return collisionBlock;
        return checkShellTankCollision(curPos, nextPos);
    }

    int LocalController::checkShellBlockCollision(const Object::PosInfo& curPos, const Object::PosInfo& nextPos)
    {
        if(nextPos.pos.x() < Shell::RADIUS + Block::BLOCK_WIDTH || nextPos.pos.x() > GAME_VIEW_WIDTH - 1 - Block::BLOCK_WIDTH)
            return VERTICAL_BORDER_ID;
        if(nextPos.pos.y() < Shell::RADIUS + Block::BLOCK_WIDTH || nextPos.pos.y() > GAME_VIEW_HEIGHT - 1 - Block::BLOCK_WIDTH)
            return HORIZON_BORDER_ID;

        util::Vec grid(MAP_REAL_TO_GRID(curPos.pos.x(), curPos.pos.y()));
        static double degreeRange[] = {0.0, 90.0, 180.0, 270.0, 360.0};
        static int directions[] = {RIGHT, UPWARDS_RIGHT, UPWARDS, UPWARDS_LEFT,
                                   LEFT, DOWNWARDS_LEFT, DOWNWARDS, DOWNWARDS_RIGHT};
        int dir = 0;
        for(int i = 0; i < 4; i++)
        {
            if(curPos.angle == degreeRange[i])
            {
                dir = directions[2 * i];
                break;
            }
            else if(curPos.angle > degreeRange[i] && curPos.angle < degreeRange[i + 1])
            {
                dir = directions[2 * i + 1];
                break;
            }
        }
        for(int blockId: shellPossibleCollisionBlocks[static_cast<int>(grid.x())][static_cast<int>(grid.y())][dir])
        {
            Block block = blocks[blockId];
            util::Vec v1 = block.isHorizon() ? util::Vec(1, 0) : util::Vec(0, 1);
            util::Vec v2 = block.isHorizon() ? util::Vec(0, 1) : util::Vec(1, 0);
            if(util::checkRectCircleCollision(v1, v2, block.center(), nextPos.pos,
                                              block.width(), block.height(), Shell::RADIUS))
                return blockId;
        }
        return 0;
    }

    int LocalController::checkShellTankCollision(const Object::PosInfo& curPos, const Object::PosInfo& nextPos)
    {
        for(int id = MIN_TANK_ID; id <= MAX_TANK_ID; id++)
        {
            if(objects.find(id) == objects.end())
                continue;
            Tank* tank = dynamic_cast<Tank*>(objects[id].get());
            auto axis = util::getUnitVectors(tank->getCurrentPosition().angle);
            if(util::checkRectCircleCollision(axis.first, axis.second, tank->getCurrentPosition().pos, nextPos.pos,
                                              Tank::TANK_WIDTH - 2, Tank::TANK_HEIGHT - 2, Shell::RADIUS))
                return id;
        }
        return 0;
    }

    bool LocalController::tankHitsWall(const Object::PosInfo& pose, util::Vec* separation) const
    {
        const auto hits = [&](bool horizontal, const util::Vec& center, double width, double length) {
            if(!util::checkRectRectCollision(horizontal ? 0.0 : 90.0, center, width, length,
                                             pose.angle, pose.pos, Tank::TANK_WIDTH, Tank::TANK_HEIGHT))
                return false;

            if(separation)
            {
                const auto forward = util::getUnitVector(pose.angle);
                const double cos = std::abs(forward.x()), sin = std::abs(forward.y());
                const double spanX = cos * Tank::TANK_HEIGHT + sin * Tank::TANK_WIDTH;
                const double spanY = sin * Tank::TANK_HEIGHT + cos * Tank::TANK_WIDTH;
                const auto delta = pose.pos - center;
                const double overlapX = (spanX + (horizontal ? length : width)) / 2 - std::abs(delta.x());
                const double overlapY = (spanY + (horizontal ? width : length)) / 2 - std::abs(delta.y());
                // Clear the nearer wall face, including a short wall's end cap.
                constexpr double clearance = 1e-7;
                *separation = overlapX <= overlapY ?
                        util::Vec(std::copysign(overlapX + clearance, delta.x()), 0) :
                        util::Vec(0, std::copysign(overlapY + clearance, delta.y()));
            }
            return true;
        };

        const int x = static_cast<int>(MAP_REAL_X_TO_GRID_X(pose.pos.x()));
        const int y = static_cast<int>(MAP_REAL_Y_TO_GRID_Y(pose.pos.y()));
        for(int id : tankPossibleCollisionBlocks[x][y])
        {
            const auto& wall = blocks.at(id);
            if(hits(wall.isHorizon(), wall.center(), wall.width(), wall.height()))
                return true;
        }
        return hits(false, leftBorderCenter, 4, GAME_VIEW_HEIGHT) ||
               hits(false, rightBorderCenter, 4, GAME_VIEW_HEIGHT) ||
               hits(true, topBorderCenter, 4, GAME_VIEW_WIDTH) ||
               hits(true, bottomBorderCenter, 4, GAME_VIEW_WIDTH);
    }

    Object::PosInfo LocalController::nextTankPosition(const Object::PosInfo& current, int movingStatus) const
    {
        const auto desired = Tank::getNextPosition(current, movingStatus, 0, 0);
        if(desired == current || !tankHitsWall(desired))
            return desired;

        auto pivot = current;
        if(desired.angle != current.angle)
        {
            pivot.angle = desired.angle;
            // A rotating rectangular hull may need a fraction of a pixel of clearance on two faces.
            for(int face = 0; face < 2; ++face)
            {
                util::Vec separation;
                if(!tankHitsWall(pivot, &separation))
                    break;
                const auto shifted = pivot.pos + separation;
                if((shifted - current.pos).norm() > TANK_MOVING_STEP)
                    break;
                pivot.pos = shifted;
            }
            if(tankHitsWall(pivot))
                pivot = current;
        }

        auto travel = desired.pos - current.pos;
        if(pivot.angle != desired.angle)
            travel = Tank::getNextPosition(current, movingStatus & ~(ROTATING_CW | ROTATING_CCW), 0, 0).pos -
                     current.pos;
        const double distance = travel.norm();
        if(distance == 0)
            return pivot;
        const double budget = TANK_MOVING_STEP - (pivot.pos - current.pos).norm();
        if(distance > budget)
            travel = util::Vec(travel.x() * budget / distance, travel.y() * budget / distance);

        Object::PosInfo slide(pivot.pos + travel, pivot.angle);
        if(!tankHitsWall(slide))
            return slide;
        util::Vec primary(travel.x(), 0), secondary(0, travel.y());
        if(std::abs(travel.y()) > std::abs(travel.x()))
            primary.swap(secondary);
        for(const auto& component : {primary, secondary})
        {
            if(component.x() == 0 && component.y() == 0)
                continue;
            slide.pos = pivot.pos + component;
            if(!tankHitsWall(slide))
                return slide;
        }
        return pivot;
    }

    Object::PosInfo LocalController::getBouncedPosition(const Object::PosInfo& cur, const Object::PosInfo& next, int blockId)
    {
        Object::PosInfo bounced = next;
        if(blockId < 0)
        {
            bounced.angle = (blockId == VERTICAL_BORDER_ID) ? util::angleFlipY(next.angle) : util::angleFlipX(next.angle);
            return bounced;
        }
        Block block = blocks[blockId];
        for(int i = 0; i < 4; i++)
        {
            std::pair<util::Vec, util::Vec> b = block.border(i);
            if(!util::intersectionOfSegments(cur.pos, next.pos, b.first, b.second, &bounced.pos))
                continue;
            if(i < 2)
                bounced.angle = util::angleFlipX(cur.angle);
            else
                bounced.angle = util::angleFlipY(cur.angle);
        }
        return bounced;
    }

    void LocalController::initBlocks()
    {
        WallPositions blockPositions;
        if(mode == SoloMode::Practice && practiceStage != PracticeStage::Free)
            blockPositions = practiceWalls(practiceStage);
        else
        {
            maze.generate();
            blockPositions = maze.getBlockPositions();
        }
        std::lock_guard<std::mutex> lg(blocksMu);
        blocks.clear();
        for(const auto& b: blockPositions)
        {
            Block block(util::Id::getBlockId(), b.first, b.second);
            assert(blocks.find(block.id()) == blocks.end());
            blocks[block.id()] = block;
            //将block添加到其相邻六个格子对应的碰撞可能列表中
            int gx = (block.start().x() - GRID_SIZE / 2 > 0) ?
                    MAP_REAL_X_TO_GRID_X(block.start().x() - GRID_SIZE / 2) : -1;
            int gy = (block.start().y() - GRID_SIZE / 2 > 0) ?
                     MAP_REAL_Y_TO_GRID_Y(block.start().y() - GRID_SIZE / 2) : -1;;
            if(block.isHorizon())
            {
                if(gx >= 0)
                {
                    //左上
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_RIGHT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][RIGHT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                    //左下
                    gy += 1;
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS_RIGHT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][RIGHT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                    gy -= 1;
                }
                //上中
                gx += 1;
                shellPossibleCollisionBlocks[gx][gy][DOWNWARDS].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_RIGHT].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_LEFT].push_back(block.id());
                tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                //下中
                gy += 1;
                shellPossibleCollisionBlocks[gx][gy][UPWARDS].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][UPWARDS_RIGHT].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][UPWARDS_LEFT].push_back(block.id());
                tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                gy -= 1; gx += 1;
                if(gx < HORIZON_GRID_NUMBER)
                {
                    //右上
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_LEFT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][LEFT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                    //右下
                    gy += 1;
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS_LEFT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][LEFT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                }
            }
            else
            {
                if(gy >= 0)
                {
                    //左上
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_RIGHT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][RIGHT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                    //右上
                    gx += 1;
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_LEFT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][LEFT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                    gx -= 1;
                }
                //左中
                gy += 1;
                shellPossibleCollisionBlocks[gx][gy][RIGHT].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][UPWARDS_RIGHT].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_RIGHT].push_back(block.id());
                tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                //右中
                gx += 1;
                shellPossibleCollisionBlocks[gx][gy][LEFT].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][UPWARDS_LEFT].push_back(block.id());
                shellPossibleCollisionBlocks[gx][gy][DOWNWARDS_LEFT].push_back(block.id());
                tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                gx -= 1; gy += 1;
                if(gy < VERTICAL_GRID_NUMBER)
                {
                    //左下
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][RIGHT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS_RIGHT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                    //右下
                    gx += 1;
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][LEFT].push_back(block.id());
                    shellPossibleCollisionBlocks[gx][gy][UPWARDS_LEFT].push_back(block.id());
                    tankPossibleCollisionBlocks[gx][gy].push_back(block.id());
                }
            }
        }
    }
}
