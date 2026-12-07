#ifndef TANK_TROUBLE_ENTRY_VIEW_H
#define TANK_TROUBLE_ENTRY_VIEW_H

#include <gtkmm.h>

namespace TankTrouble
{
    class EntryView : public Gtk::Box
    {
    public:
        EntryView();
        Glib::SignalProxy<void> signal_choose_local();
        Glib::SignalProxy<void> signal_choose_easy();
        Glib::SignalProxy<void> signal_choose_online();
        Glib::SignalProxy<void> signal_choose_practice();
        Glib::SignalProxy<void> signal_choose_duel();

    private:
        class ModeButton : public Gtk::Button
        {
        public:
            ModeButton(const Glib::ustring& title, const Glib::ustring& description);

        private:
            Gtk::Box labels;
            Gtk::Label titleLabel;
            Gtk::Label descriptionLabel;
        };

        bool drawPreview(const Cairo::RefPtr<Cairo::Context>& cr);

        Gtk::Box menu;
        Gtk::Label title;
        ModeButton practiceBtn;
        ModeButton localBtn;
        ModeButton duelBtn;
        ModeButton onlineBtn;
        Gtk::Label controls;
        Gtk::DrawingArea preview;
        Gtk::Popover difficultyPopover;
        Gtk::Box difficultyOptions;
        ModeButton easyBtn;
        ModeButton standardBtn;
    };
}

#endif //TANK_TROUBLE_ENTRY_VIEW_H
