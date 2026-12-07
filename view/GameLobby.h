#ifndef TANK_TROUBLE_GAME_LOBBY_H
#define TANK_TROUBLE_GAME_LOBBY_H

#include <gtkmm.h>
#include "component/RoomItem.h"

namespace TankTrouble
{
    class OnlineController;

    class GameLobby : public Gtk::Box
    {
    public:
        explicit GameLobby(OnlineController* ctl);
        void getRoomInfo();
        Glib::SignalProxy<void> signal_logout();

    private:
        void onCreateRoom();
        void onJoinRoom(uint8_t roomId);
        void onLeaveRoom();

        OnlineController* ctl;
        Gtk::Box header;
        Gtk::Label title;
        Gtk::Label userInfoLabel;
        Gtk::Button backBtn;
        Gtk::Box content;
        Gtk::ScrolledWindow roomScroll;
        Gtk::Box roomList;
        Gtk::Label emptyRooms;
        std::vector<std::unique_ptr<RoomItem>> roomItems;
        Gtk::Box createForm;
        Gtk::Label createTitle;
        Gtk::Entry newRoomEntry;
        Gtk::ComboBoxText capacity;
        Gtk::Button newRoomBtn;
        Gtk::Box footer;
        Gtk::Label roomStatus;
        Gtk::Button leaveBtn;
    };
}

#endif //TANK_TROUBLE_GAME_LOBBY_H
