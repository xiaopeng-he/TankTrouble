//
// Created by zr on 23-3-9.
//

#ifndef TANK_TROUBLE_ONLINE_CONTROLLER_H
#define TANK_TROUBLE_ONLINE_CONTROLLER_H
#include <atomic>
#include "Controller.h"
#include "Data.h"
#include "protocol/Codec.h"
#include "reactor/Channel.h"

using namespace ev::net;

namespace ev::net {class TcpClient;}

namespace TankTrouble
{
    class Window;

    class OnlineController: public Controller
    {
    public:
        OnlineController(Window* win, Inet4Address serverAddr);
        ~OnlineController() override;
        void start() override;
        void quitGame() override;
        std::optional<int> getLocalAmmo() override;
        std::optional<OnlineRoundStatus> getOnlineRoundStatus() override;
        void login(const std::string& name);
        bool isReady() const {return connectionState.load() == ConnectionState::Ready;}
        bool isDisconnected() const {return connectionState.load() == ConnectionState::Disconnected;}
        void createNewRoom(const std::string& name, uint8_t cap);
        void joinRoom(uint8_t roomId);
        OnlineUser getUserInfo();
        LobbyInfo getLobbyInfo();
        bool isMatchReady();

    private:
        void run();
        void onTcpConnection(const TcpConnectionPtr& conn);
        void sendControlMessage(uint8_t action, uint8_t enable);
        void controlEventHandler(ev::Event *event);

        void onLoginSuccess(const TcpConnectionPtr& conn, Message message, ev::Timestamp);
        void onRoomsUpdate(const TcpConnectionPtr& conn, Message message, ev::Timestamp);
        void onJoinRoomRespond(const TcpConnectionPtr& conn, Message message, ev::Timestamp);
        void onGameOn(const TcpConnectionPtr& conn, Message message, ev::Timestamp);
        void onBlocksUpdate(const TcpConnectionPtr& conn, Message message, ev::Timestamp);
        void onObjectsUpdate(Message message, Buffer& tail);
        void onScoresUpdate(const TcpConnectionPtr& conn, Message message, ev::Timestamp);
        void onGameOff(const TcpConnectionPtr& conn, Message message, ev::Timestamp);

        void udpRead();
        void udpHandshake();

        Window* interface;
        Inet4Address serverAddress;
        std::unique_ptr<TcpClient> client;
        int udpSocket;
        std::unique_ptr<ev::reactor::Channel> udpChannel;
        enum class ConnectionState { Connecting, Ready, Disconnected };
        std::atomic<ConnectionState> connectionState{ConnectionState::Connecting};
        uint32_t userId;
        std::optional<int> localAmmo;
        std::optional<OnlineRoundStatus> roundStatus;
        // The TCP game roster and UDP object handlers run on the same network loop.
        std::vector<uint8_t> rosterTankIds;

        Codec codec;
        std::string nickname;

        std::mutex userInfoMu;
        OnlineUser userInfo;
        // On the network loop, this belongs to one successful room admission.
        uint32_t localRoomScore = 0;

        std::mutex roomsInfoMu;
        std::vector<RoomInfo> roomsInfo;

        uint8_t joinedRoomId;
        RoomJoinState joinState = RoomJoinState::Idle;
        enum class MatchState { Waiting, LoadingMap, Ready };
        MatchState matchState = MatchState::Waiting;
    };
}

#endif //TANK_TROUBLE_ONLINE_CONTROLLER_H
