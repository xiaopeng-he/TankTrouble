//
// Created by zr on 23-2-16.
//

#ifndef TANK_TROUBLE_WINDOW_H
#define TANK_TROUBLE_WINDOW_H
#include <gtkmm.h>
#include <array>
#include <memory>
#include "view/EntryView.h"
#include "view/LoginView.h"
#include "Controller.h"
#include "event/ControlEvent.h"

namespace TankTrouble
{
    class GameView;
    class GameLobby;
    enum class SoloMode;

    class Window : public Gtk::Window
    {
    public:
        Window();
        ~Window() override;
        bool on_key_press_event(GdkEventKey* key_event) override;
        bool on_key_release_event(GdkEventKey* key_event) override;

    protected:
        bool on_focus_out_event(GdkEventFocus* event) override;

    public:
        void notifyLoginSuccess();
        void notifyRoomUpdate();
        void notifyGameOn();
        void notifyGameOff();

    private:

        void onUserChooseLocal();
        void startSoloGame(SoloMode mode);
        void onUserChooseOnline();
        void onUserLogin(const std::string& nickname, const std::string& address, uint16_t port);
        bool onLoginTimeout();
        void toEntryView();

        void onLoginSuccess();
        void onRoomsUpdate();
        void onGameBegin();
        void onGameOff();

        std::unique_ptr<Controller> ctl;
        std::unique_ptr<GameView> gameView;
        std::unique_ptr<GameLobby> gameLobby;
        EntryView entryView;
        LoginView loginView;

        sigc::connection loginTimeout;
        Glib::Dispatcher loginSuccessNotifier;
        Glib::Dispatcher roomUpdateNotifier;
        Glib::Dispatcher gameOnNotifier;
        Glib::Dispatcher gameOffNotifier;

        bool isPlaying() const;
        void resetControls();
        bool handleGameKey(guint keyval, bool pressed);

        struct MovementKey
        {
            guint keyval;
            ControlEvent::Operation start;
            ControlEvent::Operation stop;
            bool pressed = false;
        };

        std::array<MovementKey, 4> movementKeys {{
            {GDK_KEY_Up, ControlEvent::Forward, ControlEvent::StopForward},
            {GDK_KEY_Down, ControlEvent::Backward, ControlEvent::StopBackward},
            {GDK_KEY_Left, ControlEvent::RotateCCW, ControlEvent::StopRotateCCW},
            {GDK_KEY_Right, ControlEvent::RotateCW, ControlEvent::StopRotateCW}
        }};
        bool spacePressed = false;
        bool escapePressed = false;
    };
}

#endif //TANK_TROUBLE_WINDOW_H
