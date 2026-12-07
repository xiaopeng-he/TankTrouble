//
// Created by zr on 23-2-8.
//

#ifndef TANK_TROUBLE_VIEW_H
#define TANK_TROUBLE_VIEW_H
#include <gtkmm/drawingarea.h>
#include "Controller.h"
#include "KnockoutEffects.h"

namespace TankTrouble
{
    class GameArea : public Gtk::DrawingArea
    {
    public:
        explicit GameArea(Controller*, bool localDuel = false);
        void setPaused(bool value);
        static void drawRect(const Cairo::RefPtr<Cairo::Context>& cr,
                             Color color,
                             util::Vec tl, util::Vec tr, util::Vec bl, util::Vec br);

    private:
        //Override default signal handler:
        bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override;
        bool on_timeout();
        std::vector<KnockoutMark> updateKnockouts(const Controller::ArenaFrame& frame);
        Controller* ctl;
        const int localTankId;
        const bool localDuel;
        bool paused = false;
        KnockoutEffects knockoutEffects;
        uint64_t arenaGeneration = 0;
    };
}

#endif //TANK_TROUBLE_VIEW_H
