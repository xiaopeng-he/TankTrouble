#include "GameLobby.h"

#include <algorithm>
#include "controller/OnlineController.h"

namespace TankTrouble
{
    namespace
    {
        void addLobbyStyles(const Glib::RefPtr<Gdk::Screen>& screen)
        {
            static const bool installed = [&screen] {
                auto provider = Gtk::CssProvider::create();
                provider->load_from_data(R"CSS(
.online-lobby { background-color: #101d25; color: #ecf6f6; padding: 18px 22px; }
.online-lobby .lobby-title { font-size: 25px; font-weight: bold; }
.online-lobby .lobby-secondary { color: #b8cfd4; }
.online-lobby .room-row, .online-lobby .create-room {
    background-color: #1b3039; border: 1px solid #3c5963; border-radius: 7px; padding: 7px 10px;
}
.online-lobby .create-room { padding: 14px; }
.online-lobby .section-title { font-size: 16px; font-weight: bold; }
.online-lobby .waiting-info { color: #a0e8d9; }
.online-lobby button, .online-lobby entry {
    background-image: none; text-shadow: none; color: #ecf6f6;
    background-color: #27434c; border-color: #54747b;
}
.online-lobby button:hover { border-color: #9ae5d8; }
.online-lobby button:disabled { background-color: #26353b; color: #a0b1b6; }
.online-lobby button.suggested-action:not(:disabled) { background-color: #85e2cf; color: #10282a; }
)CSS");
                Gtk::StyleContext::add_provider_for_screen(screen, provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
                return true;
            }();
            (void)installed;
        }
    }

    GameLobby::GameLobby(OnlineController* ctl):
        Gtk::Box(Gtk::ORIENTATION_VERTICAL, 12),
        ctl(ctl), header(Gtk::ORIENTATION_HORIZONTAL, 12),
        title("房间大厅"), backBtn("退出"),
        content(Gtk::ORIENTATION_HORIZONTAL, 14), roomList(Gtk::ORIENTATION_VERTICAL, 7),
        emptyRooms("暂无房间。创建房间后可以邀请好友加入。"),
        createForm(Gtk::ORIENTATION_VERTICAL, 9), createTitle("创建房间"), newRoomBtn("新建房间"),
        footer(Gtk::ORIENTATION_HORIZONTAL, 12), leaveBtn("离开房间")
    {
        addLobbyStyles(get_screen());
        get_style_context()->add_class("online-lobby");
        set_size_request(WINDOW_WIDTH, WINDOW_HEIGHT);

        title.get_style_context()->add_class("lobby-title");
        userInfoLabel.set_ellipsize(Pango::ELLIPSIZE_END);
        userInfoLabel.set_xalign(1.0);
        userInfoLabel.get_style_context()->add_class("lobby-secondary");
        header.pack_start(title, Gtk::PACK_SHRINK);
        header.pack_start(userInfoLabel, Gtk::PACK_EXPAND_WIDGET);
        header.pack_start(backBtn, Gtk::PACK_SHRINK);
        pack_start(header, Gtk::PACK_SHRINK);

        roomScroll.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
        roomScroll.add(roomList);
        emptyRooms.set_line_wrap(true);
        emptyRooms.set_margin_top(18);
        emptyRooms.get_style_context()->add_class("lobby-secondary");
        emptyRooms.set_no_show_all(true);
        roomList.pack_start(emptyRooms, Gtk::PACK_SHRINK);
        content.pack_start(roomScroll, Gtk::PACK_EXPAND_WIDGET);

        createForm.set_valign(Gtk::ALIGN_START);
        createForm.set_size_request(216, -1);
        createForm.get_style_context()->add_class("create-room");
        createTitle.set_xalign(0.0);
        createTitle.get_style_context()->add_class("section-title");
        newRoomEntry.set_max_length(50);
        newRoomEntry.set_placeholder_text("房间名称");
        newRoomEntry.get_accessible()->set_name("房间名称");
        newRoomEntry.signal_activate().connect(sigc::mem_fun(*this, &GameLobby::onCreateRoom));
        capacity.get_accessible()->set_name("房间人数");
        for(const auto* option : {"2 人", "3 人", "4 人"})
            capacity.append(option);
        capacity.set_active(0);
        newRoomBtn.get_style_context()->add_class("suggested-action");
        newRoomBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::onCreateRoom));
        createForm.pack_start(createTitle, Gtk::PACK_SHRINK);
        createForm.pack_start(newRoomEntry, Gtk::PACK_SHRINK);
        createForm.pack_start(capacity, Gtk::PACK_SHRINK);
        createForm.pack_start(newRoomBtn, Gtk::PACK_SHRINK);
        content.pack_start(createForm, Gtk::PACK_SHRINK);
        pack_start(content, Gtk::PACK_EXPAND_WIDGET);

        footer.set_size_request(-1, 36);
        roomStatus.set_xalign(0.0);
        roomStatus.set_ellipsize(Pango::ELLIPSIZE_END);
        roomStatus.get_style_context()->add_class("waiting-info");
        leaveBtn.set_no_show_all(true);
        leaveBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameLobby::onLeaveRoom));
        footer.pack_start(roomStatus, Gtk::PACK_EXPAND_WIDGET);
        footer.pack_start(leaveBtn, Gtk::PACK_SHRINK);
        pack_start(footer, Gtk::PACK_SHRINK);

        show_all_children();
        getRoomInfo();
    }

    void GameLobby::getRoomInfo()
    {
        const auto user = ctl->getUserInfo();
        const auto userText = user.nickname_ + "  ·  历史分数 " + std::to_string(user.score_);
        if(userInfoLabel.get_text() != userText)
        {
            userInfoLabel.set_text(userText);
            userInfoLabel.set_tooltip_text(userText);
        }
        const auto lobby = ctl->getLobbyInfo();
        const bool mayJoin = lobby.joinedRoomId == 0 && lobby.joinState != RoomJoinState::Joining;
        roomItems.clear();
        for(const auto& room : lobby.rooms)
        {
            auto item = std::make_unique<RoomItem>(
                room.roomId_, room.roomName_, room.playerNum_, room.roomCap_,
                mayJoin && room.playerNum_ < room.roomCap_, room.roomId_ == lobby.joinedRoomId);
            item->signal_join_clicked().connect(sigc::mem_fun(*this, &GameLobby::onJoinRoom));
            roomList.pack_start(*item, Gtk::PACK_SHRINK);
            item->show_all();
            roomItems.push_back(std::move(item));
        }
        roomList.set_sensitive(true);
        emptyRooms.set_visible(lobby.rooms.empty());
        createForm.set_sensitive(mayJoin);

        leaveBtn.set_visible(lobby.joinedRoomId != 0);
        const auto joined = std::find_if(lobby.rooms.begin(), lobby.rooms.end(), [&lobby](const RoomInfo& room) {
            return room.roomId_ == lobby.joinedRoomId;
        });
        if(joined != lobby.rooms.end())
        {
            const auto needed = joined->roomCap_ - joined->playerNum_;
            const auto progress = needed > 0 ? "还差 " + std::to_string(needed) + " 人开局" : "即将开局";
            roomStatus.set_text("已加入「" + joined->roomName_ + "」  ·  " + progress);
        }
        else if(lobby.joinState == RoomJoinState::Joining)
            roomStatus.set_text("正在加入房间…");
        else if(lobby.joinState == RoomJoinState::Rejected)
            roomStatus.set_text("未能加入，房间可能已满或已关闭。");
        else if(lobby.joinedRoomId != 0)
            roomStatus.set_text("已加入，正在更新房间状态…");
        else
            roomStatus.set_text("");
    }

    void GameLobby::onCreateRoom()
    {
        const std::string name = newRoomEntry.get_text();
        if(name.find_first_not_of(" \t") != std::string::npos)
            ctl->createNewRoom(name, static_cast<uint8_t>(capacity.get_active_row_number() + 2));
    }

    void GameLobby::onJoinRoom(uint8_t roomId)
    {
        ctl->joinRoom(roomId);
        roomList.set_sensitive(false);
        createForm.set_sensitive(false);
        roomStatus.set_text("正在加入房间…");
    }

    void GameLobby::onLeaveRoom()
    {
        ctl->quitGame();
        getRoomInfo();
    }

    Glib::SignalProxy<void> GameLobby::signal_logout() {return backBtn.signal_clicked();}
}
