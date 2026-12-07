#include "controller/LocalController.h"
#include "util/Math.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace TankTrouble;

namespace
{
    void expect(bool condition, const char* message)
    {
        if(!condition)
            throw std::runtime_error(message);
    }

    Object::PosInfo drive(LocalController& game, Object::PosInfo pose, int input, int ticks)
    {
        for(int i = 0; i < ticks; ++i)
        {
            const auto next = game.nextTankPosition(pose, input);
            expect((next.pos - pose.pos).norm() <= TANK_MOVING_STEP + 1e-9, "step exceeded driving speed");

            const auto forward = util::getUnitVector(next.angle);
            const double halfX = (std::abs(forward.x()) * Tank::TANK_HEIGHT +
                                  std::abs(forward.y()) * Tank::TANK_WIDTH) / 2;
            const double halfY = (std::abs(forward.y()) * Tank::TANK_HEIGHT +
                                  std::abs(forward.x()) * Tank::TANK_WIDTH) / 2;
            expect(next.pos.x() - halfX >= 4 - 1e-9 && next.pos.y() - halfY >= 4 - 1e-9 &&
                   next.pos.x() + halfX <= GAME_VIEW_WIDTH - 5 + 1e-9 &&
                   next.pos.y() + halfY <= GAME_VIEW_HEIGHT - 5 + 1e-9, "crossed the arena border");
            // The first practice lane has four adjacent wall segments on either side.
            for(int x = 210; x <= 390; x += 60)
                for(int y : {180, 240})
                    expect(!util::checkRectRectCollision(0, util::Vec(x, y), 4, 64,
                            next.angle, next.pos, Tank::TANK_WIDTH, Tank::TANK_HEIGHT), "overlapped a lane wall");
            pose = next;
        }
        return pose;
    }
}

int main()
{
    try
    {
        LocalController game(SoloMode::Practice);
        Object::PosInfo open(util::Vec(100, 80), 45);
        for(int input : {MOVING_FORWARD, MOVING_BACKWARD | ROTATING_CW, ROTATING_CCW})
            expect(drive(game, open, input, 1) == Tank::getNextPosition(open, input, 0, 0),
                   "an unobstructed input changed");

        const Object::PosInfo headOn(util::Vec(18, 92), 180);
        expect(drive(game, headOn, MOVING_FORWARD, 20) == headOn, "head-on throttle caused drift");
        const auto turning = drive(game, headOn, MOVING_FORWARD | ROTATING_CW, 10);
        expect(turning.angle == 150 && turning.pos.y() < headOn.pos.y(), "could not turn at a flush wall");

        const Object::PosInfo diagonal(util::Vec(4 + 24 / std::sqrt(2.0), 92), 135);
        const auto glancing = drive(game, diagonal, MOVING_FORWARD | ROTATING_CW, 20);
        expect(glancing.angle == 75 && glancing.pos.y() < 82, "held forward and turn jammed at an oblique wall");

        // Mirror the multiplayer horizontal-wall equivalent: forward and reverse must slide alike.
        const Object::PosInfo towardLane(util::Vec(291, 160), 315);
        const Object::PosInfo backingToLane(towardLane.pos, 135);
        const auto forward = drive(game, towardLane, MOVING_FORWARD, 20);
        const auto reverse = drive(game, backingToLane, MOVING_BACKWARD, 20);
        expect((forward.pos - reverse.pos).norm() < 1e-8 && forward.pos.x() > 304 && forward.pos.y() < 162,
               "forward and reverse must slide along the lane with the tangential component");

        const auto top = drive(game, {util::Vec(325, 18), 90}, ROTATING_CW, 10);
        expect(top.angle == 60 && std::abs(top.pos.x() - 325) < 1e-9 &&
               std::abs(top.pos.y() - 21.1243557530) < 1e-8, "pure turning at the top wall diverged");

        const Object::PosInfo corner(util::Vec(18, 14), 180);
        const auto pivot = drive(game, corner, ROTATING_CCW, 10);
        expect(pivot.angle == 210 && pivot.pos.x() > 18 && pivot.pos.y() > 14, "corner blocked a legal pivot");
        expect(drive(game, pivot, MOVING_STATIONARY, 80) == pivot, "idle tank moved after corner contact");
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
