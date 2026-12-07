//
// Created by zr on 23-3-3.
//

#include "GameView.h"
#include "defs.h"

#include <algorithm>

namespace TankTrouble
{
    namespace
    {
        constexpr char drivingHint[] = "↑ ↓ 或 W S　前进／后退\n← → 或 A D　左转／右转\n空格键开火";

        void addBattleStyles(const Glib::RefPtr<Gdk::Screen>& screen)
        {
            static const bool installed = [&screen] {
                auto provider = Gtk::CssProvider::create();
                provider->load_from_data(R"CSS(
.score-notice { background-color: #172d36; color: #f3fafa;
                border: 1px solid #729197; border-radius: 8px; padding: 8px 15px;
                font-size: 16px; font-weight: bold; }
.score-notice.own-score { background-color: #163e38; color: #c7fff2; border-color: #8debd9; }
.pause-card { background-color: #162831; color: #eef7f5; border: 1px solid #7faaa9;
               border-radius: 10px; padding: 23px 28px; }
.pause-card .pause-title { font-size: 23px; font-weight: bold; }
.pause-card button { background-image: none; background-color: #85e2cf; color: #10282a;
                     border-color: #85e2cf; text-shadow: none; }
.battle-panel { background-color: #162831; color: #eef7f5; padding: 16px; }
.battle-panel .scoreboard-title { font-size: 18px; font-weight: bold; }
.battle-panel .scoreboard-row { background-color: #223942; border-radius: 6px; padding: 4px 8px; }
.battle-panel .local-player { background-color: #33525a; }
.battle-panel .you-marker { background-color: #a0e8d9; color: #12343b;
                            border-radius: 4px; padding: 1px 4px; font-size: 11px; font-weight: bold; }
.battle-panel .player-score { color: #8debd9; font-size: 16px; font-weight: bold; }
.battle-panel .ammo-label { color: #e0efed; font-weight: bold; font-size: 13px; }
.battle-panel .ammo-gauge trough { border: none; background-color: transparent; padding: 0; }
.battle-panel .ammo-gauge block { min-width: 12px; min-height: 7px; border-radius: 2px; margin-right: 3px; }
.battle-panel .ammo-gauge block.filled { background-color: #8debd9; border-color: #8debd9; }
.battle-panel .ammo-gauge block.empty { background-color: #2b4650; border-color: #59727a; }
.battle-panel .controls-hint { color: #bed4d8; font-size: 12px; }
.battle-panel .round-status { color: #f0c585; font-weight: bold; }
.battle-panel .duel-card { background-color: #20353e; border-radius: 6px; padding: 7px 10px; }
.battle-panel .first-player { border-left: 3px solid #ff8f88; }
.battle-panel .second-player { border-left: 3px solid #69dce8; }
.battle-panel .duel-name, .battle-panel .duel-score { font-size: 15px; font-weight: bold; }
.battle-panel .first-player .duel-name { color: #ffa39b; }
.battle-panel .second-player .duel-name { color: #85e6ee; }
.battle-panel .first-player .ammo-gauge block.filled { background-color: #ff8f88; border-color: #ff8f88; }
.battle-panel .second-player .ammo-gauge block.filled { background-color: #69dce8; border-color: #69dce8; }
.practice-card { border-top: 3px solid #e9b56d; padding-top: 8px; }
.practice-progress { color: #f0c585; font-size: 12px; font-weight: bold; }
.practice-title { color: #f5faf8; font-size: 22px; font-weight: bold; }
.practice-hint { color: #d0e1df; font-size: 14px; }
.practice-hits { color: #95ead5; font-size: 14px; font-weight: bold; }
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
            localDuel(ctl->getLocalDuelStatus().has_value()),
            gameArea(ctl, localDuel),
            panel(Gtk::ORIENTATION_VERTICAL, 12),
            practicePanel(Gtk::ORIENTATION_VERTICAL, 6),
            scoreboardTitle(localDuel ? "同屏对战" : "比分"),
            scoreboard(Gtk::ORIENTATION_VERTICAL, 5),
            ammoPanel(Gtk::ORIENTATION_VERTICAL, 5),
            pauseBtn("暂停（Esc）"),
            pauseCard(Gtk::ORIENTATION_VERTICAL, 12),
            pauseTitle("已暂停"),
            resumeBtn("继续游戏"),
            quitBtn("退出")
    {
        addBattleStyles(get_screen());
        gameArea.set_size_request(GAME_VIEW_WIDTH, GAME_VIEW_HEIGHT);
        battleArea.add(gameArea);
        scoreNotice.set_halign(Gtk::ALIGN_CENTER);
        scoreNotice.set_valign(Gtk::ALIGN_START);
        scoreNotice.set_margin_top(16);
        scoreNotice.set_transition_type(Gtk::REVEALER_TRANSITION_TYPE_CROSSFADE);
        scoreNotice.set_transition_duration(140);
        scoreNoticeLabel.set_ellipsize(Pango::ELLIPSIZE_END);
        scoreNoticeLabel.set_max_width_chars(32);
        scoreNoticeLabel.get_style_context()->add_class("score-notice");
        scoreNotice.add(scoreNoticeLabel);
        battleArea.add_overlay(scoreNotice);
        battleArea.set_overlay_pass_through(scoreNotice, true);
        pack_start(battleArea, Gtk::PACK_SHRINK);

        panel.set_size_request(GAME_PANEL_WIDTH, GAME_VIEW_HEIGHT);
        panel.get_style_context()->add_class("battle-panel");
        scoreboardTitle.set_xalign(0.0);
        scoreboardTitle.get_style_context()->add_class("scoreboard-title");
        if(ctl->getPracticeStage())
        {
            practicePanel.get_style_context()->add_class("practice-card");
            practiceProgress.get_style_context()->add_class("practice-progress");
            practiceTitle.get_style_context()->add_class("practice-title");
            practiceHint.get_style_context()->add_class("practice-hint");
            practiceHits.get_style_context()->add_class("practice-hits");
            practiceHint.set_line_wrap(true);
            practiceHint.set_max_width_chars(14);
            practiceHits.set_margin_top(3);
            for(auto* label : {&practiceProgress, &practiceTitle, &practiceHint, &practiceHits})
            {
                label->set_xalign(0.0);
                practicePanel.pack_start(*label, Gtk::PACK_SHRINK);
            }
            panel.pack_start(practicePanel, Gtk::PACK_EXPAND_WIDGET);
        }
        else
        {
            panel.pack_start(scoreboardTitle, Gtk::PACK_SHRINK);
            panel.pack_start(scoreboard, Gtk::PACK_EXPAND_WIDGET);
            if(localDuel)
            {
                scoreboard.set_spacing(8);
                for(std::size_t i = 0; i < duelCards.size(); ++i)
                {
                    duelCards[i] = std::make_unique<DuelPlayerCard>(i + 1);
                    scoreboard.pack_start(*duelCards[i], Gtk::PACK_SHRINK);
                }
            }
        }

        ammoPanel.set_no_show_all(true);
        ammoLabel.set_xalign(0.0);
        ammoLabel.get_style_context()->add_class("ammo-label");
        ammoGauge.set_max_value(Tank::MaxAmmo);
        ammoGauge.set_mode(Gtk::LEVEL_BAR_MODE_DISCRETE);
        ammoGauge.get_style_context()->add_class("ammo-gauge");
        ammoPanel.pack_start(ammoLabel, Gtk::PACK_SHRINK);
        ammoPanel.pack_start(ammoGauge, Gtk::PACK_SHRINK);
        ammoPanel.show_all_children();
        if(!localDuel)
            panel.pack_start(ammoPanel, Gtk::PACK_SHRINK);

        controlsHint.set_text(drivingHint);
        controlsHint.set_xalign(0.0);
        controlsHint.get_style_context()->add_class("controls-hint");
        if(!localDuel)
            panel.pack_start(controlsHint, Gtk::PACK_SHRINK);

        quitBtn.set_can_focus(false);
        quitBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameView::onQuit));
        panel.pack_start(quitBtn, Gtk::PACK_SHRINK);
        if(canPause())
        {
            pauseBtn.set_can_focus(false);
            pauseBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameView::togglePause));
            panel.pack_start(pauseBtn, Gtk::PACK_SHRINK);

            pauseCard.set_halign(Gtk::ALIGN_CENTER);
            pauseCard.set_valign(Gtk::ALIGN_CENTER);
            pauseCard.set_no_show_all(true);
            pauseCard.get_style_context()->add_class("pause-card");
            pauseTitle.get_style_context()->add_class("pause-title");
            pauseCard.pack_start(pauseTitle, Gtk::PACK_SHRINK);
            pauseCard.pack_start(resumeBtn, Gtk::PACK_SHRINK);
            resumeBtn.signal_clicked().connect(sigc::mem_fun(*this, &GameView::togglePause));
            pauseCard.show_all_children();
            battleArea.add_overlay(pauseCard);
        }
        pack_start(panel, Gtk::PACK_EXPAND_WIDGET);

        updateScoreboard();
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &GameView::updateScoreboard), 100);
        show_all_children();
    }

    bool GameView::updateScoreboard()
    {
        if(localDuel)
        {
            if(const auto status = ctl->getLocalDuelStatus())
                updateDuel(*status);
            return true;
        }
        auto players = ctl->getPlaysInfo();
        if(const auto stage = ctl->getPracticeStage())
        {
            updatePractice(*stage, players);
            updateAmmo();
            return true;
        }
        const PlayerInfo* scorer = nullptr;
        uint32_t gainedPoints = 0;
        for(const auto& player: players)
        {
            const auto previous = std::find_if(previousPlayers.begin(), previousPlayers.end(),
                [&player](const PlayerInfo& other) { return other.nickname_ == player.nickname_; });
            if(previous != previousPlayers.end() && player.score_ > previous->score_ &&
               (!scorer || player.isLocalPlayer_))
            {
                scorer = &player;
                gainedPoints = player.score_ - previous->score_;
            }
        }
        if(scorer)
            showScoreNotice(*scorer, gainedPoints);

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
        previousPlayers = std::move(players);
        updateAmmo();
        updateControlsHint();
        return true;
    }

    void GameView::updateDuel(const LocalDuelStatus& status)
    {
        using Result = LocalDuelStatus::Result;
        for(std::size_t i = 0; i < duelCards.size(); ++i)
            duelCards[i]->update(status.scores[i], status.ammo[i]);
        if(status.result == duelResult)
            return;
        duelResult = status.result;
        scoreNotice.set_reveal_child(duelResult != Result::Playing);
        switch(duelResult)
        {
            case Result::Playing: break;
            case Result::PlayerOneWins: scoreNoticeLabel.set_text("玩家 1 赢得本回合"); break;
            case Result::PlayerTwoWins: scoreNoticeLabel.set_text("玩家 2 赢得本回合"); break;
            case Result::Draw: scoreNoticeLabel.set_text("本回合平局"); break;
        }
    }

    void GameView::updateControlsHint()
    {
        const auto round = ctl->getOnlineRoundStatus();
        std::string hint = drivingHint;
        if(round)
        {
            if(round->remainingTanks == 0)
                hint = "本回合平局\n等待下一回合";
            else if(round->remainingTanks == 1)
                hint = round->localAlive ? "你赢得本回合\n等待下一回合" : "本回合结束\n等待下一回合";
            else if(!round->localAlive)
                hint = "本回合观战\n场上剩余 " + std::to_string(round->remainingTanks) +
                       " 辆坦克\n下一回合重新出战";
        }
        if(controlsHint.get_text() == hint)
            return;
        controlsHint.set_text(hint);
        if(hint == drivingHint)
            controlsHint.get_style_context()->remove_class("round-status");
        else
            controlsHint.get_style_context()->add_class("round-status");
    }

    void GameView::updatePractice(PracticeStage stage, const std::vector<PlayerInfo>& players)
    {
        if(displayedStage != stage)
        {
            switch(stage)
            {
                case PracticeStage::Direct:
                    practiceProgress.set_text("射击练习   1 / 2");
                    practiceTitle.set_text("直线射击");
                    practiceHint.set_text("炮口已对准靶心。按空格键开火。");
                    break;
                case PracticeStage::Ricochet:
                    practiceProgress.set_text("射击练习   2 / 2");
                    practiceTitle.set_text("借墙反弹");
                    practiceHint.set_text("轻按 ← 或 A 转向金色折点，按空格键反弹击靶。");
                    break;
                case PracticeStage::Free:
                    practiceProgress.set_text("射击练习   已通关");
                    practiceTitle.set_text("自由练习");
                    practiceHint.set_text("在随机迷宫里寻找射角。每次命中都会换一张地图。");
                    break;
            }
            displayedStage = stage;
        }
        const auto player = std::find_if(players.begin(), players.end(),
            [](const PlayerInfo& info) {return info.isLocalPlayer_;});
        if(player == players.end())
            return;
        const auto hits = "命中 " + std::to_string(player->score_);
        if(practiceHits.get_text() != hits)
        {
            if(player->score_ > 0)
                showNotice("命中练习靶  +1", true, 950);
            practiceHits.set_text(hits);
        }
    }

    void GameView::updateAmmo()
    {
        const auto ammo = ctl->getLocalAmmo();
        if(displayedStage)
        {
            if(practiceTankWasAlive && !ammo)
                showNotice("击中自己 · 再试一次", false, 950);
            practiceTankWasAlive = ammo.has_value();
        }
        ammoPanel.set_visible(ammo.has_value());
        if(!ammo)
            return;

        ammoGauge.set_value(*ammo);
        auto text = "弹药 " + std::to_string(*ammo) + " / " + std::to_string(Tank::MaxAmmo);
        if(*ammo == 0)
            text += " · 等待回收";
        if(ammoLabel.get_text() != text)
            ammoLabel.set_text(text);
    }

    void GameView::showScoreNotice(const PlayerInfo& player, uint32_t points)
    {
        const auto name = player.isLocalPlayer_ ? "你" : player.nickname_;
        showNotice(name + "得分  +" + std::to_string(points), player.isLocalPlayer_, 1900);
    }

    void GameView::showNotice(const std::string& text, bool ownScore, unsigned int duration)
    {
        auto style = scoreNoticeLabel.get_style_context();
        if(ownScore)
            style->add_class("own-score");
        else
            style->remove_class("own-score");
        scoreNoticeLabel.set_text(text);
        scoreNotice.set_reveal_child(true);
        scoreNoticeTimeout.disconnect();
        scoreNoticeTimeout =
            Glib::signal_timeout().connect(sigc::mem_fun(*this, &GameView::hideScoreNotice), duration);
    }

    bool GameView::hideScoreNotice()
    {
        scoreNotice.set_reveal_child(false);
        return false;
    }

    sigc::signal<void> GameView::signal_quit_game() {return quit_s;}

    void GameView::togglePause()
    {
        if(!canPause())
            return;
        paused = !paused;
        ctl->setPaused(paused);
        gameArea.setPaused(paused);
        pauseCard.set_visible(paused);
        pauseBtn.set_label(paused ? "继续（Esc）" : "暂停（Esc）");
        if(paused)
            resumeBtn.grab_focus();
        else
            resumed_s.emit();
    }

    void GameView::onQuit()
    {
        ctl->quitGame();
        quit_s.emit();
    }
}
