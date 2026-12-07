//
// Created by zr on 23-2-8.
//

#include "GameArea.h"
#include <glibmm/main.h>
#include <iostream>

namespace TankTrouble
{
    GameArea::GameArea(Controller* c): ctl(c)
    {
        Glib::signal_timeout().connect(
                sigc::mem_fun(*this, &GameArea::on_timeout),
                10);
    }

    static void drawFloor(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        cr->set_source_rgb(0.055, 0.105, 0.14);
        cr->rectangle(0, 0, GAME_VIEW_WIDTH, GAME_VIEW_HEIGHT);
        cr->fill();

        cr->set_source_rgb(0.09, 0.16, 0.19);
        cr->set_line_width(1.0);
        for(int x = GRID_SIZE; x < GAME_VIEW_WIDTH; x += GRID_SIZE)
        {
            cr->move_to(x + 0.5, 0);
            cr->line_to(x + 0.5, GAME_VIEW_HEIGHT);
        }
        for(int y = GRID_SIZE; y < GAME_VIEW_HEIGHT; y += GRID_SIZE)
        {
            cr->move_to(0, y + 0.5);
            cr->line_to(GAME_VIEW_WIDTH, y + 0.5);
        }
        cr->stroke();

        cr->set_source_rgb(0.35, 0.52, 0.55);
        cr->set_line_width(4.0);
        cr->rectangle(2, 2, GAME_VIEW_WIDTH - 4, GAME_VIEW_HEIGHT - 4);
        cr->stroke();
    }

    bool GameArea::on_draw(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        cr->save();
        cr->rectangle(0, 0, GAME_VIEW_WIDTH, GAME_VIEW_HEIGHT);
        cr->clip();
        drawFloor(cr);
        Controller::BlockList* blocks = ctl->getBlocks();
        for(auto& block: *blocks)
            block.second.draw(cr);

        Controller::ObjectListPtr snapshot = ctl->getObjects();
        for(auto &entry: *snapshot)
            entry.second->draw(cr);
        cr->restore();

        return true;
    }

    void GameArea::drawRect(const Cairo::RefPtr<Cairo::Context>& cr,
                            Color color,
                            util::Vec tl, util::Vec tr, util::Vec bl, util::Vec br)
    {
        cr->set_source_rgb(color[0], color[1], color[2]);
        cr->set_line_width(1.0);
        cr->move_to(tl.x(), tl.y());
        cr->line_to(tr.x(), tr.y());
        cr->line_to(br.x(), br.y());
        cr->line_to(bl.x(), bl.y());
        cr->close_path();
        cr->fill();
    }

    bool GameArea::on_timeout()
    {
        auto win = get_window();
        if (win)
        {
            Gdk::Rectangle r(0, 0, get_allocation().get_width(),
                             get_allocation().get_height());
            win->invalidate_rect(r, false);
        }
        return true;
    }
}