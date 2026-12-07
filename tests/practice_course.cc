#include "controller/LocalController.h"
#include "controller/PracticeLayout.h"
#include "event/ControlEvent.h"
#include "Shell.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace TankTrouble
{
    // Drive the normal event handlers and simulation clock without depending on wall-clock time.
    class PracticeCourseTest
    {
    public:
        void run(int bankAngle, bool checkRetries)
        {
            expect(ctl.getPracticeStage() == PracticeStage::Direct, "fresh session must start at direct fire");
            tick(1);
            if(checkRetries)
            {
                turn(90);
                input(ControlEvent::Fire);
                tick(80);
                expect(!alive(PLAYER_TANK_ID), "direct lane should return a sideways shot to the player");
                tick(100);
                checkReset(PracticeStage::Direct, 0);
            }

            input(ControlEvent::Fire);
            tick(175);
            expect(!alive(AI_TANK_ID), "straight opening shot must hit the target");
            tick(100);
            checkReset(PracticeStage::Ricochet, 1);

            if(checkRetries)
            {
                input(ControlEvent::Fire);
                tick(70);
                expect(!alive(PLAYER_TANK_ID) && alive(AI_TANK_ID),
                       "straight opening shot in bank drill should bounce off the barrier");
                tick(100);
                checkReset(PracticeStage::Ricochet, 1);

                // Drive around the barrier and hit the target directly from below it.
                turn(-90);
                drive(80);
                turn(90);
                drive(131);
                turn(90);
                input(ControlEvent::Fire);
                tick(100);
                expect(alive(AI_TANK_ID) && score() == 1 && ctl.getLocalAmmo() == Tank::MaxAmmo,
                       "non-banked hit must leave the target in play and recycle the shell");
                // Turn back and fire at the bottom border for a fresh attempt.
                turn(180);
                input(ControlEvent::Fire);
                tick(300);
                expect(!alive(PLAYER_TANK_ID), "border bounce must hit the player");
                tick(100);
                checkReset(PracticeStage::Ricochet, 1);
            }

            turn(bankAngle);
            input(ControlEvent::Fire);
            bool bounced = false;
            for(int i = 0; i < 240 && alive(AI_TANK_ID); ++i)
            {
                tick(1);
                for(const auto& entry : *ctl.getObjects())
                    if(entry.second->type() == OBJ_SHELL)
                        bounced |= static_cast<const Shell&>(*entry.second).ttl() < Shell::INITIAL_TTL;
            }
            expect(bounced && !alive(AI_TANK_ID), "aimed shot must hit the bank wall and then the target");
            tick(100);
            expect(ctl.getPracticeStage() == PracticeStage::Free && score() == 2 &&
                   alive(PLAYER_TANK_ID) && alive(AI_TANK_ID) && !practiceLayout(PracticeStage::Free),
                   "completing both shots must open random free practice");
        }

    private:
        LocalController ctl{SoloMode::Practice};

        static void expect(bool condition, const char* message)
        {
            if(!condition)
                throw std::runtime_error(message);
        }

        void tick(int count)
        {
            for(int i = 0; i < count; ++i)
                ctl.moveAll();
        }

        void input(ControlEvent::Operation operation)
        {
            ControlEvent event(operation);
            ctl.controlEventHandler(&event);
        }

        void turn(int degrees)
        {
            input(degrees < 0 ? ControlEvent::RotateCW : ControlEvent::RotateCCW);
            tick(std::abs(degrees) / Tank::ROTATING_STEP);
            input(degrees < 0 ? ControlEvent::StopRotateCW : ControlEvent::StopRotateCCW);
        }

        void drive(int ticks)
        {
            input(ControlEvent::Forward);
            tick(ticks);
            input(ControlEvent::StopForward);
        }

        bool alive(int id) {return ctl.getObjects()->count(id) != 0;}

        unsigned score()
        {
            const auto players = ctl.getPlaysInfo();
            expect(players.size() == 2 && players[0].isLocalPlayer_ && players[1].score_ == 0,
                   "stationary practice target must never receive points");
            return players[0].score_;
        }

        void checkReset(PracticeStage stage, unsigned hits)
        {
            const auto layout = practiceLayout(stage).value();
            const auto objects = ctl.getObjects();
            expect(ctl.getPracticeStage() == stage && score() == hits &&
                   objects->at(PLAYER_TANK_ID)->getCurrentPosition() == layout.player &&
                   objects->at(AI_TANK_ID)->getCurrentPosition() == layout.target,
                   "round restart must restore the expected exercise and score");
        }
    };
}

int main()
{
    try
    {
        for(int degrees : {42, 45, 48})
            TankTrouble::PracticeCourseTest().run(degrees, degrees == 45);
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
