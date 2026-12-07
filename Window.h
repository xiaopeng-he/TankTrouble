//
// Created by zr on 23-2-16.
//

#ifndef TANK_TROUBLE_WINDOW_H
#define TANK_TROUBLE_WINDOW_H
#include <gtkmm.h>
#include <array>
#include <map>
#include <memory>
#include <set>
#include <vector>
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
        void notifyDisconnected();

    private:

        void onUserChooseLocal();
        void startLocalGame(SoloMode mode);
        void onUserChooseOnline();
        void onUserLogin(const std::string& nickname, const std::string& address, uint16_t port);
        bool onLoginTimeout();
        void closeSession();
        void showConnectionError(const Glib::ustring& message);
        void onDisconnected();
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
        Glib::Dispatcher disconnectedNotifier;

        bool isPlaying() const;
        void resetControls();
        void releaseDrivingOnResume();
        bool handleGameKey(guint keyval, bool pressed);

        struct DrivingDirection
        {
            guint arrow;
            guint letter;
            ControlEvent::Operation start;
            ControlEvent::Operation stop;
        };

        struct DrivingAxis
        {
            DrivingDirection first;
            DrivingDirection second;
            std::vector<guint> held;
            const DrivingDirection* direction(guint keyval) const;
            const DrivingDirection* active() const;
            bool handle(guint keyval, bool pressed, Controller* controller, ControlEvent::Seat seat);
        };

        struct DriverInput
        {
            std::array<DrivingAxis, 2> axes {{
                {{GDK_KEY_Up, GDK_KEY_w, ControlEvent::Forward, ControlEvent::StopForward},
                 {GDK_KEY_Down, GDK_KEY_s, ControlEvent::Backward, ControlEvent::StopBackward}, {}},
                {{GDK_KEY_Left, GDK_KEY_a, ControlEvent::RotateCCW, ControlEvent::StopRotateCCW},
                 {GDK_KEY_Right, GDK_KEY_d, ControlEvent::RotateCW, ControlEvent::StopRotateCW}, {}}
            }};
            std::set<guint> fireKeys;
        };
        std::array<DriverInput, 2> drivers;
        std::set<guint> drivingKeysAwaitingRelease;
        enum class KeyState { Held, IgnoreUntilRelease };
        std::map<guint16, KeyState> physicalKeys;
        bool escapePressed = false;
    };
}

#endif //TANK_TROUBLE_WINDOW_H
