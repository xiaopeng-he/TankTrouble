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

        entryView.signal_choose_practice().connect([this] { startSoloGame(SoloMode::Practice); });
        entryView.signal_choose_easy().connect([this] { startSoloGame(SoloMode::Easy); });
        entryView.show();
    }

    void Window::notifyLoginSuccess() {loginSuccessNotifier.emit();}

    void Window::notifyRoomUpdate() {roomUpdateNotifier.emit();}

    void Window::notifyGameOn() {gameOnNotifier.emit();}

    void Window::notifyGameOff() {gameOffNotifier.emit();}

    void Window::onUserChooseLocal()
    {
        startSoloGame(SoloMode::Standard);
    }

    void Window::startSoloGame(SoloMode mode)
    {
        remove();
        ctl = std::make_unique<LocalController>(mode);
        ctl->start();
        gameView = std::make_unique<GameView>(ctl.get());
        gameView->signal_quit_game().connect(sigc::mem_fun(*this, &Window::toEntryView));
        gameView->signal_pause_changed().connect(sigc::mem_fun(*this, &Window::resetControls));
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
        ctl.reset();
        loginView.setConnecting(false);
        loginView.showError("连接超时，请检查服务器地址和端口后重试。");
        return false;
    }

    void Window::toEntryView()
    {
        resetControls();
        remove();
        loginTimeout.disconnect();
        if(gameView) gameView.reset();
        if(gameLobby) gameLobby.reset();
        if(ctl) ctl.reset();
        escapePressed = false;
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
        for(auto& axis : drivingAxes)
            axis.held.clear();
        spacePressed = false;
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

    bool Window::DrivingAxis::handle(guint keyval, bool pressed, Controller& controller)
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
        if(previous != current)
        {
            if(previous)
                controller.dispatchEvent(new ControlEvent(previous->stop));
            if(current)
                controller.dispatchEvent(new ControlEvent(current->start));
        }
        return true;
    }

    bool Window::handleGameKey(guint keyval, bool pressed)
    {
        if(!isPlaying())
            return false;

        if(keyval == GDK_KEY_Escape && gameView->canPause())
        {
            if(pressed && !escapePressed)
                gameView->togglePause();
            escapePressed = pressed;
            return true;
        }
        if(gameView->isPaused())
            return keyval == GDK_KEY_space;

        for(auto& axis : drivingAxes)
            if(axis.handle(gdk_keyval_to_lower(keyval), pressed, *ctl))
                return true;

        if(keyval != GDK_KEY_space)
            return false;
        if(pressed && !spacePressed)
            ctl->dispatchEvent(new ControlEvent(ControlEvent::Fire));
        spacePressed = pressed;
        return true;
    }

    bool Window::on_key_press_event(GdkEventKey* event)
    {
        if((event->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK | GDK_SUPER_MASK)) &&
           g_unichar_isalpha(gdk_keyval_to_unicode(event->keyval)))
            return Gtk::Window::on_key_press_event(event);
        return handleGameKey(event->keyval, true) || Gtk::Window::on_key_press_event(event);
    }

    bool Window::on_key_release_event(GdkEventKey* event)
    {
        return handleGameKey(event->keyval, false) || Gtk::Window::on_key_release_event(event);
    }

    bool Window::on_focus_out_event(GdkEventFocus* event)
    {
        if(isPlaying())
        {
            for(const auto& axis : drivingAxes)
                if(const auto direction = axis.active())
                    ctl->dispatchEvent(new ControlEvent(direction->stop));
        }
        resetControls();
        escapePressed = false;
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
