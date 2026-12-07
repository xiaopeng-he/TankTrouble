//
// Created by zr on 23-3-11.
//

#include "PlayerInfoItem.h"

namespace TankTrouble
{
    PlayerInfoItem::PlayerInfoItem():
        Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8), color(RED), localMarker("你")
    {
        get_style_context()->add_class("scoreboard-row");
        colorSwatch.set_size_request(14, 22);
        colorSwatch.signal_draw().connect(sigc::mem_fun(*this, &PlayerInfoItem::drawSwatch));
        nicknameLabel.set_xalign(0.0);
        nicknameLabel.set_ellipsize(Pango::ELLIPSIZE_END);
        nicknameLabel.set_max_width_chars(12);
        localMarker.get_style_context()->add_class("you-marker");
        localMarker.set_no_show_all(true);
        localMarker.set_valign(Gtk::ALIGN_CENTER);
        scoreLabel.set_xalign(1.0);
        scoreLabel.get_style_context()->add_class("player-score");

        pack_start(colorSwatch, Gtk::PACK_SHRINK);
        pack_start(nicknameLabel, Gtk::PACK_EXPAND_WIDGET);
        pack_start(localMarker, Gtk::PACK_SHRINK);
        pack_start(scoreLabel, Gtk::PACK_SHRINK);
    }

    void PlayerInfoItem::update(const PlayerInfo& player)
    {
        if(color != player.color_)
        {
            color = player.color_;
            colorSwatch.queue_draw();
        }
        if(nicknameLabel.get_text() != player.nickname_)
        {
            nicknameLabel.set_text(player.nickname_);
            nicknameLabel.set_tooltip_text(player.nickname_);
        }
        if(localMarker.get_visible() != player.isLocalPlayer_)
        {
            localMarker.set_visible(player.isLocalPlayer_);
            auto style = get_style_context();
            if(player.isLocalPlayer_)
                style->add_class("local-player");
            else
                style->remove_class("local-player");
        }
        const auto score = std::to_string(player.score_);
        if(scoreLabel.get_text() != score)
            scoreLabel.set_text(score);
    }

    bool PlayerInfoItem::drawSwatch(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        cr->set_source_rgb(color[0], color[1], color[2]);
        cr->arc(7, colorSwatch.get_allocated_height() / 2.0, 5, 0.0, 2 * M_PI);
        cr->fill();
        return true;
    }
}
