//
// Created by zr on 23-2-16.
//

#include "Window.h"

#include <algorithm>
#include <memory>
#include "view/GameView.h"
#include "view/GameLobby.h"
#include "defs.h"
#include "controller/LocalController.h"
#include "controller/OnlineController.h"

namespace TankTrouble
{
    namespace
    {
        bool isEnter(guint keyval)
        {
            return keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter;
        }

        bool isArrow(guint keyval)
        {
            return keyval == GDK_KEY_Up || keyval == GDK_KEY_Down ||
                   keyval == GDK_KEY_Left || keyval == GDK_KEY_Right;
        }
    }

    Window::Window()
    {
        set_title("TankTrouble");
        set_default_size(WINDOW_WIDTH, WINDOW_HEIGHT);
        set_resizable(false);
        add_events(Gdk::KEY_PRESS_MASK | Gdk::KEY_RELEASE_MASK | Gdk::FOCUS_CHANGE_MASK);
        entryView.signal_choose_local().connect(sigc::mem_fun(*this, &Window::onUserChooseLocal));
        entryView.signal_choose_online().connect(sigc::mem_fun(*this, &Window::onUserChooseOnline));
        loginView.signal_login_clicked().connect(sigc::mem_fun(*this, &Window::onUserLogin));
        loginView.signal_back_clicked().connect(sigc::mem_fun(*this, &Window::toEntryView));
        add(entryView);

        loginSuccessNotifier.connect(sigc::mem_fun(*this, &Window::onLoginSuccess));
        roomUpdateNotifier.connect(sigc::mem_fun(*this, &Window::onRoomsUpdate));
        gameOnNotifier.connect(sigc::mem_fun(*this, &Window::onGameBegin));
        gameOffNotifier.connect(sigc::mem_fun(*this, &Window::onGameOff));
        disconnectedNotifier.connect(sigc::mem_fun(*this, &Window::onDisconnected));

        entryView.signal_choose_practice().connect([this] { startLocalGame(SoloMode::Practice); });
        entryView.signal_choose_easy().connect([this] { startLocalGame(SoloMode::Easy); });
        entryView.signal_choose_duel().connect([this] { startLocalGame(SoloMode::Duel); });
        entryView.show();
    }

    void Window::notifyLoginSuccess() {loginSuccessNotifier.emit();}

    void Window::notifyRoomUpdate() {roomUpdateNotifier.emit();}

    void Window::notifyGameOn() {gameOnNotifier.emit();}

    void Window::notifyGameOff() {gameOffNotifier.emit();}

    void Window::notifyDisconnected() {disconnectedNotifier.emit();}

    void Window::onUserChooseLocal()
    {
        startLocalGame(SoloMode::Standard);
    }

    void Window::startLocalGame(SoloMode mode)
    {
        remove();
        ctl = std::make_unique<LocalController>(mode);
        ctl->start();
        gameView = std::make_unique<GameView>(ctl.get());
        gameView->signal_quit_game().connect(sigc::mem_fun(*this, &Window::toEntryView));
        gameView->signal_resumed().connect(sigc::mem_fun(*this, &Window::releaseDrivingOnResume));
        add(*gameView);
        gameView->show();
    }

    void Window::onUserChooseOnline()
    {
        remove();
        loginView.setConnecting(false);
        add(loginView);
        loginView.show();
    }

    void Window::onUserLogin(const std::string& nickname, const std::string& address, uint16_t port)
    {
        loginView.setConnecting(true);
        auto online = std::make_unique<OnlineController>(this, Inet4Address(address, port));
        online->start();
        online->login(nickname);
        ctl = std::move(online);
        loginTimeout = Glib::signal_timeout().connect(sigc::mem_fun(*this, &Window::onLoginTimeout), 8000);
    }

    bool Window::onLoginTimeout()
    {
        auto* online = dynamic_cast<OnlineController*>(ctl.get());
        if(online && get_child() == &loginView)
        {
            if(online->isDisconnected())
                onDisconnected();
            else if(online->isReady())
                onLoginSuccess();
            else
                showConnectionError("连接超时，请检查服务器地址和端口后重试。");
        }
        return false;
    }

    void Window::onDisconnected()
    {
        auto* online = dynamic_cast<OnlineController*>(ctl.get());
        if(online && online->isDisconnected())
            showConnectionError("与服务器的连接已断开。");
    }

    void Window::showConnectionError(const Glib::ustring& message)
    {
        // The newly focused retry button must only respond to a fresh key press.
        for(auto& key : physicalKeys)
            key.second = KeyState::IgnoreUntilRelease;
        closeSession();
        add(loginView);
        loginView.show();
        loginView.offerReconnect(message);
    }

    void Window::closeSession()
    {
        resetControls();
        loginTimeout.disconnect();
        remove();
        gameView.reset();
        gameLobby.reset();
        ctl.reset();
        escapePressed = false;
    }

    void Window::toEntryView()
    {
        closeSession();
        add(entryView);
        entryView.show();
    }

    void Window::onLoginSuccess()
    {
        auto* onlineController = dynamic_cast<OnlineController*>(ctl.get());
        if(get_child() != &loginView || !onlineController || !onlineController->isReady())
            return;
        loginTimeout.disconnect();
        remove();
        gameLobby = std::make_unique<GameLobby>(onlineController);
        gameLobby->signal_logout().connect(sigc::mem_fun(*this, &Window::toEntryView));
        add(*gameLobby);
        gameLobby->show();
        gameLobby->getRoomInfo();
    }

    void Window::onRoomsUpdate()
    {
        if(gameLobby)
            gameLobby->getRoomInfo();
    }

    void Window::onGameBegin()
    {
        auto* online = dynamic_cast<OnlineController*>(ctl.get());
        if(get_child() != gameLobby.get() || !online || !online->isMatchReady())
            return;
        remove();
        gameView = std::make_unique<GameView>(ctl.get());
        add(*gameView);
        gameView->signal_quit_game().
            connect(sigc::mem_fun(*this, &Window::onGameOff));
        gameView->show();
    }

    void Window::onGameOff()
    {
        if(!gameLobby || get_child() != gameView.get())
            return;
        resetControls();
        remove();
        add(*gameLobby);
        gameLobby->show();
        gameLobby->getRoomInfo();
    }

    bool Window::isPlaying() const
    {
        return ctl && gameView && get_child() == gameView.get();
    }

    void Window::resetControls()
    {
        drivingKeysAwaitingRelease.clear();
        for(auto& driver : drivers)
        {
            for(auto& axis : driver.axes)
                axis.held.clear();
            driver.fireKeys.clear();
        }
    }

    void Window::releaseDrivingOnResume()
    {
        // A held key stays inactive until released. Other keys on its axis are free to drive.
        for(auto& driver : drivers)
        {
            for(auto& axis : driver.axes)
            {
                drivingKeysAwaitingRelease.insert(axis.held.begin(), axis.held.end());
                axis.held.clear();
            }
        }
    }

    const Window::DrivingDirection* Window::DrivingAxis::direction(guint keyval) const
    {
        if(keyval == first.arrow || keyval == first.letter)
            return &first;
        if(keyval == second.arrow || keyval == second.letter)
            return &second;
        return nullptr;
    }

    const Window::DrivingDirection* Window::DrivingAxis::active() const
    {
        return held.empty() ? nullptr : direction(held.back());
    }

    bool Window::DrivingAxis::handle(guint keyval, bool pressed, Controller* controller,
                                     ControlEvent::Seat seat)
    {
        if(!direction(keyval))
            return false;
        const auto it = std::find(held.begin(), held.end(), keyval);
        if(pressed == (it != held.end()))
            return true;
        const auto previous = active();
        if(pressed)
            held.push_back(keyval);
        else
            held.erase(it);
        const auto current = active();
        if(controller && previous != current)
        {
            if(previous)
                controller->dispatchEvent(new ControlEvent(previous->stop, seat));
            if(current)
                controller->dispatchEvent(new ControlEvent(current->start, seat));
        }
        return true;
    }

    bool Window::handleGameKey(guint keyval, bool pressed)
    {
        if(!isPlaying())
        {
            // A key held to activate a menu button must be released before it can fire.
            if(get_child() == &entryView && (keyval == GDK_KEY_space || isEnter(keyval)))
            {
                auto& fireKeys = drivers[isEnter(keyval) ? 1 : 0].fireKeys;
                if(pressed)
                    fireKeys.insert(keyval);
                else
                    fireKeys.erase(keyval);
            }
            return false;
        }

        if(keyval == GDK_KEY_Escape && gameView->canPause())
        {
            if(pressed && !escapePressed)
                gameView->togglePause();
            escapePressed = pressed;
            return true;
        }
        const bool duel = gameView->isLocalDuel();
        const bool second = duel && (isArrow(keyval) || isEnter(keyval));
        const auto seat = second ? ControlEvent::Seat::Two : ControlEvent::Seat::One;
        auto& driver = drivers[second ? 1 : 0];
        if(keyval == GDK_KEY_space || (duel && isEnter(keyval)))
        {
            if(pressed)
            {
                const bool newPress = driver.fireKeys.empty();
                driver.fireKeys.insert(keyval);
                if(newPress && !gameView->isPaused())
                    ctl->dispatchEvent(new ControlEvent(ControlEvent::Fire, seat));
            }
            else
                driver.fireKeys.erase(keyval);
            return true;
        }
        const auto drivingKey = gdk_keyval_to_lower(keyval);
        const auto blocked = drivingKeysAwaitingRelease.find(drivingKey);
        if(blocked != drivingKeysAwaitingRelease.end())
        {
            if(!pressed)
                drivingKeysAwaitingRelease.erase(blocked);
            return true;
        }
        Controller* activeController = gameView->isPaused() ? nullptr : ctl.get();
        for(auto& axis : driver.axes)
            if(axis.handle(drivingKey, pressed, activeController, seat))
                return true;
        return false;
    }

    bool Window::on_key_press_event(GdkEventKey* event)
    {
        auto key = physicalKeys.emplace(event->hardware_keycode, KeyState::Held).first;
        if(key->second == KeyState::IgnoreUntilRelease)
            return true;
        if((event->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK | GDK_SUPER_MASK)) &&
           g_unichar_isalpha(gdk_keyval_to_unicode(event->keyval)))
            return Gtk::Window::on_key_press_event(event);
        return handleGameKey(event->keyval, true) || Gtk::Window::on_key_press_event(event);
    }

    bool Window::on_key_release_event(GdkEventKey* event)
    {
        const auto key = physicalKeys.extract(event->hardware_keycode);
        if(!key.empty() && key.mapped() == KeyState::IgnoreUntilRelease)
            return true;
        return handleGameKey(event->keyval, false) || Gtk::Window::on_key_release_event(event);
    }

    bool Window::on_focus_out_event(GdkEventFocus* event)
    {
        if(isPlaying())
        {
            for(const auto seat : {ControlEvent::Seat::One, ControlEvent::Seat::Two})
            {
                for(const auto& axis : drivers[static_cast<std::size_t>(seat)].axes)
                    if(const auto direction = axis.active())
                        ctl->dispatchEvent(new ControlEvent(direction->stop, seat));
            }
        }
        resetControls();
        escapePressed = false;
        physicalKeys.clear();
        return Gtk::Window::on_focus_out_event(event);
    }

    Window::~Window()
    {
        loginTimeout.disconnect();
        gameView.reset();
        gameLobby.reset();
        ctl.reset();
    }
}
