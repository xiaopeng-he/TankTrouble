//
// Created by zr on 23-3-3.
//

#ifndef TANK_TROUBLE_GAME_VIEW_H
#define TANK_TROUBLE_GAME_VIEW_H
#include <gtkmm.h>
#include "view/component/GameArea.h"
#include "view/component/PlayerInfoItem.h"

namespace TankTrouble
{
    class GameView : public Gtk::Box
    {
    public:
        explicit GameView(Controller* ctl);
        sigc::signal<void> signal_quit_game();
        sigc::signal<void> signal_pause_changed();
        bool canPause() const {return ctl->canPause();}
        bool isPaused() const {return paused;}
        void togglePause();

    private:
        void onQuit();
        bool updateScoreboard();
        void updatePractice(PracticeStage stage, const std::vector<PlayerInfo>& players);
        void updateAmmo();
        void updateControlsHint();
        void showScoreNotice(const PlayerInfo& player, uint32_t points);
        void showNotice(const std::string& text, bool ownScore, unsigned int duration);
        bool hideScoreNotice();

        Controller* ctl;
        Gtk::Overlay battleArea;
        GameArea gameArea;
        Gtk::Revealer scoreNotice;
        Gtk::Label scoreNoticeLabel;
        sigc::connection scoreNoticeTimeout;
        Gtk::Box panel;
        Gtk::Box practicePanel;
        Gtk::Label practiceProgress;
        Gtk::Label practiceTitle;
        Gtk::Label practiceHint;
        Gtk::Label practiceHits;
        std::optional<PracticeStage> displayedStage;
        bool practiceTankWasAlive = false;
        Gtk::Label scoreboardTitle;
        Gtk::Box scoreboard;
        std::vector<std::unique_ptr<PlayerInfoItem>> playerInfoItems;
        std::vector<PlayerInfo> previousPlayers;
        Gtk::Box ammoPanel;
        Gtk::Label ammoLabel;
        Gtk::LevelBar ammoGauge;
        Gtk::Label controlsHint;
        Gtk::Button pauseBtn;
        Gtk::Box pauseCard;
        Gtk::Label pauseTitle;
        Gtk::Button resumeBtn;
        bool paused = false;
        sigc::signal<void> pauseChanged;
        Gtk::Button quitBtn;
        sigc::signal<void> quit_s;
    };
}

#endif //TANK_TROUBLE_GAME_VIEW_H
