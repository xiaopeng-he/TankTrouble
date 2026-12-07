//
// Created by zr on 23-3-10.
//

#include "RoomItem.h"

namespace TankTrouble
{

    RoomItem::RoomItem(uint8_t roomId, const std::string& name,
                       uint8_t playerNum, uint8_t capacity,
                       bool enableJoin, bool joined):
        roomId(roomId)
    {
        set_orientation(Gtk::ORIENTATION_HORIZONTAL);
        set_spacing(20);
        get_style_context()->add_class("room-row");

        roomNameLabel.set_text(name);
        roomNameLabel.set_tooltip_text(name);
        roomNameLabel.set_ellipsize(Pango::ELLIPSIZE_END);
        roomNameLabel.set_xalign(0.0);
        pack_start(roomNameLabel, Gtk::PACK_EXPAND_WIDGET);

        playersLabel.set_size_request(40, 20);
        playersLabel.set_text(std::to_string(playerNum) + "/" + std::to_string(capacity));
        pack_start(playersLabel, Gtk::PACK_SHRINK);

        const auto status = joined ? "已加入" : playerNum < capacity ? "等待玩家" : "对局中";
        statusLabel.set_size_request(62, 20);
        statusLabel.get_style_context()->add_class(joined ? "waiting-info" : "lobby-secondary");
        statusLabel.set_text(status);
        pack_start(statusLabel, Gtk::PACK_SHRINK);

        joinBtn.set_size_request(30, 20);
        joinBtn.set_label("加入");
        joinBtn.set_sensitive(enableJoin);
        joinBtn.signal_clicked().connect(sigc::mem_fun(*this, &RoomItem::onJoinClicked));
        pack_start(joinBtn, Gtk::PACK_SHRINK);
    }

    void RoomItem::onJoinClicked() {click_join_s.emit(roomId);}

    sigc::signal<void, uint8_t> RoomItem::signal_join_clicked() {return click_join_s;}
}