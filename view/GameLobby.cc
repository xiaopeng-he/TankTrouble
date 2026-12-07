//
// Created by zr on 23-3-9.
//

#include "GameLobby.h"

#include <memory>
#include "controller/OnlineController.h"

namespace TankTrouble
{
    GameLobby::GameLobby(OnlineController *ctl):
        ctl(ctl),
        newRoomCap(2),
        joinedRoomId(0)
    {
        getUserInfo();
        roomList.set_orientation(Gtk::ORIENTATION_VERTICAL);
        roomScroll.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
        roomScroll.set_size_request(WINDOW_WIDTH - 32, WINDOW_HEIGHT - 120);
        roomScroll.add(roomList);
        put(roomScroll, 16, 60);
        newRoomEntry.set_max_length(50);
        put(newRoomEntry, 300, 20);
        newRoomBtn.set_label("新建房间");
        newRoomBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::onCreateRoom));
        put(newRoomBtn, 630, 20);
        capOption1.set_label("2人");
        capOption2.set_label("3人");
        capOption3.set_label("4人");
        capOption2.join_group(capOption1);
        capOption3.join_group(capOption1);
        capOption1.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::capOption1Clicked));
        capOption2.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::capOption2Clicked));
        capOption3.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::capOption3Clicked));
        put(capOption1, 490, 25);
        put(capOption2, 530, 25);
        put(capOption3, 570, 25);
        backBtn.set_label("退出");
        backBtn.set_size_request(50, 40);
        backBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::onLogout));
        put(backBtn, WINDOW_WIDTH - 60, WINDOW_HEIGHT - 50);
        show_all_children();
    }

    void GameLobby::getUserInfo()
    {
        OnlineUser userInfo = ctl->getUserInfo();
        const auto text = "昵称: " + userInfo.nickname_ + "  历史分数: " + std::to_string(userInfo.score_);
        userInfoLabel.set_text(text);
        userInfoLabel.set_tooltip_text(text);
        userInfoLabel.set_ellipsize(Pango::ELLIPSIZE_END);
        userInfoLabel.set_max_width_chars(28);
        put(userInfoLabel, 30, 25);
    }

    void GameLobby::getRoomInfo()
    {
        roomInfos = std::move(ctl->getRoomInfos(&joinedRoomId));
        for(auto& item: roomItems)
            roomList.remove(*item);
        roomItems.clear();
        for(const auto& roomInfo: roomInfos)
        {
            bool disableJoin = (joinedRoomId == roomInfo.roomId_);
            roomItems.push_back(std::make_unique<RoomItem>(
                    roomInfo.roomId_, roomInfo.roomName_,
                    roomInfo.playerNum_, roomInfo.roomCap_,
                    !disableJoin));
        }

        for(auto& item: roomItems)
        {
            item->signal_join_clicked().
                    connect(sigc::mem_fun(*this, &GameLobby::onJoinRoom));
            roomList.pack_start(*item, Gtk::PACK_SHRINK, 6);
        }

        roomList.show_all_children();
    }

    void GameLobby::onCreateRoom()
    {
        std::string name = newRoomEntry.get_text();
        if(name.empty())
            return;
        ctl->createNewRoom(name, newRoomCap);
    }

    void GameLobby::onJoinRoom(uint8_t roomId)
    {
        ctl->joinRoom(roomId);
    }

    void GameLobby::capOption1Clicked() {newRoomCap = 2;}
    void GameLobby::capOption2Clicked() {newRoomCap = 3;}
    void GameLobby::capOption3Clicked() {newRoomCap = 4;}

    sigc::signal<void> GameLobby::signal_logout() {return logout_s;}

    void GameLobby::onLogout() {logout_s.emit();}
}