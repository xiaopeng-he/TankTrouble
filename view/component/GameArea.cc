//
// Created by zr on 23-2-8.
//

#include "GameArea.h"
#include "controller/PracticeLayout.h"
#include <glibmm/main.h>
#include <cmath>

namespace TankTrouble
{
    GameArea::GameArea(Controller* c, bool duel): ctl(c), localTankId(c->getLocalTankId()), localDuel(duel)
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

    static void drawLocalTankMarker(const Cairo::RefPtr<Cairo::Context>& cr, const util::Vec& position)
    {
        cr->save();
        cr->set_line_cap(Cairo::LINE_CAP_ROUND);
        for(int quadrant = 0; quadrant < 4; ++quadrant)
        {
            const double diagonal = M_PI / 4 + quadrant * M_PI / 2;
            cr->begin_new_sub_path();
            cr->arc(position.x(), position.y(), 23, diagonal - 0.25, diagonal + 0.25);
        }

        cr->set_source_rgb(0.08, 0.16, 0.19);
        cr->set_line_width(5.0);
        cr->stroke_preserve();
        cr->set_source_rgb(0.88, 1.0, 0.96);
        cr->set_line_width(2.5);
        cr->stroke();
        cr->restore();
    }

    static void drawDuelMarkers(const Cairo::RefPtr<Cairo::Context>& cr, const Controller::ObjectList& objects)
    {
        constexpr double offset = 28;
        constexpr double margin = 10;
        std::optional<util::Vec> firstMarker;
        cr->save();
        cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
        cr->set_font_size(12);
        for(int id : {1, 2})
        {
            auto tank = objects.find(id);
            if(tank == objects.end())
                continue;
            const auto center = tank->second->getCurrentPosition().pos;
            double x = center.x();
            double y = center.y() >= offset + margin ? center.y() - offset : center.y() + offset;
            if(firstMarker && std::abs(x - firstMarker->x()) < 20 && std::abs(y - firstMarker->y()) < 20)
            {
                y = center.y() + offset;
                if(y > GAME_VIEW_HEIGHT - margin || std::abs(y - firstMarker->y()) < 20)
                {
                    x += x < GAME_VIEW_WIDTH / 2 ? offset : -offset;
                    y = center.y();
                }
            }
            if(id == 1)
            {
                firstMarker = util::Vec(x, y);
                cr->arc(x, y, 8.5, 0, 2 * M_PI);
            }
            else
                cr->rectangle(x - 8, y - 8, 16, 16);
            cr->set_source_rgb(0.06, 0.12, 0.15);
            cr->fill_preserve();
            if(id == 1)
                cr->set_source_rgb(1.0, 0.59, 0.55);
            else
                cr->set_source_rgb(0.44, 0.88, 0.92);
            cr->set_line_width(1.5);
            cr->stroke();
            const char* digit = id == 1 ? "1" : "2";
            Cairo::TextExtents bounds;
            cr->get_text_extents(digit, bounds);
            cr->set_source_rgb(1.0, 1.0, 1.0);
            cr->move_to(x - bounds.x_bearing - bounds.width / 2, y - bounds.y_bearing - bounds.height / 2);
            cr->show_text(digit);
        }
        cr->restore();
    }

    static void drawPracticeLane(const Cairo::RefPtr<Cairo::Context>& cr, const PracticeLayout& layout)
    {
        cr->save();
        cr->set_source_rgba(1.0, 0.78, 0.43, 0.65);
        cr->set_line_width(2);
        cr->set_dash(std::vector<double>{5, 6}, 0);
        cr->move_to(layout.player.pos.x(), layout.player.pos.y());
        if(layout.bouncePoint)
            cr->line_to(layout.bouncePoint->x(), layout.bouncePoint->y());
        cr->line_to(layout.target.pos.x(), layout.target.pos.y());
        cr->stroke();
        if(layout.bouncePoint)
        {
            const auto& p = *layout.bouncePoint;
            cr->move_to(p.x(), p.y() - 5);
            cr->line_to(p.x() + 5, p.y());
            cr->line_to(p.x(), p.y() + 5);
            cr->line_to(p.x() - 5, p.y());
            cr->close_path();
            cr->set_source_rgb(1.0, 0.80, 0.46);
            cr->fill();
        }
        cr->restore();
    }

    static void drawPracticeTarget(const Cairo::RefPtr<Cairo::Context>& cr, const util::Vec& pos)
    {
        cr->save();
        cr->translate(pos.x(), pos.y());
        cr->set_source_rgb(1.0, 0.80, 0.46);
        cr->set_line_width(1.5);
        cr->arc(0, 0, 21, 0, 2 * M_PI);
        for(int i = 0; i < 4; ++i)
        {
            cr->move_to(18, 0);
            cr->line_to(25, 0);
            cr->rotate(M_PI / 2);
        }
        cr->stroke();
        cr->restore();
    }

    static void drawKnockout(const Cairo::RefPtr<Cairo::Context>& cr, const KnockoutMark& mark)
    {
        const double fade = 1.0 - mark.progress;
        const double spread = 1.0 - fade * fade;
        const double radius = 6.0 + 11.0 * spread;
        cr->save();
        cr->translate(mark.center.x(), mark.center.y());
        cr->set_line_cap(Cairo::LINE_CAP_ROUND);
        cr->set_source_rgba(1.0, 0.55, 0.23, fade);
        cr->set_line_width(1.5 + 1.5 * fade);
        for(int i = 0; i < 4; ++i)
        {
            const double start = i * M_PI / 2;
            cr->begin_new_sub_path();
            cr->arc(0, 0, radius, start + 0.2, start + M_PI / 2 - 0.2);
        }
        cr->stroke();
        cr->set_source_rgba(1.0, 0.88, 0.63, fade);
        cr->set_line_width(1.0 + fade);
        cr->rotate(M_PI / 12);
        for(int i = 0; i < 6; ++i)
        {
            const double tip = radius + 3.0 + (i % 2 == 0 ? 3.0 : 1.0) * fade;
            cr->move_to(radius + 1.5, 0);
            cr->line_to(tip, 0);
            cr->rotate(M_PI / 3);
        }
        cr->stroke();
        cr->restore();
    }

    std::vector<KnockoutMark> GameArea::updateKnockouts(const Controller::ArenaFrame& frame)
    {
        if(arenaGeneration != frame.generation)
        {
            knockoutEffects.reset();
            arenaGeneration = frame.generation;
        }
        if(!frame.knockoutTrackingReady)
            return {};
        KnockoutEffects::TankPositions tanks;
        for(const auto& [id, object] : *frame.objects)
            if(object->type() == OBJ_TANK)
                tanks.emplace(id, object->getCurrentPosition().pos);
        return knockoutEffects.update(tanks, KnockoutEffects::Clock::now(), paused);
    }

    void GameArea::setPaused(bool value)
    {
        paused = value;
        updateKnockouts(ctl->getArenaFrame());
        queue_draw();
    }

    bool GameArea::on_draw(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        cr->save();
        cr->rectangle(0, 0, GAME_VIEW_WIDTH, GAME_VIEW_HEIGHT);
        cr->clip();
        drawFloor(cr);
        ctl->drawBlocks(cr);

        const auto stage = ctl->getPracticeStage();
        if(stage)
        {
            if(const auto layout = practiceLayout(*stage))
                drawPracticeLane(cr, *layout);
        }
        const auto frame = ctl->getArenaFrame();
        const auto& snapshot = frame.objects;
        for(const auto& mark : updateKnockouts(frame))
            drawKnockout(cr, mark);
        if(localTankId != 0 && !localDuel)
        {
            const auto localTank = snapshot->find(localTankId);
            if(localTank != snapshot->end())
            {
                drawLocalTankMarker(cr, localTank->second->getCurrentPosition().pos);
                if(stage == PracticeStage::Ricochet)
                {
                    const auto pose = localTank->second->getCurrentPosition();
                    cr->save();
                    cr->translate(pose.pos.x(), pose.pos.y());
                    cr->rotate(-pose.angle * M_PI / 180.0);
                    cr->set_source_rgb(0.74, 0.97, 0.91);
                    cr->set_line_width(2);
                    cr->move_to(19, 0);
                    cr->line_to(38, 0);
                    cr->stroke();
                    cr->restore();
                }
            }
        }
        for(auto &entry: *snapshot)
        {
            if(stage && entry.first != localTankId && entry.second->type() == OBJ_TANK)
                drawPracticeTarget(cr, entry.second->getCurrentPosition().pos);
            entry.second->draw(cr);
        }
        if(localDuel)
            drawDuelMarkers(cr, *snapshot);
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
