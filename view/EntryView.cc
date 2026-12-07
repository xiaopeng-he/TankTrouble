#include "EntryView.h"
#include "Tank.h"
#include "defs.h"

#include <algorithm>

namespace TankTrouble
{
    namespace
    {
        void addMenuStyles(const Glib::RefPtr<Gdk::Screen>& screen)
        {
            static const bool installed = [&screen] {
                auto provider = Gtk::CssProvider::create();
                provider->load_from_data(R"CSS(
.entry-screen { background-color: #101d25; color: #ecf6f6; }
.entry-modes { padding: 14px 0 14px 30px; }
.entry-title { font-size: 34px; font-weight: 800; }
.entry-mode { background-image: none; box-shadow: none; text-shadow: none;
              border: 1px solid #3c5963; border-radius: 8px; padding: 8px 14px;
              background-color: #1b3039; color: #ecf6f6; }
.entry-mode:hover { background-color: #294750; border-color: #80d4c7; }
.entry-mode:focus { border-color: #a1f3e3; outline-color: #a1f3e3; }
.entry-mode:active { background-color: #355c64; }
.entry-mode.first-mode { background-color: #85e2cf; border-color: #85e2cf; color: #0e2629; }
.entry-mode.first-mode:hover { background-color: #b0f1e2; }
.entry-mode.first-mode:focus { border-color: #0e2629; outline-color: #0e2629; }
.entry-mode .mode-title { font-weight: 700; font-size: 16px; }
.entry-mode .mode-description { color: #bed4d8; font-size: 12px; }
.entry-mode.first-mode .mode-description { color: #214547; }
.entry-controls { color: #bed4d8; font-size: 12px; }
.solo-mode-popover { background-color: #14252d; color: #ecf6f6; border-color: #52737a; }
)CSS");
                Gtk::StyleContext::add_provider_for_screen(
                    screen, provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
                return true;
            }();
            (void)installed;
        }
    }

    EntryView::ModeButton::ModeButton(const Glib::ustring& title, const Glib::ustring& description):
        labels(Gtk::ORIENTATION_VERTICAL, 3),
        titleLabel(title),
        descriptionLabel(description)
    {
        get_style_context()->add_class("entry-mode");
        titleLabel.get_style_context()->add_class("mode-title");
        descriptionLabel.get_style_context()->add_class("mode-description");
        titleLabel.set_xalign(0.0);
        descriptionLabel.set_xalign(0.0);
        labels.pack_start(titleLabel, Gtk::PACK_SHRINK);
        labels.pack_start(descriptionLabel, Gtk::PACK_SHRINK);
        add(labels);
        get_accessible()->set_name(title);
    }

    EntryView::EntryView():
        Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 20),
        menu(Gtk::ORIENTATION_VERTICAL, 6),
        title("TankTrouble"),
        practiceBtn("射击练习", "从直线命中到借墙反弹"),
        localBtn("单人游戏", "选择轻松或标准难度"),
        duelBtn("同屏双人", "共用键盘，空格键和回车键分别开火"),
        onlineBtn("多人对战", "加入或创建 2–4 人房间"),
        controls("方向键或 WASD 驾驶     空格键开火"),
        difficultyPopover(localBtn),
        difficultyOptions(Gtk::ORIENTATION_VERTICAL, 7),
        easyBtn("轻松", "对手闪避较慢，进攻间隔更长"),
        standardBtn("标准", "原有的 Agent Smith 挑战")
    {
        addMenuStyles(get_screen());
        get_style_context()->add_class("entry-screen");
        menu.get_style_context()->add_class("entry-modes");
        title.get_style_context()->add_class("entry-title");
        controls.get_style_context()->add_class("entry-controls");
        practiceBtn.get_style_context()->add_class("first-mode");

        title.set_xalign(0.0);
        title.set_margin_bottom(4);
        controls.set_xalign(0.0);
        controls.set_margin_top(3);
        menu.set_size_request(320, -1);
        menu.set_valign(Gtk::ALIGN_CENTER);
        menu.pack_start(title, Gtk::PACK_SHRINK);
        menu.pack_start(practiceBtn, Gtk::PACK_SHRINK);
        menu.pack_start(localBtn, Gtk::PACK_SHRINK);
        menu.pack_start(duelBtn, Gtk::PACK_SHRINK);
        menu.pack_start(onlineBtn, Gtk::PACK_SHRINK);
        menu.pack_start(controls, Gtk::PACK_SHRINK);
        pack_start(menu, Gtk::PACK_SHRINK);

        preview.signal_draw().connect(sigc::mem_fun(*this, &EntryView::drawPreview));
        pack_start(preview, Gtk::PACK_EXPAND_WIDGET);
        difficultyPopover.set_position(Gtk::POS_RIGHT);
        difficultyPopover.get_style_context()->add_class("solo-mode-popover");
        difficultyOptions.set_margin_top(12);
        difficultyOptions.set_margin_bottom(12);
        difficultyOptions.set_margin_start(12);
        difficultyOptions.set_margin_end(12);
        difficultyOptions.pack_start(easyBtn, Gtk::PACK_SHRINK);
        difficultyOptions.pack_start(standardBtn, Gtk::PACK_SHRINK);
        difficultyPopover.add(difficultyOptions);
        difficultyOptions.show_all();
        localBtn.signal_clicked().connect([this] { difficultyPopover.popup(); });
        easyBtn.signal_clicked().connect([this] { difficultyPopover.popdown(); });
        standardBtn.signal_clicked().connect([this] { difficultyPopover.popdown(); });

        set_size_request(WINDOW_WIDTH, WINDOW_HEIGHT);
        show_all_children();
    }

    bool EntryView::drawPreview(const Cairo::RefPtr<Cairo::Context>& cr)
    {
        constexpr double boardWidth = 360;
        constexpr double boardHeight = 280;
        const double width = preview.get_allocated_width();
        const double height = preview.get_allocated_height();
        const double scale = std::min((width - 40) / boardWidth, (height - 70) / boardHeight);

        cr->save();
        cr->translate((width - scale * boardWidth) / 2 - 8, (height - scale * boardHeight) / 2);
        cr->scale(scale, scale);
        auto floor = Cairo::LinearGradient::create(0, 0, boardWidth, boardHeight);
        floor->add_color_stop_rgb(0, 0.10, 0.21, 0.24);
        floor->add_color_stop_rgb(1, 0.05, 0.10, 0.13);
        cr->set_source(floor);
        cr->rectangle(0, 0, boardWidth, boardHeight);
        cr->fill_preserve();
        cr->set_source_rgb(0.30, 0.43, 0.46);
        cr->set_line_width(2);
        cr->stroke();

        cr->set_source_rgb(0.17, 0.30, 0.33);
        cr->set_line_width(1);
        for(int x = 40; x < boardWidth; x += 40)
        {
            cr->move_to(x, 1);
            cr->line_to(x, boardHeight - 1);
        }
        for(int y = 40; y < boardHeight; y += 40)
        {
            cr->move_to(1, y);
            cr->line_to(boardWidth - 1, y);
        }
        cr->stroke();

        constexpr int walls[][4] = {
            {40, 40, 40, 120}, {40, 120, 120, 120}, {80, 80, 160, 80},
            {160, 80, 160, 160}, {120, 160, 160, 160}, {0, 200, 80, 200},
            {120, 200, 120, 240}, {200, 200, 200, 280}, {200, 240, 240, 240},
            {280, 160, 280, 200}, {200, 0, 200, 80}, {240, 40, 320, 40},
            {280, 80, 280, 120}, {280, 120, 360, 120}, {320, 200, 360, 200}
        };
        cr->set_source_rgb(0.38, 0.56, 0.58);
        cr->set_line_width(3);
        for(const auto& wall: walls)
        {
            cr->move_to(wall[0], wall[1]);
            cr->line_to(wall[2], wall[3]);
        }
        cr->stroke();

        cr->save();
        cr->set_source_rgba(1.0, 0.84, 0.48, 0.85);
        cr->set_line_width(2);
        const std::vector<double> dashes{6, 5};
        cr->set_dash(dashes, 0);
        cr->move_to(104, 187);
        cr->line_to(145, 160);
        cr->line_to(239, 221);
        cr->stroke();
        cr->restore();

        Tank left(1, util::Vec(82, 201), 33, {0.46, 0.88, 0.77});
        Tank right(2, util::Vec(256, 232), 149, {0.98, 0.43, 0.32});
        left.draw(cr);
        right.draw(cr);
        cr->restore();
        return true;
    }

    Glib::SignalProxy<void> EntryView::signal_choose_local() {return standardBtn.signal_clicked();}
    Glib::SignalProxy<void> EntryView::signal_choose_easy() {return easyBtn.signal_clicked();}
    Glib::SignalProxy<void> EntryView::signal_choose_online() {return onlineBtn.signal_clicked();}
    Glib::SignalProxy<void> EntryView::signal_choose_practice() {return practiceBtn.signal_clicked();}
    Glib::SignalProxy<void> EntryView::signal_choose_duel() {return duelBtn.signal_clicked();}
}
