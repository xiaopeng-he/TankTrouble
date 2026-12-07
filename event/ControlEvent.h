//
// Created by zr on 23-2-16.
//

#ifndef TANK_TROUBLE_CONTROL_EVENT_H
#define TANK_TROUBLE_CONTROL_EVENT_H
#include <cstdint>
#include "reactor/Event.h"

namespace TankTrouble
{
    class ControlEvent : public ev::Event
    {
    public:
        //前进，停止，后退，顺时针调头，逆时针调头
        enum Operation
        {
            Forward, Backward, RotateCW, RotateCCW, Fire,
            StopForward, StopBackward, StopRotateCW, StopRotateCCW
        };

        enum class Seat { One, Two };

        explicit ControlEvent(Operation op, Seat seat = Seat::One);
        ControlEvent();
        ~ControlEvent() override = default;
        [[nodiscard]] Operation operation() const;
        [[nodiscard]] Seat seat() const;

    private:
        Operation op;
        Seat playerSeat;
    };
}

#endif //TANK_TROUBLE_CONTROL_EVENT_H
