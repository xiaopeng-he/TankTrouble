//
// Created by zr on 23-3-11.
//

#ifndef TANK_TROUBLE_PLAYER_INFO_ITEM_H
#define TANK_TROUBLE_PLAYER_INFO_ITEM_H
#include <gtkmm.h>

#include "defs.h"
#include "controller/Data.h"

namespace TankTrouble
{
    class PlayerInfoItem : public Gtk::Box
    {
    public:
        PlayerInfoItem();
        void update(const PlayerInfo& player);

    private:
        bool drawSwatch(const Cairo::RefPtr<Cairo::Context>& cr);

        Color color;
        Gtk::DrawingArea colorSwatch;
        Gtk::Label nicknameLabel;
        Gtk::Label scoreLabel;
        Gtk::Label localMarker;
    };
}

#endif //TANK_TROUBLE_PLAYER_INFO_ITEM_H
