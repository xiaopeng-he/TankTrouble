//
// Created by zr on 23-3-3.
//

#ifndef TANK_TROUBLE_GAME_VIEW_H
#define TANK_TROUBLE_GAME_VIEW_H
#include <gtkmm.h>
#include "view/component/GameArea.h"
#include "view/component/PlayerInfoItem.h"
#include "view/component/DuelPlayerCard.h"

namespace TankTrouble
{
    class GameView : public Gtk::Box
    {
    public:
        explicit GameView(Controller* ctl);
        sigc::signal<void> signal_quit_game();
        sigc::signal<void> signal_resumed() {return resumed_s;}
        bool canPause() const {return ctl->canPause();}
        bool isPaused() const {return paused;}
        bool isLocalDuel() const {return localDuel;}
        void togglePause();

    private:
        void onQuit();
        bool updateScoreboard();
        void updateDuel(const LocalDuelStatus& status);
        void updatePractice(PracticeStage stage, const std::vector<PlayerInfo>& players);
        void updateAmmo();
        void updateControlsHint();
        void showScoreNotice(const PlayerInfo& player, uint32_t points);
        void showNotice(const std::string& text, bool ownScore, unsigned int duration);
        bool hideScoreNotice();

        Controller* ctl;
        const bool localDuel;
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
        std::array<std::unique_ptr<DuelPlayerCard>, 2> duelCards;
        LocalDuelStatus::Result duelResult = LocalDuelStatus::Result::Playing;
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
        Gtk::Button quitBtn;
        sigc::signal<void> quit_s;
        sigc::signal<void> resumed_s;
    };
}

#endif //TANK_TROUBLE_GAME_VIEW_H
