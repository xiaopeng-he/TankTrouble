//
// Created by zr on 23-3-9.
//

#include "OnlineController.h"
#include "Window.h"
#include "util/Id.h"
#include "Shell.h"
#include "event/ControlEvent.h"
#include "net/TcpClient.h"
#include <algorithm>
#include <fcntl.h>

static std::unordered_map<int, Color> colorMap = {
        {1, RED},
        {2, BLUE},
        {3, GREEN},
        {4, YELLOW}
};

void setNonBlocking(int fd)
{
    int opts = ::fcntl(fd, F_GETFL);
    if(opts < 0)
        abort();
    opts |= O_NONBLOCK;
    if(::fcntl(fd, F_SETFL, opts) < 0)
        abort();
}

namespace TankTrouble
{
    using std::placeholders::_1;
    using std::placeholders::_2;
    using std::placeholders::_3;

    OnlineController::OnlineController(Window* win, Inet4Address serverAddr):
        Controller(),
        interface(win),
        serverAddress(serverAddr),
        udpSocket(-1),
        joinedRoomId(0)
    {
        knockoutTrackingReady = false;
        codec.registerHandler(MSG_LOGIN_RESP,
                              std::bind(&OnlineController::onLoginSuccess, this, _1, _2, _3));
        codec.registerHandler(MSG_ROOM_INFO,
                              std::bind(&OnlineController::onRoomsUpdate, this, _1, _2, _3));
        codec.registerHandler(MSG_JOIN_ROOM_RESP,
                              std::bind(&OnlineController::onJoinRoomRespond, this, _1, _2, _3));
        codec.registerHandler(MSG_GAME_ON,
                              std::bind(&OnlineController::onGameOn, this, _1, _2, _3));
        codec.registerHandler(MSG_UPDATE_BLOCKS,
                              std::bind(&OnlineController::onBlocksUpdate, this, _1, _2, _3));
        codec.registerHandler(MSG_UPDATE_SCORES,
                              std::bind(&OnlineController::onScoresUpdate, this, _1, _2, _3));
        codec.registerHandler(MSG_GAME_OFF,
                              std::bind(&OnlineController::onGameOff, this, _1, _2, _3));
    }

    OnlineController::~OnlineController()
    {
        // Closing the connection ourselves must not post a disconnect notice.
        connectionState.store(ConnectionState::Disconnected);
        if(!controlThread.joinable())
            return;

        controlLoop->queueInLoop([this] {
            if(udpChannel)
            {
                udpChannel->disableAll();
                udpChannel->remove();
                udpChannel.reset();
            }
            if(udpSocket >= 0)
                ::close(udpSocket);
            client.reset();
            // TcpClient queues its final connection close on this loop.
            controlLoop->queueInLoop([this] { controlLoop->quit(); });
        });
        controlThread.join();
    }

    void OnlineController::start()
    {
        controlThread = std::thread(&OnlineController::run, this);
        std::unique_lock<std::mutex> lk(mu);
        cv.wait(lk, [this]() -> bool { return this->started; });
    }

    void OnlineController::run()
    {
        ev::reactor::EventLoop loop;
        controlLoop = &loop;
        client = std::make_unique<TcpClient>(controlLoop, serverAddress);
        client->setMessageCallback(std::bind(&Codec::handleMessage, &codec, _1, _2, _3));
        client->setConnectionCallback(std::bind(&OnlineController::onTcpConnection, this, _1));
        auto* controlEvent = new ControlEvent;
        loop.addEventListener(controlEvent,
                              [this](ev::Event* event){this->controlEventHandler(event);});
        {
            std::unique_lock<std::mutex> lk(mu);
            started = true;
            cv.notify_all();
        }
        loop.loop();
        controlLoop = nullptr;
    }

    /********************************* Interface for main window *********************************/

    void OnlineController::login(const std::string& name)
    {
        nickname = name;
        client->connect();
    }

    void OnlineController::createNewRoom(const std::string &name, uint8_t cap)
    {
        Message newRoom = codec.getEmptyMessage(MSG_NEW_ROOM);
        newRoom.setField<Field<std::string>>("room_name", name);
        newRoom.setField<Field<uint8_t>>("player_num", cap);
        Buffer buf = Codec::packMessage(MSG_NEW_ROOM, newRoom);
        client->send(buf);
    }

    void OnlineController::joinRoom(uint8_t roomId)
    {
        {
            std::lock_guard<std::mutex> lock(roomsInfoMu);
            if(joinedRoomId != 0 || joinState == RoomJoinState::Joining)
                return;
            joinState = RoomJoinState::Joining;
        }
        Message joinRoom = codec.getEmptyMessage(MSG_JOIN_ROOM);
        joinRoom.setField<Field<uint8_t>>("join_room_id", roomId);
        Buffer buf = Codec::packMessage(MSG_JOIN_ROOM, joinRoom);
        client->send(buf);
    }

    void OnlineController::quitGame()
    {
        Message quitRoom = codec.getEmptyMessage(MSG_QUIT_ROOM);
        quitRoom.setField<Field<std::string>>("msg", "quit");
        Buffer buf = Codec::packMessage(MSG_QUIT_ROOM, quitRoom);
        client->send(buf);
        std::scoped_lock lock(roomsInfoMu, mu);
        joinedRoomId = 0;
        joinState = RoomJoinState::Idle;
        matchState = MatchState::Waiting;
        ++arenaGeneration;
        knockoutTrackingReady = false;
    }

    OnlineUser OnlineController::getUserInfo()
    {
        std::lock_guard<std::mutex> lg(userInfoMu);
        return userInfo;
    }

    LobbyInfo OnlineController::getLobbyInfo()
    {
        std::lock_guard<std::mutex> lock(roomsInfoMu);
        return {roomsInfo, joinedRoomId, joinState};
    }

    bool OnlineController::isMatchReady()
    {
        std::lock_guard<std::mutex> lock(roomsInfoMu);
        return !isDisconnected() && matchState == MatchState::Ready;
    }

    void OnlineController::onTcpConnection(const TcpConnectionPtr& conn)
    {
        if(!conn->connected())
        {
            if(connectionState.exchange(ConnectionState::Disconnected) != ConnectionState::Disconnected)
                interface->notifyDisconnected();
            return;
        }
        if(connectionState.load() != ConnectionState::Connecting)
            return;
        udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
        if(udpSocket < 0)
            abort();
        setNonBlocking(udpSocket);
        Message login = codec.getEmptyMessage(MSG_LOGIN);
        login.setField<Field<std::string>>("nickname", nickname);
        Codec::sendMessage(conn, MSG_LOGIN, login);
    }

    void OnlineController::sendControlMessage(uint8_t action, uint8_t enable)
    {
        Message control = codec.getEmptyMessage(MSG_CONTROL);
        control.setField<Field<uint8_t>>("action", action);
        control.setField<Field<uint8_t>>("enable", enable);
        Buffer buf = Codec::packMessage(MSG_CONTROL, control);
        client->send(buf);
    }

    void OnlineController::controlEventHandler(ev::Event *event)
    {
        auto* ce = dynamic_cast<ControlEvent*>(event);
        if(ce->seat() != ControlEvent::Seat::One)
            return;
        switch (ce->operation())
        {
            case ControlEvent::Forward:
                sendControlMessage(ControlEvent::Forward, 1); break;
            case ControlEvent::Backward:
                sendControlMessage(ControlEvent::Backward, 1); break;
            case ControlEvent::RotateCW:
                sendControlMessage(ControlEvent::RotateCW, 1); break;
            case ControlEvent::RotateCCW:
                sendControlMessage(ControlEvent::RotateCCW, 1); break;
            case ControlEvent::StopForward:
                sendControlMessage(ControlEvent::Forward, 0); break;
            case ControlEvent::StopBackward:
                sendControlMessage(ControlEvent::Backward, 0); break;
            case ControlEvent::StopRotateCW:
                sendControlMessage(ControlEvent::RotateCW, 0); break;
            case ControlEvent::StopRotateCCW:
                sendControlMessage(ControlEvent::RotateCCW, 0); break;
            case ControlEvent::Fire:
                sendControlMessage(ControlEvent::Fire, 1); break;
        }
    }

    /********************************** message handlers **************************************/

    void OnlineController::onLoginSuccess(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        if(connectionState.load() != ConnectionState::Connecting)
            return;
        std::string name = message.getField<Field<std::string>>("nickname").get();
        uint32_t score = message.getField<Field<uint32_t>>("score").get();
        userId = message.getField<Field<uint32_t>>("user_id").get();
        if(name != nickname)
            return;
        udpChannel = std::make_unique<ev::reactor::Channel>(controlLoop, udpSocket);
        udpChannel->setReadCallback([this] (ev::Timestamp) {udpRead();});
        udpChannel->enableReading();
        udpHandshake();
        std::lock_guard<std::mutex> lg(userInfoMu);
        userInfo.nickname_ = name;
        userInfo.score_ = score;
    }

    void OnlineController::onRoomsUpdate(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        auto rooms = message.getArray<StructField<uint8_t, std::string, uint8_t, uint8_t>>("room_infos");
        std::vector<RoomInfo> newRoomInfos;
        for(int i = 0; i < rooms.length(); i++)
        {
            auto id = rooms.get(i).get<uint8_t>("room_id");
            auto name = rooms.get(i).get<std::string>("room_name");
            auto cap = rooms.get(i).get<uint8_t>("room_cap");
            auto players = rooms.get(i).get<uint8_t>("room_players");
            RoomStatus status = players < cap ? Waiting : Playing;
            newRoomInfos.emplace_back(id, name, cap, players, status);
        }
        std::lock_guard<std::mutex> lg(roomsInfoMu);
        roomsInfo = std::move(newRoomInfos);
        interface->notifyRoomUpdate();
    }

    void OnlineController::onJoinRoomRespond(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        uint8_t roomId = message.getField<Field<uint8_t>>("join_room_id").get();
        uint8_t code = message.getField<Field<uint8_t>>("operation_status").get();
        std::lock_guard<std::mutex> lg(roomsInfoMu);
        if(code == Codec::JOIN_ROOM_SUCCESS)
        {
            joinedRoomId = roomId;
            matchState = MatchState::Waiting;
            localRoomScore = 0;
        }
        joinState = code == Codec::JOIN_ROOM_SUCCESS ? RoomJoinState::Idle : RoomJoinState::Rejected;
        interface->notifyRoomUpdate();
    }

    void OnlineController::onGameOn(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        {
            std::scoped_lock lock(roomsInfoMu, mu);
            if(joinedRoomId == 0)
                return;
            matchState = MatchState::LoadingMap;
            ++arenaGeneration;
            knockoutTrackingReady = false;
            localAmmo.reset();
            roundStatus.reset();
            snapshot = std::make_shared<ObjectList>();
        }
        auto players = message.getArray<StructField<uint8_t, std::string>>("players_info");
        const auto localNickname = getUserInfo().nickname_;
        std::lock_guard<std::mutex> lg(playersInfoMu);
        playersInfo.clear();
        rosterTankIds.clear();
        localTankId = 0;
        for(int i = 0; i < players.length(); i++)
        {
            auto playerId = players.get(i).get<uint8_t>("player_id");
            rosterTankIds.push_back(playerId);
            auto playerNickname = players.get(i).get<std::string>("player_nickname");
            playersInfo[playerId] = PlayerInfo(playerNickname, colorMap[playerId]);
            if(playerNickname == localNickname)
            {
                localTankId = playerId;
                playersInfo[playerId].score_ = localRoomScore;
            }
        }
    }

    void OnlineController::onBlocksUpdate(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        auto blocksData = message.getArray<StructField<uint8_t, uint64_t, uint64_t>>("blocks");
        BlockList newBlocks;
        for(int i = 0; i < blocksData.length(); i++)
        {
            bool horizon = (blocksData.get(i).get<uint8_t>("is_horizon") == 1);
            auto x_ = blocksData.get(i).get<uint64_t>("center_x");
            auto y_ = blocksData.get(i).get<uint64_t>("center_y");
            double x, y;
            memcpy(&x, &x_, sizeof(double));
            memcpy(&y, &y_, sizeof(double));
            newBlocks.emplace(i + 1, Block(horizon, util::Vec(x, y)));
        }
        // Servers with a starting score broadcast send it before this map.
        {
            std::scoped_lock lock(roomsInfoMu, blocksMu, mu);
            blocks.swap(newBlocks);
            ++arenaGeneration;
            knockoutTrackingReady = false;
            if(matchState != MatchState::LoadingMap)
                return;
            matchState = MatchState::Ready;
        }
        interface->notifyGameOn();
    }

    std::optional<int> OnlineController::getLocalAmmo()
    {
        std::lock_guard<std::mutex> lock(mu);
        return localAmmo;
    }

    std::optional<OnlineRoundStatus> OnlineController::getOnlineRoundStatus()
    {
        std::lock_guard<std::mutex> lock(mu);
        return roundStatus;
    }

    void OnlineController::onObjectsUpdate(Message message, Buffer& tail)
    {
        std::scoped_lock lock(mu, roomsInfoMu);
        if(!snapshot.unique())
            snapshot.reset(new ObjectList);
        assert(snapshot.unique());
        snapshot->clear();
        localAmmo.reset();
        int uselessShellId = MAX_TANK_ID + 1;
        auto tanks = message.getArray<StructField<uint8_t, uint64_t, uint64_t, uint64_t>>("tanks");
        auto shells = message.getArray<StructField<uint64_t, uint64_t>>("shells");
        // Earlier servers send nothing after the two object arrays.
        const bool hasAmmo = tail.readableBytes() == static_cast<std::size_t>(tanks.length());
        for(int i = 0; i < tanks.length(); i++)
        {
            int tankId = tanks.get(i).get<uint8_t>("id");
            if(hasAmmo)
            {
                const int ammo = tail.readInt8();
                if(tankId == localTankId && ammo >= 0 && ammo <= Tank::MaxAmmo)
                    localAmmo = ammo;
            }
            auto x_ = tanks.get(i).get<uint64_t>("center_x");
            auto y_ = tanks.get(i).get<uint64_t>("center_y");
            auto angle_ = tanks.get(i).get<uint64_t>("angle");
            double x, y, angle;
            memcpy(&x, &x_, sizeof(double));
            memcpy(&y, &y_, sizeof(double));
            memcpy(&angle, &angle_, sizeof(double));
            (*snapshot)[tankId] = std::make_unique<Tank>(tankId, util::Vec(x, y), angle, colorMap[tankId]);
        }
        // The first baseline must contain exactly the tanks named by GAME_ON.
        // An old round's partial UDP snapshot may arrive after the TCP map.
        if(!knockoutTrackingReady && matchState == MatchState::Ready && !rosterTankIds.empty() &&
           snapshot->size() == rosterTankIds.size() &&
           std::all_of(rosterTankIds.begin(), rosterTankIds.end(),
                       [this](uint8_t id) { return snapshot->count(id) != 0; }))
            knockoutTrackingReady = true;
        if(localTankId != 0)
            roundStatus = OnlineRoundStatus{tanks.length(), snapshot->count(localTankId) != 0};
        for(int i = 0; i < shells.length(); i++)
        {
            auto x_ = shells.get(i).get<uint64_t>("x");
            auto y_ = shells.get(i).get<uint64_t>("y");
            double x, y;
            memcpy(&x, &x_, sizeof(double));
            memcpy(&y, &y_, sizeof(double));
            (*snapshot)[uselessShellId] = std::make_unique<Shell>(
                    uselessShellId++, util::Vec(x, y), 0.0, 0);
        }
    }

    void OnlineController::onScoresUpdate(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        auto scores = message.getArray<StructField<uint8_t, uint32_t>>("scores");
        uint32_t gained = 0;
        {
            std::lock_guard<std::mutex> lg(playersInfoMu);
            for(int i = 0; i < scores.length(); i++)
            {
                auto playerId = scores.get(i).get<uint8_t>("player_id");
                auto playerScore = scores.get(i).get<uint32_t>("score");
                playersInfo[playerId].score_ = playerScore;
                if(playerId == localTankId && playerScore > localRoomScore)
                {
                    gained = playerScore - localRoomScore;
                    localRoomScore = playerScore;
                }
            }
        }
        if(gained == 0)
            return;
        {
            std::lock_guard<std::mutex> lock(userInfoMu);
            userInfo.score_ += gained;
        }
        if(!isMatchReady())
            interface->notifyRoomUpdate();
    }

    void OnlineController::onGameOff(const TcpConnectionPtr& conn, Message message, ev::Timestamp)
    {
        std::string msg = message.getField<Field<std::string>>("msg").get();
        if(msg != "off")
            return;
        {
            std::scoped_lock lock(roomsInfoMu, mu);
            matchState = MatchState::Waiting;
            ++arenaGeneration;
            knockoutTrackingReady = false;
        }
        interface->notifyGameOff();
    }

    void OnlineController::udpRead()
    {
        char buf[1024];
        struct sockaddr servAddr{};
        auto len = static_cast<socklen_t>(sizeof(servAddr));
        ssize_t n = ::recvfrom(udpSocket, buf, sizeof(buf), 0, &servAddr, &len);
        if(n < static_cast<ssize_t>(HeaderLen) || isDisconnected())
            return;
        Buffer data;
        data.append(buf, n);
        FixHeader header = getHeader(&data);
        if(data.readableBytes() >= HeaderLen + header.messageLen)
        {
            data.retrieve(HeaderLen);
            if(header.messageType == MSG_UPDATE_OBJECTS)
            {
                Message message = codec.getEmptyMessage(MSG_UPDATE_OBJECTS);
                message.fill(&data);
                onObjectsUpdate(std::move(message), data);
            }
            else if(header.messageType == MSG_UDP_HANDSHAKE)
            {
                Message message = codec.getEmptyMessage(MSG_UDP_HANDSHAKE);
                message.fill(&data);
                std::string ack = message.getField<Field<std::string>>("msg").get();
                auto expected = ConnectionState::Connecting;
                if(ack == "handshake" && connectionState.compare_exchange_strong(expected, ConnectionState::Ready))
                    interface->notifyLoginSuccess();
            }
        }
        else return;
    }

    void OnlineController::udpHandshake()
    {
        if(connectionState.load() != ConnectionState::Connecting)
            return;
        assert(userId != 0);
        Message handshake = codec.getEmptyMessage(MSG_UDP_HANDSHAKE);
        handshake.setField<Field<uint32_t>>("user_id", userId);
        handshake.setField<Field<std::string>>("msg", "handshake");
        Buffer buf = Codec::packMessage(MSG_UDP_HANDSHAKE, handshake);
        Inet4Address servUdpAddr(serverAddress.toIp(), serverAddress.port() + 1);
        sendto(udpSocket, buf.peek(), buf.readableBytes(), 0,
               servUdpAddr.getSockAddr(), static_cast<socklen_t>(sizeof(sockaddr)));
        controlLoop->runAfter(0.5, [this] {udpHandshake();});
    }
}
