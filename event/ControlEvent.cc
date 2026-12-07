//
// Created by zr on 23-2-16.
//

#include "ControlEvent.h"

namespace TankTrouble
{
    ControlEvent::ControlEvent(Operation op, Seat seat):
        ev::Event("ControlEvent", 1),
        op(op), playerSeat(seat) {}

    ControlEvent::ControlEvent(): ControlEvent(StopForward){}

    ControlEvent::Operation ControlEvent::operation() const {return op;}

    ControlEvent::Seat ControlEvent::seat() const {return playerSeat;}
}