//
// Created by zr on 23-2-8.
//

#include "Tank.h"
#include "Shell.h"
#include "util/Math.h"
#include "util/Id.h"

namespace TankTrouble
{
    Tank::Tank(int id, const util::Vec& p, double angle, const Color& c):
        Object(p, angle, c, id),
        remainBullets(MaxAmmo)
    {}

    void Tank::stop()
    {
        movingStatus = 0;
        movingStatus |= MOVING_STATIONARY;
    }

    void Tank::forward(bool enable)
    {
        if(enable)
        {
            movingStatus &= ~MOVING_BACKWARD;
            movingStatus |= MOVING_FORWARD;
        }
        else movingStatus &= ~MOVING_FORWARD;
    }

    void Tank::backward(bool enable)
    {
        if(enable)
        {
            movingStatus &= ~MOVING_FORWARD;
            movingStatus |= MOVING_BACKWARD;
        }
        else movingStatus &= ~MOVING_BACKWARD;
    }

    void Tank::rotateCW(bool enable)
    {
        if(enable)
        {
            movingStatus &= ~ROTATING_CCW;
            movingStatus |= ROTATING_CW;
        }
        else movingStatus &= ~ROTATING_CW;
    }

    void Tank::rotateCCW(bool enable)
    {
        if(enable)
        {
            movingStatus &= ~ROTATING_CW;
            movingStatus |= ROTATING_CCW;
        }
        else movingStatus &= ~ROTATING_CCW;
    }

    bool Tank::isForwarding() {return movingStatus & MOVING_FORWARD;}

    bool Tank::isBackwarding() {return movingStatus & MOVING_BACKWARD;}

    bool Tank::isRotatingCW() {return movingStatus & ROTATING_CW;}

    bool Tank::isRotatingCCW() {return movingStatus & ROTATING_CCW;}

    void Tank::draw(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        cr->save();
        cr->translate(posInfo.pos.x(), posInfo.pos.y());
        cr->rotate(-util::deg2Rad(posInfo.angle));

        // Treads and hull share the simulation's collision dimensions.
        constexpr double halfLength = TANK_HEIGHT / 2.0;
        constexpr double halfWidth = TANK_WIDTH / 2.0;
        cr->set_source_rgb(0.35, 0.42, 0.46);
        cr->rectangle(-halfLength, -halfWidth, TANK_HEIGHT, 5);
        cr->rectangle(-halfLength, halfWidth - 5, TANK_HEIGHT, 5);
        cr->fill();

        cr->set_source_rgb(0.14, 0.20, 0.24);
        for(int x = -12; x <= 12; x += 4)
        {
            cr->rectangle(x, -halfWidth, 1, 5);
            cr->rectangle(x, halfWidth - 5, 1, 5);
        }
        cr->fill();

        cr->set_source_rgb(color[0], color[1], color[2]);
        cr->rectangle(-halfLength + 2, -halfWidth + 3, TANK_HEIGHT - 4, TANK_WIDTH - 6);
        cr->fill();

        cr->set_source_rgb(0.10, 0.16, 0.20);
        cr->arc(0, 0, 6, 0, 2 * M_PI);
        cr->fill();
        cr->rectangle(0, -2.5, 17, 5);
        cr->fill();
        cr->set_source_rgb(color[0], color[1], color[2]);
        cr->rectangle(10, -1, 6, 2);
        cr->fill();
        cr->arc(0, 0, 3, 0, 2 * M_PI);
        cr->fill();
        cr->restore();
    }

    Object::PosInfo Tank::getNextPosition(int movingStep, int rotationStep)
    {
        Object::PosInfo next = getNextPosition(posInfo, movingStatus, movingStep, rotationStep);
        nextPos = next;
        return next;
    }

    Object::PosInfo Tank::getNextPosition(const Object::PosInfo& cur, int movingStatus, int movingStep, int rotationStep)
    {
        if(movingStep == 0)
            movingStep = TANK_MOVING_STEP;
        if(rotationStep == 0)
            rotationStep = Tank::ROTATING_STEP;
        Object::PosInfo next = cur;
        if(movingStatus & ROTATING_CW)
            next.angle = static_cast<int>(360 + cur.angle - rotationStep) % 360;
        if(movingStatus & ROTATING_CCW)
            next.angle = static_cast<int>(cur.angle + rotationStep) % 360;
        if(movingStatus & MOVING_FORWARD)
            next.pos = util::polar2Cart(next.angle, movingStep, cur.pos);
        if(movingStatus & MOVING_BACKWARD)
            next.pos = util::polar2Cart(next.angle + 180, movingStep, cur.pos);
        return next;
    }

    void Tank::moveToNextPosition()
    {
        posInfo = nextPos;
    }

    ObjType Tank::type() {return OBJ_TANK;}

    int Tank::remainShells() const {return remainBullets;}

    Shell* Tank::makeShell()
    {
        remainBullets--;
        util::Vec shellPos = util::polar2Cart(posInfo.angle, 15, posInfo.pos);
        return new Shell(util::Id::getShellId(), shellPos, posInfo.angle, _id);
    }

    void Tank::getRemainShell() {remainBullets++;}
}
