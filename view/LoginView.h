#ifndef TANK_TROUBLE_LOGIN_VIEW_H
#define TANK_TROUBLE_LOGIN_VIEW_H

#include <cstdint>
#include <gtkmm.h>

namespace TankTrouble
{
    class LoginView : public Gtk::Box
    {
    public:
        LoginView();
        sigc::signal<void, std::string, std::string, uint16_t> signal_login_clicked();
        Glib::SignalProxy<void> signal_back_clicked();
        void setConnecting(bool connecting);
        void offerReconnect(const Glib::ustring& message);

    private:
        void login();
        void showError(const Glib::ustring& message);

        Gtk::Box form;
        Gtk::Label title;
        Gtk::Label nicknameLabel;
        Gtk::Entry nicknameEntry;
        Gtk::Label addressLabel;
        Gtk::Box endpoint;
        Gtk::Entry addressEntry;
        Gtk::Entry portEntry;
        Gtk::Label status;
        Gtk::Box actions;
        Gtk::Button backBtn;
        Gtk::Button loginBtn;
        sigc::signal<void, std::string, std::string, uint16_t> login_s;
    };
}

#endif //TANK_TROUBLE_LOGIN_VIEW_H
