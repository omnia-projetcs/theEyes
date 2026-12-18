#pragma once

#include "QuestRenderer.h"
#include "QuestTimeline.h"

// Poses depend only on elapsed time. The board may skip frames, and the HTML
// player can seek backwards through an impact or the middle of a stride.
namespace QuestMotion {
using namespace QuestRenderer;
using namespace QuestTimeline;

inline float hold(int t, int start, int rise, int release, int fall) {
    return ease(t-start,rise)-ease(t-release,fall);
}

inline float arc(int t, int start, int duration) {
    const float p=sat(float(t-start)/duration);
    return 4*p*(1-p);
}

// The planted foot moves back by exactly the distance covered by the pelvis.
// The other foot passes it with a raised heel, then plants for the next step.
struct Step {
    float x, lift, toe;
    Step(float distance, int leg) {
        constexpr float cycle=1.36f;
        const float u=distance/cycle+(leg>0 ? .25f : .75f);
        const float t=u-std::floor(u);
        const float swing=sat(t*2-1);
        x=cycle*(.25f-t+smooth(swing));
        lift=1.13f*swing*(1-swing);
        toe=lift*(1.9f*swing-1.6f);
    }
};

struct Sword {
    enum Style { Cleave, Sweep, Rising, Dive };
    Style style;
    int age;
    float wind, swing, follow, advance, height, land, twist;

    explicit Sword(const Fight &f) {
        const bool boss=f.stage==Abyss;
        const int strike=f.t-f.age[Slash];
        age=f.age[Slash];
        style=boss ? (strike<6000 ? Dive : strike<11000 ? Rising : Sweep)
                   : f.stage==Citadel ? Rising : f.stage==Crystal || strike>6000 ? Sweep : Cleave;
        if (boss && f.t>finale-1550) {
            age=f.t-finale;
            style=Dive;
        }
        // Hold the contact pose briefly so one LCD frame always catches it.
        wind=hold(age,-735,355,-304,278);
        swing=hold(age,-280,266,77,317);
        follow=hold(age,58,214,278,382);
        advance=hold(age,-446,416,239,475);
        const float jump=style==Dive ? 1.24f : style==Cleave ? .51f : style==Rising ? .36f : .11f;
        height=jump*arc(age,-403,696);
        land=bump(age-340,129);
        twist=(style==Sweep ? 1.f : .53f)*(wind-.33f*swing-1.08f*follow);
    }
    V direction(float ready, float contact) const {
        const bool horizontal=style==Sweep, rise=style==Rising;
        const float prep=horizontal ? .24f : rise ? -1.26f : 2.45f;
        const float finish=horizontal ? .12f : rise ? 1.76f : -1.07f;
        const float angle=ready+(prep-ready)*wind+(contact-ready)*swing+(finish-ready)*follow;
        const float yaw=(horizontal ? 1.69f : .32f)*(wind-follow);
        return {std::cos(angle)*std::cos(yaw),std::sin(angle),std::cos(angle)*std::sin(yaw)};
    }
};

struct Bow {
    static constexpr int flight=390;
    float fetch, aim, pull, release, string, arm, nock;
    Bow(int age, float charge, int finaleAge) {
        const int t=charge>0 ? finaleAge+268 : age+flight;
        fetch=bump(t+757,247);
        aim=hold(t,-924,476,70,497);
        pull=hold(t,-546,395,0,85);
        release=bump(t-112,177);
        arm=hold(t,-540,415,193,338);
        const float vibration=t>0 && t<328 ? .126f*std::sin(t*.051f)*(1-ease(t,328)) : 0;
        string=.179f+pull*.52f+vibration;
        nock=hold(t,-735,178,0,42);
    }
};

struct Spellcast {
    static constexpr int flight=520;
    float gather, propel, recover, hover;
    explicit Spellcast(int age) {
        const int t=age+flight;
        gather=hold(t,-773,487,-211,210);
        propel=hold(t,-218,218,49,430);
        recover=bump(t-381,311);
        hover=arc(t,-526,956);
    }
};

inline float stagger(int age) {
    return hold(age,0,125,155,375)-.16f*bump(age-563,153);
}
}

