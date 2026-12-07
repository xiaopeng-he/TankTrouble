#include "controller/LocalController.h"
#include "event/ControlEvent.h"
#include "Shell.h"
#include "spawn_checks.h"

#include <iostream>
#include <stdexcept>

namespace TankTrouble
{
    using Seat = ControlEvent::Seat;
    using Result = LocalDuelStatus::Result;

    class LocalDuelTest
    {
    public:
        static void randomSpawns()
        {
            for(const auto mode : {SoloMode::Duel, SoloMode::Easy, SoloMode::Standard, SoloMode::Practice})
            {
                LocalController game(mode);
                if(mode == SoloMode::Practice)
                {
                    game.playersInfo.at(PLAYER_TANK_ID).score_ = 2;
                    game.roundRestartTicks = 1;
                    tick(game);
                    expect(game.getPracticeStage() == PracticeStage::Free, "expected a random practice maze");
                }
                for(int round = 0; round < 4; ++round)
                {
                    if(round > 0)
                    {
                        game.roundRestartTicks = 1;
                        tick(game);
                    }
                    const auto frame = game.getObjects();
                    std::vector<Object::PosInfo> poses{
                        frame->at(PLAYER_TANK_ID)->getCurrentPosition(),
                        frame->at(AI_TANK_ID)->getCurrentPosition()
                    };
                    std::vector<std::pair<double, double>> walls;
                    for(const auto& [id, block] : game.blocks)
                        walls.emplace_back(block.center().x(), block.center().y());
                    spawn_checks::verify(poses, walls, HORIZON_GRID_NUMBER, VERTICAL_GRID_NUMBER, GRID_SIZE);
                }
            }
        }

        static void controls()
        {
            LocalController game(SoloMode::Duel);
            const auto start = game.getLocalDuelStatus().value();
            const auto names = game.getPlaysInfo();
            expect(!game.smith && game.getLocalTankId() == 0 && names.size() == 2 &&
                   names[0].nickname_ == "玩家 1" && names[1].nickname_ == "玩家 2" &&
                   start.result == Result::Playing && start.ammo[0] == 5 && start.ammo[1] == 5,
                   "both human seats must be ready on construction");
            const auto oldFrame = game.getObjects();
            const auto before1 = oldFrame->at(PLAYER_TANK_ID)->getCurrentPosition();
            const auto before2 = oldFrame->at(AI_TANK_ID)->getCurrentPosition();
            send(game, ControlEvent::Forward);
            send(game, ControlEvent::RotateCW, Seat::Two);
            tick(game);
            const auto newFrame = game.getObjects();
            const auto after1 = newFrame->at(PLAYER_TANK_ID)->getCurrentPosition();
            const auto after2 = newFrame->at(AI_TANK_ID)->getCurrentPosition();
            expect(!(before1.pos == after1.pos) && before1.angle == after1.angle &&
                   before2.pos == after2.pos && before2.angle != after2.angle,
                   "simultaneous driving and turning must stay on their own seats");
            expect(oldFrame->at(AI_TANK_ID)->getCurrentPosition() == before2, "published frame was modified");
            send(game, ControlEvent::Fire, Seat::Two);
            tick(game);
            const auto ammo = game.getLocalDuelStatus()->ammo;
            expect(ammo[0] == 5 && ammo[1] == 4, "firing used the other tank's magazine");

            game.applyPause(true);
            const auto frozen = game.getObjects();
            send(game, ControlEvent::Fire);
            send(game, ControlEvent::Forward, Seat::Two);
            tick(game, 12);
            expect(frozen == game.getObjects(), "pause advanced the duel");
            game.applyPause(false);
            tick(game);
            for(int id : {PLAYER_TANK_ID, AI_TANK_ID})
                expect(frozen->at(id)->getCurrentPosition() == game.getObjects()->at(id)->getCurrentPosition(),
                       "pause left a movement key stuck");
            expect(game.getLocalDuelStatus()->ammo == ammo, "pause queued a shot");
        }

        static void round(Seat shooter, bool bothFire)
        {
            LocalController game(SoloMode::Duel);
            placeOpponents(game);
            const auto other = shooter == Seat::One ? Seat::Two : Seat::One;
            send(game, ControlEvent::Fire, shooter);
            send(game, ControlEvent::Fire, bothFire ? other : shooter);
            for(int i = 0; i < 90 && game.getLocalDuelStatus()->result == Result::Playing; ++i)
                tick(game);
            const auto status = game.getLocalDuelStatus().value();
            const auto expected = bothFire ? Result::Draw :
                                  shooter == Seat::One ? Result::PlayerOneWins : Result::PlayerTwoWins;
            const auto scores = game.getPlaysInfo();
            expect(status.result == expected && scores[0].score_ == (expected == Result::PlayerOneWins) &&
                   scores[1].score_ == (expected == Result::PlayerTwoWins),
                   "simultaneous shots or duplicate hits awarded the wrong survivor");
            expect(status.scores[0] == scores[0].score_ && status.scores[1] == scores[1].score_,
                   "the result frame must include the point for this round");

            const auto frozen = game.getObjects();
            game.applyPause(true);
            const auto completedArena = game.getArenaFrame().generation;
            tick(game, 130);
            game.applyPause(false);
            expect(game.getObjects() == frozen, "paused result countdown advanced");
            send(game, ControlEvent::Forward, Seat::One);
            send(game, ControlEvent::RotateCCW, Seat::Two);
            send(game, ControlEvent::StopRotateCCW, Seat::Two);
            send(game, ControlEvent::Fire, Seat::One);
            tick(game, 99);
            expect(game.getObjects() == frozen, "the result frame changed before the next round");
            expect(game.getArenaFrame().generation == completedArena, "intermission changed the arena early");
            tick(game);
            expect(game.getArenaFrame().generation != completedArena, "respawns must start a fresh arena");
            const auto next = game.getLocalDuelStatus().value();
            const auto respawn = game.getObjects();
            expect(next.result == Result::Playing && next.ammo[0] == 5 && next.ammo[1] == 5 &&
                   respawn->size() == 2 && (respawn->at(PLAYER_TANK_ID)->getMovingStatus() & MOVING_FORWARD) &&
                   respawn->at(AI_TANK_ID)->getMovingStatus() == MOVING_STATIONARY,
                   "respawn must restore only held movement and discard intermission shots");
            const auto nextScores = game.getPlaysInfo();
            expect(next.scores == status.scores && nextScores[0].score_ == scores[0].score_ &&
                   nextScores[1].score_ == scores[1].score_,
                   "respawn counted the completed round again");
        }

        static void otherModes()
        {
            for(SoloMode mode : {SoloMode::Practice, SoloMode::Easy, SoloMode::Standard})
            {
                LocalController game(mode);
                const auto initial = game.getObjects()->at(AI_TANK_ID)->getCurrentPosition();
                send(game, ControlEvent::Forward, Seat::Two);
                send(game, ControlEvent::Fire, Seat::Two);
                tick(game);
                expect(!game.getLocalDuelStatus() && game.getObjects()->size() == 2 &&
                       game.getObjects()->at(AI_TANK_ID)->getCurrentPosition() == initial,
                       "second-seat controls leaked into a single-player mode");
            }
        }

        static void movingTargets()
        {
            LocalController game(SoloMode::Duel);
            placeOpponents(game);
            for(int id : {PLAYER_TANK_ID, AI_TANK_ID})
            {
                auto& tank = *game.objects.at(id);
                tank.resetNextPosition({tank.getCurrentPosition().pos, 0});
                tank.moveToNextPosition();
            }
            send(game, ControlEvent::Forward, Seat::One);
            send(game, ControlEvent::Forward, Seat::Two);
            send(game, ControlEvent::Fire, Seat::One);
            send(game, ControlEvent::Fire, Seat::Two);
            for(auto& entry : game.objects)
            {
                if(entry.second->type() != OBJ_SHELL)
                    continue;
                auto& shell = static_cast<Shell&>(*entry.second);
                const int target = shell.tankId() == PLAYER_TANK_ID ? AI_TANK_ID : PLAYER_TANK_ID;
                const auto center = game.objects.at(target)->getCurrentPosition().pos;
                // The next shell position intersects the rear of the old hull, just outside the new hull.
                shell.resetNextPosition({util::Vec(center.x() - 16.25, center.y()), 0});
                shell.moveToNextPosition();
            }
            tick(game);
            expect(game.getLocalDuelStatus()->result == Result::Draw,
                   "both shots must resolve against start-of-tick positions");
        }

        static void overlappingTanks(Seat shooter, bool bankShot)
        {
            LocalController game(SoloMode::Duel);
            const Object::PosInfo overlap(util::Vec(30, 30), 180);
            for(int id : {PLAYER_TANK_ID, AI_TANK_ID})
            {
                auto& tank = *game.objects.at(id);
                tank.resetNextPosition(overlap);
                tank.moveToNextPosition();
            }
            send(game, ControlEvent::Fire, shooter);
            if(!bankShot)
            {
                // Sample a direct shot intersecting both hulls while its shooter is still immune.
                for(auto& entry : game.objects)
                {
                    if(entry.second->type() == OBJ_SHELL)
                    {
                        entry.second->resetNextPosition(overlap);
                        entry.second->moveToNextPosition();
                    }
                }
            }
            tick(game, bankShot ? 45 : 1);
            const auto scores = game.getPlaysInfo();
            const auto status = game.getLocalDuelStatus().value();
            const auto winner = shooter == Seat::One ? Result::PlayerOneWins : Result::PlayerTwoWins;
            expect(status.result == (bankShot ? Result::Draw : winner) &&
                   scores[0].score_ == (!bankShot && shooter == Seat::One) &&
                   scores[1].score_ == (!bankShot && shooter == Seat::Two),
                   "overlapping hulls must resolve independently of seat order");
        }

        static void selfHit()
        {
            LocalController game(SoloMode::Duel);
            auto& one = *game.objects.at(PLAYER_TANK_ID);
            auto& two = *game.objects.at(AI_TANK_ID);
            one.resetNextPosition({util::Vec(330, 210), 0});
            two.resetNextPosition({util::Vec(30, 30), 180});
            one.moveToNextPosition();
            two.moveToNextPosition();
            send(game, ControlEvent::Fire, Seat::Two);
            tick(game, 45);
            expect(game.getLocalDuelStatus()->result == Result::PlayerOneWins &&
                   game.getPlaysInfo()[0].score_ == 1, "self-ricochet must give the survivor the point");
        }

    private:
        static void expect(bool ok, const char* reason) {if(!ok) throw std::runtime_error(reason);}

        static void tick(LocalController& game, int count = 1)
        {
            for(int i = 0; i < count; ++i)
                game.moveAll();
        }

        static void send(LocalController& game, ControlEvent::Operation op, Seat seat = Seat::One)
        {
            ControlEvent event(op, seat);
            game.controlEventHandler(&event);
        }

        static void placeOpponents(LocalController& game)
        {
            // Face each other across an actual open edge of this round's maze.
            for(int y = 0; y < VERTICAL_GRID_NUMBER; ++y)
            {
                for(int x = 0; x < HORIZON_GRID_NUMBER - 1; ++x)
                {
                    const util::Vec first(MAP_GRID_TO_REAL(x, y));
                    const util::Vec second(MAP_GRID_TO_REAL(x + 1, y));
                    const auto midpoint = (first + second) / 2;
                    bool blocked = false;
                    for(const auto& wall : game.blocks)
                        if(wall.second.center() == midpoint)
                            blocked = true;
                    if(blocked)
                        continue;
                    auto& p1 = game.objects.at(PLAYER_TANK_ID);
                    auto& p2 = game.objects.at(AI_TANK_ID);
                    p1->resetNextPosition({first, 0});
                    p2->resetNextPosition({second, 180});
                    p1->moveToNextPosition();
                    p2->moveToNextPosition();
                    return;
                }
            }
            throw std::runtime_error("maze has no open horizontal edge");
        }
    };
}

int main()
{
    try
    {
        using namespace TankTrouble;
        LocalDuelTest::randomSpawns();
        LocalDuelTest::controls();
        LocalDuelTest::movingTargets();
        LocalDuelTest::selfHit();
        for(Seat shooter : {Seat::One, Seat::Two})
        {
            for(bool bothFire : {false, true})
                LocalDuelTest::round(shooter, bothFire);
            for(bool bankShot : {false, true})
                LocalDuelTest::overlappingTanks(shooter, bankShot);
        }
        LocalDuelTest::otherModes();
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
