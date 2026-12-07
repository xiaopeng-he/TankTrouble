//
// Created by zr on 23-3-3.
//

#include "GameView.h"
#include "defs.h"

namespace TankTrouble
{
    namespace
    {
        void addBattleStyles(const Glib::RefPtr<Gdk::Screen>& screen)
        {
            static const bool installed = [&screen] {
                auto provider = Gtk::CssProvider::create();
                provider->load_from_data(R"CSS(
.battle-panel { background-color: #162831; color: #eef7f5; padding: 16px; }
.battle-panel .scoreboard-title { font-size: 18px; font-weight: bold; }
.battle-panel .scoreboard-row { background-color: #223942; border-radius: 6px; padding: 4px 8px; }
.battle-panel .local-player { background-color: #33525a; }
.battle-panel .you-marker { background-color: #a0e8d9; color: #12343b;
                            border-radius: 4px; padding: 1px 4px; font-size: 11px; font-weight: bold; }
.battle-panel .player-score { color: #8debd9; font-size: 16px; font-weight: bold; }
.battle-panel .controls-hint { color: #bed4d8; font-size: 12px; }
.battle-panel button { background-image: none; background-color: #25424b; color: #eef7f5;
                       border: 1px solid #52717a; border-radius: 6px; box-shadow: none; }
.battle-panel button:hover { background-color: #335863; }
)CSS");
                Gtk::StyleContext::add_provider_for_screen(
                    screen, provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
                return true;
            }();
            (void)installed;
        }
    }

    GameView::GameView(Controller* ctl):
            Gtk::Box(Gtk::ORIENTATION_HORIZONTAL),
            ctl(ctl),
            gameArea(ctl),
            panel(Gtk::ORIENTATION_VERTICAL, 12),
            scoreboardTitle("比分"),
            scoreboard(Gtk::ORIENTATION_VERTICAL, 5),
            quitBtn("退出")
    {
        addBattleStyles(get_screen());
        gameArea.set_size_request(GAME_VIEW_WIDTH, GAME_VIEW_HEIGHT);
        pack_start(gameArea, Gtk::PACK_SHRINK);

        panel.set_size_request(GAME_PANEL_WIDTH, GAME_VIEW_HEIGHT);
        panel.get_style_context()->add_class("battle-panel");
        scoreboardTitle.set_xalign(0.0);
        scoreboardTitle.get_style_context()->add_class("scoreboard-title");
        panel.pack_start(scoreboardTitle, Gtk::PACK_SHRINK);
        panel.pack_start(scoreboard, Gtk::PACK_EXPAND_WIDGET);

        controlsHint.set_text("↑ ↓ 前进／后退\n← → 左转／右转\n空格键开火");
        controlsHint.set_xalign(0.0);
        controlsHint.get_style_context()->add_class("controls-hint");
        panel.pack_start(controlsHint, Gtk::PACK_SHRINK);

        quitBtn.set_can_focus(false);
        quitBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameView::onQuit));
        panel.pack_start(quitBtn, Gtk::PACK_SHRINK);
        pack_start(panel, Gtk::PACK_EXPAND_WIDGET);

        updateScoreboard();
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &GameView::updateScoreboard), 100);
        show_all_children();
    }

    bool GameView::updateScoreboard()
    {
        const auto players = ctl->getPlaysInfo();
        while(playerInfoItems.size() > players.size())
            playerInfoItems.pop_back();
        for(std::size_t i = 0; i < players.size(); ++i)
        {
            if(i == playerInfoItems.size())
            {
                auto item = std::make_unique<PlayerInfoItem>();
                scoreboard.pack_start(*item, Gtk::PACK_SHRINK);
                item->show_all();
                playerInfoItems.push_back(std::move(item));
            }
            playerInfoItems[i]->update(players[i]);
        }
        return true;
    }

    sigc::signal<void> GameView::signal_quit_game() {return quit_s;}

    void GameView::onQuit()
    {
        ctl->quitGame();
        quit_s.emit();
    }
}