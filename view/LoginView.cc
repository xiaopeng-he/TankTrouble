#include "LoginView.h"

#include <arpa/inet.h>
#include <charconv>

namespace TankTrouble
{
    LoginView::LoginView():
        Gtk::Box(Gtk::ORIENTATION_HORIZONTAL),
        form(Gtk::ORIENTATION_VERTICAL, 7),
        title("多人对战"),
        nicknameLabel("昵称"),
        addressLabel("服务器 IPv4 地址和端口"),
        endpoint(Gtk::ORIENTATION_HORIZONTAL, 8),
        actions(Gtk::ORIENTATION_HORIZONTAL, 8),
        backBtn("返回"),
        loginBtn("登录")
    {
        auto provider = Gtk::CssProvider::create();
        provider->load_from_data(R"CSS(
.online-login { background-color: #101d25; color: #ecf6f6; }
.online-login .login-title { font-size: 28px; font-weight: bold; }
.online-login .login-status { color: #b7e7dd; }
.online-login .login-error { color: #ffc0ac; }
.online-login entry { background-image: none; background-color: #1b3039; color: #ecf6f6;
                      border-color: #47646e; }
.online-login entry:focus { border-color: #85e2cf; }
.online-login button { background-image: none; background-color: #294750; color: #ecf6f6;
                       border-color: #47646e; text-shadow: none; }
.online-login button:hover { border-color: #85e2cf; }
.online-login button.suggested-action { background-color: #85e2cf; color: #0e2629; }
.online-login button:disabled { background-color: #23363e; color: #a3b6bc; }
)CSS");
        Gtk::StyleContext::add_provider_for_screen(get_screen(), provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        get_style_context()->add_class("online-login");
        title.get_style_context()->add_class("login-title");
        status.get_style_context()->add_class("login-status");
        loginBtn.get_style_context()->add_class("suggested-action");

        form.set_size_request(336, -1);
        form.set_halign(Gtk::ALIGN_CENTER);
        form.set_valign(Gtk::ALIGN_CENTER);
        pack_start(form, Gtk::PACK_EXPAND_WIDGET);
        for(auto* label : {&title, &nicknameLabel, &addressLabel, &status})
            label->set_xalign(0.0);
        title.set_margin_bottom(12);
        form.pack_start(title, Gtk::PACK_SHRINK);

        nicknameEntry.set_max_length(50);
        nicknameEntry.get_accessible()->set_name("昵称");
        form.pack_start(nicknameLabel, Gtk::PACK_SHRINK);
        form.pack_start(nicknameEntry, Gtk::PACK_SHRINK);

        addressEntry.set_max_length(15);
        addressEntry.set_text("110.40.210.125");
        addressEntry.get_accessible()->set_name("服务器 IPv4 地址");
        portEntry.set_width_chars(6);
        portEntry.set_max_length(5);
        portEntry.set_input_purpose(Gtk::INPUT_PURPOSE_DIGITS);
        portEntry.set_text("8080");
        portEntry.get_accessible()->set_name("端口");
        form.pack_start(addressLabel, Gtk::PACK_SHRINK);
        endpoint.pack_start(addressEntry, Gtk::PACK_EXPAND_WIDGET);
        endpoint.pack_start(portEntry, Gtk::PACK_SHRINK);
        form.pack_start(endpoint, Gtk::PACK_SHRINK);

        status.set_size_request(-1, 24);
        form.pack_start(status, Gtk::PACK_SHRINK);
        actions.pack_start(backBtn, Gtk::PACK_EXPAND_WIDGET);
        actions.pack_start(loginBtn, Gtk::PACK_EXPAND_WIDGET);
        form.pack_start(actions, Gtk::PACK_SHRINK);

        const auto submit = sigc::mem_fun(*this, &LoginView::login);
        loginBtn.signal_clicked().connect(submit);
        nicknameEntry.signal_activate().connect(submit);
        addressEntry.signal_activate().connect(submit);
        portEntry.signal_activate().connect(submit);
        const auto clearError = [this] {
            if(status.get_style_context()->has_class("login-error"))
            {
                status.get_style_context()->remove_class("login-error");
                status.set_text("");
            }
        };
        nicknameEntry.signal_changed().connect(clearError);
        addressEntry.signal_changed().connect(clearError);
        portEntry.signal_changed().connect(clearError);
        show_all_children();
    }

    sigc::signal<void, std::string, std::string, uint16_t> LoginView::signal_login_clicked() {return login_s;}
    Glib::SignalProxy<void> LoginView::signal_back_clicked() {return backBtn.signal_clicked();}

    void LoginView::setConnecting(bool connecting)
    {
        nicknameEntry.set_sensitive(!connecting);
        endpoint.set_sensitive(!connecting);
        loginBtn.set_sensitive(!connecting);
        if(!connecting)
            loginBtn.set_label("登录");
        status.get_style_context()->remove_class("login-error");
        status.set_text(connecting ? "正在连接服务器…" : "");
        backBtn.set_label(connecting ? "取消" : "返回");
    }

    void LoginView::showError(const Glib::ustring& message)
    {
        status.get_style_context()->add_class("login-error");
        status.set_text(message);
    }

    void LoginView::offerReconnect(const Glib::ustring& message)
    {
        setConnecting(false);
        showError(message);
        loginBtn.set_label("重新连接");
        loginBtn.grab_focus();
    }

    void LoginView::login()
    {
        if(!loginBtn.get_sensitive())
            return;

        const std::string nickname = nicknameEntry.get_text();
        const std::string address = addressEntry.get_text();
        const std::string portText = portEntry.get_text();
        in_addr parsedAddress{};
        unsigned int port = 0;
        const auto end = portText.data() + portText.size();
        const auto parsedPort = std::from_chars(portText.data(), end, port);

        if(nickname.find_first_not_of(" \t") == std::string::npos)
            showError("请输入昵称。");
        else if(inet_pton(AF_INET, address.c_str(), &parsedAddress) != 1 || parsedAddress.s_addr == INADDR_ANY)
            showError("请输入有效的 IPv4 地址，例如 127.0.0.1。");
        else if(parsedPort.ec != std::errc{} || parsedPort.ptr != end || port == 0 || port > 65534)
            showError("端口必须是 1–65534 之间的数字。");
        else
            login_s.emit(nickname, address, static_cast<uint16_t>(port));
    }
}
