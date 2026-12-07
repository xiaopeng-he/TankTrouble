#pragma once

#include <gtkmm.h>
#include <optional>
#include "Tank.h"

namespace TankTrouble
{
    class DuelPlayerCard : public Gtk::Box
    {
    public:
        explicit DuelPlayerCard(int player):
            Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4),
            heading(Gtk::ORIENTATION_HORIZONTAL, 4),
            name(player == 1 ? "玩家 1" : "玩家 2"), score("0 分"),
            controls(player == 1 ? "W S 前后 · A D 转向\n空格键开火" :
                                   "↑ ↓ 前后 · ← → 转向\n回车键开火")
        {
            get_style_context()->add_class("duel-card");
            get_style_context()->add_class(player == 1 ? "first-player" : "second-player");
            name.set_xalign(0.0);
            name.get_style_context()->add_class("duel-name");
            score.get_style_context()->add_class("duel-score");
            heading.pack_start(name, Gtk::PACK_EXPAND_WIDGET);
            heading.pack_end(score, Gtk::PACK_SHRINK);
            ammoLabel.set_xalign(0.0);
            ammoLabel.get_style_context()->add_class("ammo-label");
            gauge.set_max_value(Tank::MaxAmmo);
            gauge.set_mode(Gtk::LEVEL_BAR_MODE_DISCRETE);
            gauge.get_style_context()->add_class("ammo-gauge");
            controls.set_xalign(0.0);
            controls.get_style_context()->add_class("controls-hint");
            pack_start(heading, Gtk::PACK_SHRINK);
            pack_start(ammoLabel, Gtk::PACK_SHRINK);
            pack_start(gauge, Gtk::PACK_SHRINK);
            pack_start(controls, Gtk::PACK_SHRINK);
        }

        void update(uint32_t points, std::optional<int> ammo)
        {
            const auto scoreText = std::to_string(points) + " 分";
            if(score.get_text() != scoreText)
                score.set_text(scoreText);
            const auto ammoText = ammo ? "弹药 " + std::to_string(*ammo) + " / " + std::to_string(Tank::MaxAmmo)
                                       : "本回合已出局";
            if(ammoLabel.get_text() != ammoText)
                ammoLabel.set_text(ammoText);
            gauge.set_value(ammo.value_or(0));
        }

    private:
        Gtk::Box heading;
        Gtk::Label name, score, ammoLabel;
        Gtk::LevelBar gauge;
        Gtk::Label controls;
    };
}
