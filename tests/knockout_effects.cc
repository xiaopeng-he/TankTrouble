#include "view/component/KnockoutEffects.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
    using namespace TankTrouble;
    using namespace std::chrono_literals;
    using Positions = KnockoutEffects::TankPositions;

    void expect(bool condition, const char* message)
    {
        if(!condition)
            throw std::runtime_error(message);
    }

    void expectMark(const std::vector<KnockoutMark>& marks, int id, const util::Vec& center, double progress)
    {
        const auto found = std::find_if(marks.begin(), marks.end(), [id](const KnockoutMark& mark) {
            return mark.tankId == id;
        });
        expect(found != marks.end() && found->center == center &&
               std::abs(found->progress - progress) < 1e-8, "wrong knockout position or timing");
    }

    void simultaneousAndStaggeredHits()
    {
        const KnockoutEffects::Clock::time_point start{};
        const auto a = util::Vec(150, 30), b = util::Vec(270, 210), c = util::Vec(90, 330);
        KnockoutEffects effects;
        expect(effects.update({}, start).empty(), "empty initial frame created an effect");
        Positions tanks{{1, a}, {2, b}, {3, c}};
        expect(effects.update(tanks, start + 10ms).empty(), "first roster created an effect");
        tanks.at(1) = util::Vec(154, 31);
        const auto lastA = tanks.at(1);
        expect(effects.update(tanks, start + 20ms).empty(), "ordinary movement created an effect");
        tanks.erase(1);
        tanks.erase(3);
        auto marks = effects.update(tanks, start + 30ms);
        expect(marks.size() == 2, "expected a mark for each simultaneous knockout");
        expectMark(marks, 1, lastA, 0);
        expectMark(marks, 3, c, 0);
        marks = effects.update({}, start + 230ms);
        expect(marks.size() == 3, "later loss suppressed an existing effect");
        expectMark(marks, 1, lastA, 0.5);
        expectMark(marks, 3, c, 0.5);
        expectMark(marks, 2, b, 0);
        marks = effects.update({{3, c}}, start + 250ms);
        expect(marks.size() == 3, "a stale tank cleared other knockout marks");
        expectMark(marks, 1, lastA, 0.55);
        marks = effects.update({}, start + 430ms);
        expect(marks.size() == 1, "repeated frame replayed an expired effect");
        expectMark(marks, 2, b, 0.5);
        expect(effects.update({}, start + 630ms).empty(), "last effect outlived its duration");
    }

    void pauseAndResume()
    {
        const KnockoutEffects::Clock::time_point start{};
        const auto point = util::Vec(250, 125);
        KnockoutEffects effects;
        effects.update({{2, point}}, start);
        effects.update({}, start + 100ms);
        expectMark(effects.update({}, start + 200ms, true), 2, point, 0.25);
        expectMark(effects.update({}, start + 5s, true), 2, point, 0.25);
        expectMark(effects.update({}, start + 10s), 2, point, 0.25);
        expectMark(effects.update({}, start + 10100ms), 2, point, 0.5);
        expect(effects.update({}, start + 10300ms).empty(), "resume failed to finish the animation");
    }

    void respawnAndSceneChange()
    {
        const KnockoutEffects::Clock::time_point start{};
        const auto point = util::Vec(75, 85);
        const Positions full{{1, point}, {2, util::Vec(220, 120)}};
        const Positions survivor{{1, point}};
        KnockoutEffects effects;
        effects.update(full, start);
        expect(effects.update(survivor, start + 10ms).size() == 1, "missing first death");
        auto marks = effects.update(full, start + 20ms);
        expect(marks.size() == 1, "an old roster hid an active effect");
        expectMark(marks, 2, full.at(2), 0.025);
        marks = effects.update(survivor, start + 30ms);
        expect(marks.size() == 1, "duplicate loss generated another effect");
        expectMark(marks, 2, full.at(2), 0.05);
        expect(effects.update(full, start + 500ms).empty(), "an old roster prolonged an effect");
        expect(effects.update(survivor, start + 510ms).empty(), "duplicate loss replayed an expired effect");
        effects.reset();
        expect(effects.update(full, start + 520ms).empty(), "new round inherited effects");
        expect(effects.update(survivor, start + 530ms).size() == 1, "respawned tank could not generate a new effect");
        effects.reset();
        expect(effects.update({}, start + 540ms).empty(), "empty frame of a new map looked like a death");
        expect(effects.update({{4, point}}, start + 550ms).empty(), "new session inherited effects");
    }
}

int main()
{
    try
    {
        simultaneousAndStaggeredHits();
        pauseAndResume();
        respawnAndSceneChange();
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
