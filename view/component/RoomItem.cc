//
// Created by zr on 23-3-10.
//

#include "RoomItem.h"

namespace TankTrouble
{

    RoomItem::RoomItem(uint8_t roomId, const std::string& name,
                       uint8_t playerNum, uint8_t capacity,
                       bool enableJoin):
        roomId(roomId)
    {
        set_orientation(Gtk::ORIENTATION_HORIZONTAL);
        set_spacing(20);
        set_margin_start(12);
        set_margin_end(12);

        roomNameLabel.set_text(name);
        roomNameLabel.set_tooltip_text(name);
        roomNameLabel.set_ellipsize(Pango::ELLIPSIZE_END);
        roomNameLabel.set_xalign(0.0);
        pack_start(roomNameLabel, Gtk::PACK_EXPAND_WIDGET);

        char buf[10] = {0};
        sprintf(buf, "%u/%u", playerNum, capacity);
        playersLabel.set_size_request(30, 20);
        playersLabel.set_text(buf);
        pack_start(playersLabel, Gtk::PACK_SHRINK);

        std::string status = playerNum < capacity ? "空闲" : "对局中";
        statusLabel.set_size_request(30, 20);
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