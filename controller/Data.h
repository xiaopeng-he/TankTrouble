//
// Created by zr on 23-3-9.
//

#ifndef TANK_TROUBLE_DATA_H
#define TANK_TROUBLE_DATA_H
#include <cstdint>
#include <string>
#include <vector>

namespace TankTrouble
{
    struct OnlineUser
    {
        std::string nickname_;
        uint32_t score_;
    };

    enum RoomStatus {New, Waiting, Playing};
    struct RoomInfo
    {
        uint8_t roomId_;
        std::string roomName_;
        uint8_t roomCap_;
        uint8_t playerNum_;
        RoomStatus roomStatus_;

        RoomInfo(uint8_t id, const std::string& name,
                 uint8_t cap, uint8_t playerNum,
                 RoomStatus status):
                roomId_(id), roomName_(name), roomCap_(cap), playerNum_(playerNum),
                roomStatus_(status) {}
    };

    enum class RoomJoinState { Idle, Joining, Rejected };

    struct LobbyInfo
    {
        std::vector<RoomInfo> rooms;
        uint8_t joinedRoomId;
        RoomJoinState joinState;
    };

    struct PlayerInfo
    {
        std::string nickname_;
        uint32_t score_;
        Color color_;
        bool isLocalPlayer_ = false;

        explicit PlayerInfo(const std::string& nickname, Color color):
            nickname_(nickname), color_(std::move(color)), score_(0) {}
        PlayerInfo() = default;
    };
}

#endif //TANK_TROUBLE_DATA_H
