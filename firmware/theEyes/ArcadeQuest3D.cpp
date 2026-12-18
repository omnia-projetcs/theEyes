#include "ArcadeQuest3D.h"
#include "QuestMotion.h"

namespace {
using namespace QuestMotion;
constexpr Color black = 0x100C20, plate = 0x383B58, steel = 0x8B99B9, silver = 0xE2E9FF;
constexpr Color gold = 0xFFA935, red = 0xF32C47, violet = 0x983BE8, leaf = 0x119568;
constexpr Color ice = 0x54EDFF, lime = 0x74FF98, flame = 0xFF552C, sun = 0xFFF9BD;
constexpr Color energy[] = {lime,ice,gold,flame,flame,sun};

struct Realm { Color sky, mist, peak, road, trim; };
constexpr Realm realms[] = {
    {0x151840,0xF99378,0x4C4168,0x484966,0xFFB559},
    {0x210F38,0xF25B46,0x632341,0x563C51,0xFE9E4A},
    {0x090D39,0x36BFCF,0x284778,0x233555,0x36EFFE},
    {0x16102D,0xC56CBA,0x4F3064,0x443451,0xFF7FA5},
    {0x17091E,0xFF5836,0x72173A,0x382036,0xFF5931}
};

struct Shot {
    V focus;
    float yaw, elevation, distance;
};

Shot move(Shot a, Shot b, float u) {
    return {between(a.focus,b.focus,u), a.yaw+(b.yaw-a.yaw)*u,
            a.elevation+(b.elevation-a.elevation)*u, a.distance+(b.distance-a.distance)*u};
}

// The shot changes on the preparation or release of a move, never on a frame
// counter. The party travels along X, with the archer on the near flank.
[[gnu::noinline]] Shot camera(const Fight &f) {
    const int t = f.t;
    const V centre{0,1,0}, knight{-.65f,1.18f,0}, lord{1.7f,2.52f,0};
    if (f.stage == Meadow) {
        if (t < 1860) return move({{-3.4f,1.18f,.15f},1.26f,.14f,4.2f},
                                 {{-1.6f,1.18f,.42f},.39f,.08f,5.6f}, ease(t,1860));
        if (t < 3630) return move({{.6f,.87f,.52f},-.95f,.48f,6.3f},
                                 {{1.32f,.74f,.51f},-.48f,.15f,5.2f}, ease(t-1860,1770));
        if (t < 5900) return move({centre,.78f,.24f,6.8f},{centre,-.43f,.04f,4.7f},ease(t-3630,2270));
        return move({centre,-.6f,.74f,8.7f},{{-.28f,1,0},.68f,.18f,8},ease(t-5900,3100));
    }
    if (f.stage == Ruins) {
        if (t < 2090) return move({{2.1f,1,0},-.98f,.15f,5.2f},{centre,-.48f,.03f,5.6f},ease(t,2090));
        if (t < 2900) return move({{-2.45f,1.34f,.18f},.33f,.08f,4},
                                 {{-2.37f,1.34f,.77f},.75f,.07f,3.55f},ease(t-2090,810));
        // Track the arrow downrange from just above the archer's shoulder.
        if (t < 3810) return move({{-1.6f,1.49f,1.31f},-1.08f,.18f,2.68f},
                                  {{2.32f,1,1.05f},-1.1f,.21f,3.3f},ease(t-2900,680));
        if (t < 5570) return move({centre,-.52f,1.14f,6.2f},{centre,.7f,.36f,5.8f},ease(t-3810,1760));
        return move({centre,2.64f,.38f,8.6f},{{-.34f,1,0},3.68f,.12f,7.2f},ease(t-5570,3430));
    }
    if (f.stage == Crystal) {
        if (t < 2070) return move({{-3.88f,1.64f,-.89f},1.76f,.075f,3.54f},
                                  {{-1.15f,1.19f,-.46f},3.57f,.23f,6.55f},ease(t-524,1546));
        if (t < 3850) return move({centre,-.12f,.32f,5.7f},{{1.65f,.73f,.48f},-.96f,.07f,5.5f},ease(t-2070,1780));
        if (t < 6030) return move({centre,-.5f,.6f,8.7f},{centre,.54f,1.21f,7.6f},ease(t-3850,2180));
        return move({centre,2.4f,.02f,7.1f},{{0,.95f,0},3.87f,.23f,6.25f},ease(t-6030,2970));
    }
    if (f.stage == Citadel) {
        if (t < 3150) return move({{2.9f,1.43f,.56f},-1.07f,-.08f,5.1f},
                                 {{.45f,1.22f,0},.43f,.11f,7},ease(t,3150));
        if (t < 5300) return move({{-.2f,1.12f,0},-.8f,.25f,7.3f},{{.4f,1.48f,0},-.14f,-.11f,4.7f},ease(t-3150,2150));
        return move({centre,3.52f,.81f,8.2f},{{-.28f,1.26f,0},2.39f,.15f,7},ease(t-5300,3700));
    }
    if (t < 2950) return move({{1.8f,4.05f,0},-1.12f,-.32f,6.1f},{lord,-.64f,-.25f,5.54f},ease(t,1800));
    if (t < 4850) return move({centre,-.8f,.22f,9.3f},{{.84f,1.86f,0},.39f,.15f,8},ease(t-2950,1900));
    if (t < 6160) return move({{.57f,1.86f,0},.2f,.34f,7.84f},{knight,.76f,.23f,5.82f},ease(t-4850,1310));
    if (t < 7920) return move({{-2,1.48f,-.58f},2.46f,.13f,4.3f},{{-1.43f,1.2f,0},3.47f,.22f,5.67f},ease(t-6160,1760));
    if (t < 10950) return move({{.42f,1.55f,0},3.84f,.15f,8.85f},{{0,1.4f,0},2.45f,.68f,8},ease(t-7920,3030));
    if (t < 13750) return move({centre,-.83f,1.15f,9},{{.73f,1.58f,0},.38f,-.07f,7.5f},ease(t-10950,2800));
    if (t < 15900) return move({lord,-1.23f,-.16f,4.62f},{{.31f,1.57f,0},-.35f,.2f,7.37f},ease(t-13750,2150));
    if (t < 18250) return move({{-1.77f,1.23f,0},.86f,.08f,4.9f},
                               {{-1.47f,1.22f,0},-.49f,.42f,6.7f},ease(t-15900,2350));
    if (t < 20900) return move({{-.08f,1.64f,0},-.55f,.34f,8.6f},
                               {{.15f,1.91f,0},.31f,.18f,10.15f},ease(t-18250,2650));
    return move({{-.96f,1.15f,0},.11f,.56f,9},{{.25f,1.19f,0},1.43f,-.07f,5.9f},ease(t-20900,3100));
}

[[gnu::noinline]] void sky(View &v, const Realm &r, bool eclipse) {
    const auto &cam = v.cam;
    const float horizon = cam.cy + cam.focal * cam.look.y / cam.vertical.y;
    for (int y = 0; y < v.h; ++y) {
        const float altitude = (horizon-y)/v.h;
        const int fade = int(256 * sat(1.98f*altitude));
        const auto color = mix(r.mist, altitude < 0 ? black : r.sky,
                               altitude < 0 ? int(256*sat(-altitude*1.35f)) : fade);
        std::fill_n(v.pixels+y*v.w,v.w,v.pixel(color));
    }
    for (int i = 1; i < 104; ++i) {
        const float a = i * 2.4f;
        v.spark(cam.eye + V{std::cos(a), .15f+i%19*.043f, std::sin(a)}*36, .061f, 0xFFE0CF);
    }
    const V light = unit(V{-.28f,.22f,-1});
    const auto disc = v.project(cam.eye+light*40);
    if (disc.q && disc.x > -v.h && disc.x < v.w+v.h) {
        const int radius = int(v.h*(eclipse ? .165f : .092f));
        for (int y = std::max(0,int(disc.y)-radius-1); y < std::min(v.h,int(disc.y)+radius+1); ++y) {
            const float dy = y-disc.y;
            const int dx = int(std::sqrt(std::max(0.f,radius*radius - dy*dy)));
            auto band = [&](int half, Color color) {
                const int start = std::max(0,int(disc.x)-half), end = std::min(v.w,int(disc.x)+half+1);
                if (start < end) std::fill(v.pixels+y*v.w+start,v.pixels+y*v.w+end,v.pixel(color));
            };
            band(dx,sun);
            if (eclipse && std::abs(dy) < radius*.86f)
                band(int(std::sqrt(.74f*radius*radius - dy*dy)),0x320F2F);
        }
    }
    // Parallax silhouettes on the horizon, independent of the near ruins.
    for (int layer = 0; layer < 2; ++layer) {
        for (int i = 0; i < 38; ++i) {
            const float a = (i + layer*.35f)*tau/38;
            const V dir{std::sin(a),0,std::cos(a)}, side{dir.z,0,-dir.x};
            if (dot(dir,cam.look) < .16f) continue;
            const V base = dir*(32.f-layer*10);
            const float high = (i*37+layer*7)%13*.41f+1;
            const V peak = base+up*high;
            const auto col = mix(r.peak,r.mist,layer ? 43 : 105);
            v.face(base-side*6-up*5,peak,base-up*5,col);
            v.face(base+side*6-up*5,peak,base-up*5,mix(col,r.sky,65));
        }
    }
}

// Scan the horizontal stone causeway in perspective. A row is at one depth
// for an unrolled camera, so only two fixed-point increments run per pixel.
void road(View &v, const Realm &r) {
    const auto &cam = v.cam;
    for (int y = 0; y < v.h; ++y) {
        const V screen = cam.look + cam.vertical*((cam.cy-y-.5f)/cam.focal);
        if (screen.y >= -.001f) continue;
        const float distance = -cam.eye.y/screen.y;
        if (distance > 32 || distance < .48f) continue;
        const int fog = int(200 * sat((distance-8)*.047f));
        const int bright = std::clamp(int(140+140*std::abs(screen.y)),130,256);
        const Color stone = mix(mix(black,r.road,bright),r.mist,fog);
        const uint16_t p[] = {v.pixel(stone),v.pixel(mix(stone,black,31)),v.pixel(mix(stone,silver,13)),
                              v.pixel(mix(stone,black,94)),v.pixel(mix(r.trim,stone,36+fog))};
        const V step = cam.horizontal*(distance/cam.focal);
        const V start = cam.eye + screen*distance + step*(.5f-cam.cx);
        int fx = int(start.x*262144), fz = int(start.z*262144);
        const int dx = int(std::lround(step.x*262144)), dz = int(std::lround(step.z*262144));
        const uint16_t depth = uint16_t(30000/distance);
        for (int u = 0; u < v.w; ++u,fx+=dx,fz+=dz) {
            const int x=fx >> 8, z=fz >> 8;
            const int i = y*v.w + u, edge = std::abs(z);
            if (edge > 3550 || depth < v.depth[i]) continue;
            const int tx = x + (z & 512);
            int k = ((tx >> 10) ^ (z >> 9)) & 1;
            if ((tx & 1023) < 21 || (z & 511) < 22) k = 3;
            else if ((z & 511) < 43) k = 2;
            if (edge > 2950) {
                const int diamond = std::abs((x & 1023)-512) + std::abs(edge-3250);
                if (edge < 3000 || (diamond > 155 && diamond < 200) || edge > 3500) k = 4;
                else k = 3;
            }
            v.pixels[i] = p[k];
            v.depth[i] = depth;
        }
    }
}

[[gnu::noinline]] void scenery(const View &v, const Realm &r, Stage stage, int ms) {
    for (int i = 0; i < 32; ++i) {
        const float a = i*tau/32;
        const V at{std::cos(a)*13,0,std::sin(a)*11};
        if (std::abs(at.z) < 3.8f || dot(at-v.cam.eye,v.cam.look) < 6) continue;
        const auto p = v.project(at);
        if (p.x < -v.h*.5f || p.x > v.w+v.h*.5f) continue;
        const float height = 1.1f + (i*37%13)*.38f;
        const V top = at + up*height;
        if (stage == Meadow) {
            v.bone(at-up*3,top,.29f,.07f,black,4);
            for (int n = 0; n < 3; ++n) {
                const V tip = top - up*(n*.98f);
                v.bone(tip-up*2.85f,tip,1.14f+n*.25f,0,0x214257,5);
            }
        } else if (stage == Crystal) {
            const V tip = top + right*(i%3-1.f);
            v.bone(at-up*2,tip,1.17f,.53f,0x2764B8,5);
            v.bone(tip,tip+(tip-at)*.37f,.54f,0,ice,5);
            v.line(at,tip,.037f,ice);
        } else {
            const bool broken = stage == Ruins && i%4;
            const auto body = mix(r.peak,black,130);
            v.bone(at-up*4,top,.83f,.7f,body,6);
            v.bone(top-up*.39f,top,.75f,.91f,r.peak,6);
            if (!broken) v.bone(top,top+up*2.1f,.91f,0,black,6);
            const auto near = top - unit(at)*.76f;
            for (int j = 0; j < 3; ++j) {
                const auto light = near-up*(.8f+j*.97f);
                v.line(light,light-up*.46f,.075f,r.trim);
            }
        }
    }
    for (int d : {-1,1}) for (int i = -4; i <= 4; ++i) {
        const V foot{i*2.45f,0,d*3.43f};
        if (dot(foot-v.cam.eye,v.cam.look) < 3.9f) continue;
        const auto base = foot + up*.36f;
        v.bone(foot-up*.4f,base,.25f,.2f,plate,4);
        v.bone(base,base+up*.16f,.16f,.27f,gold,6);
        for (int j = 0; j < 3; ++j) {
            const float heat = ms*.009f + i*4+j*2;
            const auto tip = base + V{.09f*std::sin(heat),.62f-j*.11f+.11f*std::cos(heat),.1f*std::cos(heat)};
            v.bone(base+up*.14f,tip,.18f-.035f*j,0,j==0 ? r.trim : sun,4,true);
        }
    }
}

void shadow(const View &v, V feet, float r) {
    const V at{feet.x-.04f,.012f,feet.z};
    V a = at+right*r;
    for (int i = 1; i <= 10; ++i) {
        const float t = i*tau/10;
        const V b = at + V{std::cos(t)*r,0,std::sin(t)*r*.61f};
        v.face(at,a,b,0x171326);
        a = b;
    }
}

V joint(V start, V end, V bend, float length) {
    const V d = end-start, axis = unit(d);
    const V normal = unit(bend-axis*dot(bend,axis));
    return (start+end)*.5f + normal*std::sqrt(std::max(.001f,length*length-dot(d,d)*.25f));
}

void legs(const View &v, const Rig &rig, V hip, float travel, float run, float stance, Color greave, float jump=0) {
    const float s = rig.scale;
    for (int d : {-1,1}) {
        const Step gait(travel,d);
        const float tuck=jump*(d>0 ? .335f : .087f);
        const auto foot=rig(d*(stance*(1-run)+.243f*jump)+run*gait.x,
                            .105f+run*gait.lift+tuck,d*.167f);
        const auto root = hip + rig.side*(d*.127f*s);
        const auto knee = joint(root,foot,rig.forward + rig.side*(d*.18f),.444f*s);
        v.bone(root,knee,.163f*s,.119f*s,plate);
        v.bone(knee,foot,.137f*s,.078f*s,greave);
        v.bone(knee,between(knee,foot,.19f),.15f*s,.14f*s,steel);
        v.bone(foot,foot + (rig.forward*.218f+up*(.18f*run*gait.toe-.071f*jump))*s,.113f*s,.082f*s,black);
        v.gem(knee+rig.forward*(.093f*s),.066f*s,.135f*s,.095f*s,greave);
        const auto side=rig.side*(d*s);
        const auto shin=knee+side*.151f, ankle=foot+side*.084f;
        v.face(shin-rig.forward*(s*.091f),shin+rig.forward*(s*.097f),ankle,steel);
        v.line(shin,ankle,.012f,greave==plate ? silver : gold);
        v.line(ankle,ankle+rig.forward*(s*.181f),.024f,steel);
    }
}

void arm(const View &v, V shoulder, V elbow, V fist, float scale, Color armor, Color gloves) {
    v.bone(shoulder,elbow,.116f*scale,.087f*scale,armor);
    v.bone(elbow,fist,.108f*scale,.075f*scale,armor);
    v.bone(between(elbow,fist,.68f),between(elbow,fist,.84f),.105f*scale,.098f*scale,gold);
    v.gem(fist,.103f*scale,.105f*scale,.091f*scale,gloves);
    const V edge=unit(cross(fist-elbow,v.cam.look))*(.103f*scale);
    v.line(elbow+edge,between(elbow,fist,.69f)+edge*.94f,.017f*scale,steel);
    v.line(between(elbow,fist,.21f)+edge,between(elbow,fist,.14f)-edge,.021f*scale,gloves);
}

void cloak(const View &v, const Rig &r, V shoulder, int ms, float speed, Color cloth) {
    // Separate folds trail the shoulders. The anchor row stays on the collar.
    const auto point = [&](int row, int fold) {
        const float t = row*.25f;
        const float angle = ms*.0063f - t*3.2f + fold*.77f;
        const float lift = (.49f*speed + .085f*std::cos(angle))*t*t;
        const float width = .093f + t*.126f;
        return shoulder + (r.forward*(-.164f-t*(.44f+speed*.61f) - .058f*(fold&1) +
                t*.11f*std::sin(angle)) + r.side*(fold*width + .105f*std::sin(angle)*t)
                + up*(-1.30f*t + lift + (row==4 ? .123f*(fold&1) : 0)))*r.scale;
    };
    for (int i = 0; i < 4; ++i) {
        V a = point(i,-3), b = point(i+1,-3);
        for (int j = -2; j <= 3; ++j) {
            const V c = point(i,j), d = point(i+1,j);
            v.quad(a,b,d,c,mix(cloth,black, (j&1 ? 84 : 7)+i*17));
            if (i==3) v.line(b,d,.013f,gold);
            if ((j==0 || j==1) && i<3) {
                const auto back=r.forward*(-.014f);
                const V spine=(j==0 ? c : a)+back, corner=(j==0 ? a : c)+back;
                const V low=(j==0 ? d : b)+back;
                const Color thread=cloth==leaf ? lime : gold;
                v.face(corner,between(corner,spine,.22f),low,thread);
                if (i==1) v.line(spine,between(low,corner,.64f),.014f,thread);
            }
            if (j == 3 || j == -2) v.line(j==3 ? c : a,j==3 ? d : b,.009f,gold);
            a=c; b=d;
        }
    }
}

// Golden edges and dark recesses stay distinct even on the small LCD.
constexpr Color brass=0xBC6928, gilding=0xFFD476, ivory=0xFFF2CD, velvet=0x341746;

// Keep the larger mesh routines out of the parent stack frame. On the ESP32,
// inlining the party and the demon together can exhaust the 8 KiB loop stack.
// Faceted visor, eye slits and segmented horsehair crest.
[[gnu::noinline]] void helm(const View &v, const Rig &r, V center, int ms) {
    auto p = [&](float x,float y,float z) { return center+r.forward*x+up*y+r.side*z; };
    v.bone(center-up*.214f,center+up*.115f,.162f,.225f,plate,8);
    v.bone(center+up*.114f,center+up*.23f,.227f,.098f,steel,8);
    v.bone(center+up*.217f,center+up*.298f,.10f,.076f,gold);
    for (int d : {-1,1}) {
        const V ridge=p(.307f,-.044f,0), edge=p(.092f,.032f,d*.199f);
        v.quad(ridge,edge,p(.086f,.11f,d*.191f),p(.252f,.098f,0),d>0 ? steel : 0x5B7396);
        v.quad(ridge,p(.27f,-.108f,0),p(.077f,-.04f,d*.188f),edge,black);
        v.quad(p(.27f,-.11f,0),p(.17f,-.25f,0),p(.08f,-.184f,d*.139f),
               p(.08f,-.04f,d*.193f),d>0 ? 0x596385 : plate);
        v.line(ridge,edge,.015f,0xF9D280);
        v.line(p(.302f,-.065f,d*.016f),p(.171f,-.019f,d*.169f),.019f,0xFF4814);
        v.line(p(.305f,-.06f,d*.028f),p(.234f,-.04f,d*.114f),.008f,sun);
        // Brass visor vents, cheek plates and a swept pair of silver wings.
        for (int j=0;j<4;++j) {
            const float y=-.119f-.013f*j;
            v.line(p(.267f-j*.047f,y+.043f,d*(.033f+j*.047f)),
                   p(.221f-j*.041f,y-.027f,d*(.034f+j*.044f)),.011f,black);
        }
        v.line(p(.189f,-.243f,0),p(.066f,-.17f,d*.175f),.014f,gilding);
        v.line(p(.283f,.101f,0),p(.072f,.123f,d*.214f),.019f,brass);
        v.face(p(.174f,.145f,d*.154f),p(.093f,.076f,d*.229f),p(-.16f,.127f,d*.21f),steel);
        for (int j=0;j<3;++j) {
            const V root=p(.06f,.074f-j*.038f,d*.217f);
            const V tip=p(-.184f-.074f*j,.427f-.114f*j,d*(.346f+j*.03f));
            v.face(root,tip,root-r.forward*.16f,silver);
            v.face(root,tip,root-up*.108f,steel);
            v.line(root,tip,.014f,gilding);
        }
        v.gem(p(.026f,.014f,d*.232f),.07f,.076f,.036f,gold);
        v.gem(p(.026f,.014f,d*.261f),.04f,.039f,.022f,red,true);
    }
    v.line(p(.18f,-.24f,0),p(.31f,-.042f,0),.014f,gold);
    v.line(p(.31f,-.042f,0),p(.17f,.173f,0),.021f,gilding);
    v.gem(p(.242f,.101f,0),.052f,.093f,.072f,red,true);
    V a = center + up*.29f;
    for (int i=1;i<=6;++i) {
        const float t = i/6.f;
        const V b = p(-.79f*t,.282f+.184f*std::sin(t*3.85f)-.166f*t+
                        t*.08f*std::sin(ms*.012f-5*t),.091f*t*std::cos(ms*.007f-t));
        v.bone(a,b,.12f*(1.f-t*.64f),i==6 ? 0 : .10f,red,5);
        v.line(a+up*.087f,b+up*(.093f-.055f*t),.013f,0xFF7156);
        a=b;
    }
}

[[gnu::noinline]] void portrait(const View &v, const Rig &r, V center, bool wizard, int t) {
    auto p = [&](float x,float y,float z) { return center+r.forward*x+up*y+r.side*z; };
    const Color skin=wizard ? 0xD88D59 : 0xF6AF78, jaw=wizard ? 0x814135 : 0xBA6657;
    const Color hair=wizard ? 0xDBDFFF : 0xD2F3F4, shadow=wizard ? 0x7F7DA5 : 0x518C9C;
    const V chin=p(.179f,-.236f,0), brow=p(.243f,.10f,0), bridge=p(.231f,.013f,0);
    const V nose=p(wizard ? .332f : .289f,-.082f,0);
    v.gem(p(-.061f,.028f,0),.224f,.283f,.244f,shadow);
    for (int d : {-1,1}) {
        auto q=[&](float x,float y,float z){return p(x,y,d*z);};
        const auto temple=q(.093f,.123f,.196f), cheek=q(.145f,-.07f,.168f);
        const auto angle=q(.074f,-.177f,.112f), lip=q(.223f,-.143f,.053f);
        v.quad(brow,temple,cheek,bridge,skin);
        v.quad(bridge,cheek,lip,p(.239f,-.141f,0),d>0 ? 0xF8BA82 : skin);
        v.quad(angle,chin,lip,cheek,jaw);
        v.face(chin,lip,p(.239f,-.141f,0),skin);
        v.face(bridge,nose,q(.23f,-.095f,.04f),d>0 ? ivory : jaw);
        v.face(nose,q(.23f,-.095f,.04f),p(.248f,-.107f,0),jaw);
        v.face(p(.247f,-.136f,0),lip,p(.238f,-.153f,0),0x782E3A);
        // Recessed eyes, outer lash, iris and a tapered brow on each side.
        const V inner=q(.232f,-.009f,.034f), outer=q(.164f,.027f,.152f);
        const V upper=q(.206f,.029f,.101f), lower=q(.214f,-.039f,.089f);
        v.quad(inner,upper,outer,lower,black);
        v.face(q(.228f,-.014f,.054f),q(.19f,.006f,.13f),q(.218f,-.027f,.085f),wizard ? ice : ivory);
        v.face(q(.219f,.007f,.085f),q(.208f,.011f,.109f),q(.216f,-.026f,.093f),wizard ? 0xFFFFFF : 0x027661);
        v.face(q(.241f,.012f,.026f),q(.199f,.073f,.131f),q(.132f,.069f,.197f),wizard ? silver : 0x643D45);
        v.face(q(.232f,.014f,.035f),q(.199f,.073f,.131f),q(.19f,.028f,.126f),wizard ? shadow : 0x41273D);
        if (wizard) {
            // Moustache and long, layered locks fall in front of the gorget.
            const float sway=.039f*std::sin(t*.006f+d);
            const auto tip=q(.303f+sway,-.60f,.074f);
            v.quad(cheek,q(.177f,-.14f,.191f),tip,chin,shadow);
            v.face(q(.208f,-.179f,.138f),tip,p(.287f,-.254f,0),hair);
            v.face(p(.27f,-.177f,0),q(.238f,-.134f,.161f),p(.37f,-.67f,0),d>0 ? hair : 0xC0C3DE);
            v.face(q(.22f,-.09f,.116f),q(.091f,-.04f,.196f),q(.212f,-.431f,.167f),ivory);
            v.bone(q(.269f,-.119f,.024f),q(.236f,-.28f,.23f),.067f,.004f,ivory,4);
            v.face(q(.199f,.012f,.134f),q(.168f,-.042f,.16f),q(.224f,-.036f,.085f),jaw);
            v.face(temple,q(-.194f,.095f,.238f),q(-.263f,-.348f,.277f),hair);
        } else {
            // Elven ears, jewelled cuffs, temple locks and a bound ponytail.
            const auto tip=q(-.241f,.161f,.433f);
            v.face(q(.081f,.073f,.162f),q(.029f,-.108f,.198f),tip,skin);
            v.face(q(.056f,.032f,.202f),q(.013f,-.063f,.223f),q(-.151f,.112f,.372f),jaw);
            v.line(q(.02f,-.058f,.239f),q(-.048f,.09f,.268f),.018f,gilding);
            v.bone(q(.032f,-.087f,.228f),q(.04f,-.195f,.234f),.035f,0,lime,4,true);
            v.face(q(.164f,.201f,.178f),q(.104f,.081f,.216f),q(.167f,-.271f,.167f),hair);
            v.face(q(.104f,.081f,.216f),q(.077f,-.143f,.201f),q(.167f,-.271f,.167f),shadow);
            v.face(q(.213f,.19f,.073f),q(.107f,.197f,.213f),q(.182f,.039f,.169f),ivory);
            v.face(q(-.012f,.256f,.171f),q(-.244f,.139f,.183f),q(-.387f,-.179f,.194f),hair);
        }
    }
    if (!wizard) {
        v.bone(p(0,.095f,0),p(0,.246f,0),.242f,.176f,hair,8);
        v.bone(p(-.224f,.116f,0),p(-.329f,.173f,0),.101f,.116f,gold);
        const float sweep=.104f*std::sin(t*.008f);
        for (int i=-1;i<=1;++i) {
            const V end=p(-.54f,.24f+i*.054f,sweep+i*.066f);
            v.bone(p(-.32f,.17f,0),end,.094f,.115f,hair,4);
            v.bone(end,p(-.82f-.11f*i,-.277f+sweep+i*.103f,i*.119f),.116f,0,hair,4);
        }
        for (int d : {-1,1}) {
            v.quad(p(.257f,.069f,0),p(.25f,.145f,0),p(.044f,.19f,d*.243f),p(.074f,.112f,d*.229f),leaf);
            v.line(p(.257f,.069f,0),p(.058f,.137f,d*.243f),.016f,gilding);
        }
        v.gem(p(.261f,.10f,0),.032f,.071f,.043f,lime,true);
    } else {
        const auto brim=[&](float a,float radius) {
            return p(radius*std::cos(a),.128f+.075f*std::sin(2*a+.92f)+.034f*std::sin(3*a),radius*std::sin(a));
        };
        V prev=brim(0,.492f);
        for (int j=1;j<=12;++j) {
            const V next=brim(j*tau/12,.492f);
            v.face(p(0,.16f,0),prev,next,j%2 ? 0x512372 : velvet);
            v.line(prev,next,.018f,gilding);
            prev=next;
        }
        v.bone(p(0,.131f,0),p(-.084f,.41f,0),.299f,.192f,0x6E27BA,8);
        v.bone(p(-.084f,.41f,0),p(-.334f,.589f,0),.193f,.101f,0x5D1A8E,6);
        v.bone(p(-.334f,.589f,0),p(-.608f,.52f,0),.11f,0,0x7934A7);
        v.bone(p(-.016f,.212f,0),p(-.029f,.274f,0),.287f,.265f,brass,8);
        v.gem(p(.263f,.253f,0),.05f,.115f,.094f,gilding);
        v.gem(p(.292f,.253f,0),.051f,.077f,.058f,ice,true);
        v.spark(p(-.607f,.517f,0),.066f,gilding);
    }
}

void blade(const View &v, V hand, V dir, V side, float reach, bool burning) {
    const V across=unit(cross(dir,side)), tip=hand+dir*reach;
    const V base=hand+dir*.19f, end=tip-dir*.27f;
    v.bone(hand-dir*.29f,base,.042f,.044f,0x7D3F27);
    v.bone(base-across*.26f,base+across*.26f,.046f,.045f,gold);
    for (int i : {-1,1}) {
        const auto mid=side*(i*.051f);
        for (int j : {-1,1}) {
            const auto a=base+across*(j*.099f), b=end+across*(j*.06f);
            const auto steelFace = burning ? (j==1 ? sun : gold) : (j==1 ? silver : 0x72A4DA);
            v.quad(a,b,end+mid,base+mid,steelFace);
            v.face(end+mid,b,tip,steelFace);
        }
        v.line(base+mid,end+mid,.016f,0x294975);
        for (int j=0;j<4;++j) {
            const V start=base+mid*1.12f+dir*(.083f+j*.187f);
            v.face(start-across*.036f,start+across*.036f,start+dir*.099f,sun);
        }
        const V guard=base+across*(i*.257f);
        v.bone(guard,guard+(dir+across*float(i))*.115f,.067f,0,gilding,4);
    }
    v.gem(base,.078f,.075f,.076f,red,true);
    v.gem(hand-dir*.30f,.065f,.07f,.065f,gold);
}

enum Hero { Warrior, Ranger, Sorcerer };
struct Cast {
    V hero[3], foe[2], hits[2], muzzle[3];
    float running, travel, leap, charge, defend, knock, landing;
    int block;
    Sword sword;
    Bow bow;
    Spellcast spell;
    V guard, mouth{};

    explicit Cast(const Fight &f) : charge(hold(f.t-finale,-3130,1700,90,830)), sword(f),
        bow(f.age[Arrow],charge,f.t-finale), spell(f.age[Spell]) {
        const int t=f.t, end=t-finale;
        const bool boss=f.stage==Abyss;
        const float arrive=ease(1070-t,1180), leave=boss ? 0 : ease(t-7840,1310);
        const float win=ease(end-1050,1430);
        travel=2.06f*(leave-arrive);
        running=std::max({bump(t-305,805),boss ? 0.f : bump(t-8830,1040),bump(end-1720,645)});
        block=std::abs(f.age[Fire])<std::abs(f.age[Rush]) ? f.age[Fire] : f.age[Rush];
        defend=hold(block,-570,397,103,397);
        knock=stagger(block);
        leap=sword.height;
        landing=boss ? bump(t-1190,276) : 0;
        const float advance=(boss ? 1.09f : .52f)*sword.advance;
        const float stepBack=-.36f*knock-.16f*defend-.16f*sword.wind;
        hero[Warrior]={-1.11f+travel+advance+stepBack+win*1.82f,leap,.18f*sword.wind-.17f*sword.follow};
        hero[Ranger]={-2.23f+travel+2.10f*win+.19f*bow.aim-.24f*bow.release-.17f*knock,
                      0,1.14f+win*.30f+.21f*bow.aim};
        hero[Sorcerer]={-2.65f+travel+2.46f*win+.23f*spell.propel-.17f*spell.gather,
                        .087f+.058f*std::sin(t*.004f)+.36f*spell.hover+.21f*charge,
                        -1.10f-win*.29f-.19f*spell.gather};
        const float low=f.stage==Meadow || f.stage==Crystal ? .72f : 1.16f;
        guard=hero[Warrior]+V{.69f,low,0};
        const int strike=f.age[Rush];
        for (int i=0;i<2;++i) {
            const int hit=i ? f.rear : f.front;
            const float launch=i ? 0 : hold(strike,-512,504,101,529);
            const float brace=i ? 0 : bump(strike+496,282);
            const float recoil=(boss ? .25f : .49f)*stagger(hit);
            const float step=1.97f*ease(1030+i*160-t,1120);
            if (boss) {
                foe[i]={1.89f+recoil-.55f*launch+.18f*brace,2.38f*ease(1190-t,1180),0};
                hits[i]=foe[i]+V{-.77f,2.31f,0};
            } else {
                const int death=t-f.beats[i ? 2 : 6].time;
                const float jump=f.stage==Meadow ? .37f*std::max(0.f,std::sin(.007f*t+i*3))*(1-launch)
                    : (i ? 0 : (f.stage==Citadel ? .21f : .47f)*arc(strike,-423,438));
                constexpr float lunge[]={1.43f,.41f,.88f,.24f};
                const float z=i ? 1.04f : -.22f;
                foe[i]={1.25f+1.26f*i+step+recoil-lunge[f.stage]*launch+.23f*brace,
                        jump+arc(death,0,472)*.57f+(f.stage==Meadow ? .27f*launch : f.stage==Crystal ? .16f*launch : 0),
                        z+.12f*std::sin(t*.005f+i)*(1-launch)};
                constexpr float centers[] = {.39f,.79f,.50f,1.42f};
                hits[i]=foe[i]+V{-.18f,centers[f.stage],0};
            }
        }
    }

    V aim(const Fight &f, Action attack) const {
        for (int i=0;i<f.count;++i)
            if (f.beats[i].action==attack && f.t-f.beats[i].time==f.age[attack])
                return hits[f.beats[i].rear];
        return hits[0];
    }
};

// A raised kite-shaped setting with four individually cut facets.
void crest(const View &v, V center, V normal, V across, float width, float height, Color stone) {
    if (dot(normal,v.cam.eye-center)<-.06f) return;
    auto tip=center+normal*(width*.52f);
    for (int d : {-1,1}) {
        const auto corner=center+across*(width*d), top=center+up*height, point=center-up*height;
        v.face(corner,top,tip,d<0 ? ivory : gilding);
        v.face(corner,tip,point,d<0 ? brass : gold);
        const auto inset=center+normal*(width*.36f);
        v.face(inset+across*(d*width*.61f),inset+up*(height*.65f),inset-up*(height*.67f),
               d>0 ? stone : mix(stone,ivory,69));
    }
}

// Overlapping steel lames, scalloped tassets and a split tabard.
[[gnu::noinline]] void harness(const View &v, const Rig &r, V hip, V chest, Hero who, int t) {
    const bool knight=who==Warrior, mage=who==Sorcerer;
    const Color cloth=knight ? 0xAC1636 : mage ? 0x6628A2 : 0x087963;
    const Color edge=knight ? gilding : mage ? gold : 0xA8EBC4;
    for (int d : {-1,1}) {
        const V out=r.side*float(d);
        const V shoulder=chest+out*.221f+r.forward*.21f;
        const V end=hip+out*.158f+r.forward*.189f;
        const V insignia=chest+r.forward*.374f;
        const V low=hip+r.forward*.286f+up*.07f;
        v.quad(shoulder,insignia,low,end,knight ? 0x222849 : mage ? velvet : 0x193E43);
        for (int i=0;i<3;++i) {
            const float p=i*.256f;
            const auto corner=between(shoulder,end,p)+r.forward*.024f;
            const auto mid=between(insignia,low,p)+r.forward*.025f;
            const Color bright=knight ? steel : mage ? 0xAF7CFD : 0x61C595;
            v.face(corner,mid,mid-up*.126f,mix(bright,black,i*45+55));
            v.line(corner,mid-up*.126f,.012f,knight ? silver : edge);
        }
        const float h=mage ? .58f : knight ? .431f : .308f;
        const auto hem=hip-up*h+out*.106f+r.forward*(mage ? .377f : .28f+.051f*std::cos(.007f*t+d));
        v.quad(end,low,hem-out*.071f,hem+out*.075f,cloth);
        v.face(hem+out*.075f,hem-out*.071f,hem-up*.104f,cloth);
        v.line(hem+out*.075f,hem-up*.104f,.019f,edge);
        v.line(hem-up*.104f,hem-out*.071f,.015f,edge);
        if (!mage) {
            const auto side=hip+out*.245f;
            for (int i=0;i<3;++i) {
                const auto a=side-up*(i*.098f)+out*(i*.037f);
                const auto b=a+out*.06f-up*.122f;
                v.quad(a-r.forward*.16f,a+r.forward*.166f,b+r.forward*.21f,b-r.forward*.21f,
                       knight ? mix(plate,steel,38+i*33) : 0x543328);
                v.line(b-r.forward*.21f,b+r.forward*.21f,.014f,knight ? gilding : brass);
                v.face(a+r.forward*.166f,b+r.forward*.21f,hem+out*.072f,knight ? plate : 0x44202B);
            }
        }
        if (mage) {
            const V a=r(.326f,.195f,d*.108f);
            v.line(end,a,.016f,gilding);
            v.line(a,r(.329f,.29f,0),.014f,gilding);
            crest(v,r(.12f,.382f,d*.294f),out,r.forward,.066f,.132f,ice);
        }
    }
    crest(v,chest+r.forward*.394f,r.forward,r.side,.083f,.137f,knight ? red : mage ? ice : lime);
    crest(v,hip+r.forward*.298f+up*.053f,r.forward,r.side,.065f,.081f,plate);
}

[[gnu::noinline]] void pauldron(const View &v, const Rig &r, V shoulder, Hero who, int d) {
    const V out=r.side*float(d);
    const bool knight=who==Warrior, mage=who==Sorcerer;
    const Color edge=knight || mage ? gilding : 0xB1F7C4;
    const Color base=knight ? 0x252A46 : mage ? 0x5C3189 : 0x17524A;
    const float span=knight ? .293f : .215f;
    const V top=shoulder+up*span*.86f+out*.068f, rim=shoulder+out*span;
    for (int i : {-1,1}) {
        const V side=r.forward*(span*i);
        const auto corner=shoulder+side*.88f+out*.12f;
        v.face(top,corner,rim,knight ? (i>0 ? 0x637495 : plate) : base);
        v.line(top,corner,.014f,edge);
        v.line(corner,rim,.022f,edge);
        v.face(corner,rim,rim-up*.197f,base);
        v.line(corner,rim-up*.197f,.014f,brass);
        const auto tip=top+out*(knight ? .168f : .067f)-r.forward*(i>0 ? .022f : .186f);
        v.face(top,corner,tip,knight ? silver : edge);
    }
    crest(v,rim+out*.012f, out,r.forward,knight ? .098f : .061f,knight ? .167f : .108f,
          knight ? red : mage ? ice : lime);
    if (knight) {
        for (int i=0;i<3;++i) {
            const auto a=top-up*(i*.062f)-r.forward*(i*.074f)+out*.021f;
            const auto b=a+out*.138f+up*(.225f-i*.026f)-r.forward*(.116f+i*.022f);
            v.face(a,a+out*.072f-up*.132f,b,steel);
            v.face(a,a-r.forward*.083f,b,silver);
            v.line(a+out*.072f-up*.132f,b,.011f,gilding);
        }
    }
}

// Sweep the blade through the contact point. A lunge, an overhead cut and
// an uppercut have different preparation and recovery paths.
[[gnu::noinline]] void swordplay(const View &v, const Rig &r, V chest, const Cast &cast,
                                V (&hand)[2], float victory, V &tip) {
    const auto &s=cast.sword;
    const bool rising=s.style==Sword::Rising, sweep=s.style==Sword::Sweep;
    const float guard=cast.defend, run=cast.running;
    const float high=rising ? -.29f : sweep ? .11f : .52f;
    const float lift=cast.charge*(1-s.advance);
    const V highGuard=chest+r.forward*(.48f-.32f*s.wind)+up*(-.17f+high*s.wind+
                    .53f*victory+.38f*lift+.37f*guard)+r.side*(.29f+.28f*s.wind);
    const V thrust=chest+V{.57f,sweep ? -.135f : rising ? -.23f : -.285f,.139f};
    const V cut=chest+r.forward*(rising ? .37f : .51f)+up*(rising ? .56f : sweep ? -.16f : -.52f)-r.side*.251f;
    hand[0]=between(between(highGuard,thrust,s.swing),cut,s.follow);
    hand[0]=between(hand[0],cast.guard-V{.19f,.32f,-.062f},guard);
    const auto aim=unit(cast.hits[0]-hand[0]);
    const float ready=.84f+guard*.92f+.64f*lift+.72f*victory-run*1.72f;
    const V local=s.direction(ready,std::asin(std::clamp(aim.y,-1.f,1.f)));
    const V swing=between(r.forward*local.x+up*local.y+r.side*local.z,aim,s.swing);
    const V dir=unit(between(swing,cast.guard-hand[0],guard));
    const V side=unit(cross(dir,std::abs(dir.y)>.92f ? r.forward*(-1.f) : up));
    const float join=std::max({guard,s.wind*.93f,s.advance*.93f,s.follow*.87f,lift});
    hand[1]=between(chest+r.forward*(.37f-.21f*run)-up*(.32f+run*.11f)-r.side*.30f,
                    hand[0]-dir*.161f-r.side*.115f,join);
    blade(v,hand[0],dir,side,1.44f,lift>.2f || s.swing>.12f || s.follow>.35f);
    tip=hand[0]+dir*1.44f;
    if (s.age < -237 || s.age>330) return;
    const float power=hold(s.age,-237,155,90,240);
    const auto normal=sweep ? up*(-1.f) : side*(rising ? -1.f : 1.f);
    const auto tangent=unit(cross(normal,dir));
    V prev=tip, inner=hand[0]+dir*1.22f;
    for (int i=1;i<=13;++i) {
        const float u=i/13.f, a=u*power*1.91f;
        const V axis=dir*std::cos(a)+tangent*std::sin(a);
        const V edge=hand[0]+axis*(1.46f-.172f*u);
        const V base=edge-axis*(.228f*power*(1-u));
        v.quad(prev,inner,base,edge,i<5 ? sun : i<10 ? gold : red);
        v.line(prev,edge,.021f*power,ivory);
        if (i%3==0) v.spark(edge+axis*(.05f+.124f*u),.064f*power,gold);
        inner=base;
        prev=edge;
    }
}

struct Pose {
    Rig base, body, gaze;
    V hip, chest, head;
    float travel, airborne;
};

Pose pose(const Fight &f, const Cast &cast, Hero who) {
    const bool warrior=who==Warrior, mage=who==Sorcerer;
    const int t=f.t, end=t-finale;
    const float victory=ease(end-1750,840), run=cast.running;
    const float feetTravel=cast.travel+ease(end-1050,1430)*2.1f+.34f*who;
    const float phase=feetTravel*(tau/1.36f);
    const auto &s=cast.sword;
    const auto &bow=cast.bow;
    const auto &spell=cast.spell;
    const float defend=warrior ? cast.defend : 0;
    const float step=warrior ? s.advance : mage ? spell.propel : bow.aim;
    const float load=warrior ? s.wind : mage ? spell.gather : bow.arm;
    const float hurt=warrior ? cast.knock : cast.knock*.32f;
    const float weight=warrior ? .17f*s.wind+.245f*s.land+.12f*s.follow :
                       mage ? .133f*spell.recover : .147f*bow.aim+.111f*bow.release;
    const float crouch=defend*.132f+.101f*hurt+weight+.074f*run*std::cos(2*phase)
                      +.082f*cast.landing+.18f*bump(end+507,421);
    const float lean=warrior ? .159f*s.swing+.281f*s.follow-.131f*s.wind :
                     mage ? .235f*spell.propel-.163f*spell.gather : .112f*bow.aim-.193f*bow.release;
    const auto feet=cast.hero[who];
    const float turn=(mage ? .34f : warrior ? 0.f : -.276f)*(1-victory);
    const float twist=warrior ? s.twist+.44f*defend : mage ? .55f*spell.gather-.43f*spell.propel :
                      .74f*bow.fetch-.42f*bow.arm+.24f*bow.release;
    const float breath=std::sin(t*.0047f+who*2.15f);
    const Rig base(feet,turn), r(feet,turn+twist+.149f*run*std::sin(phase)+.049f*breath);
    const auto hip=base(.078f*step-.061f*load,.914f-crouch,.059f*run*std::sin(phase));
    const auto chest=base(run*.196f+lean-.16f*hurt+.042f*breath,
                          1.386f-crouch+.034f*breath-.107f*std::abs(lean),.09f*twist);
    const auto head=chest+base.forward*(.059f+.38f*lean-.09f*hurt)+up*(.359f-.056f*load);
    const float look=turn+.164f*twist+.041f*breath;
    const Rig gaze(feet,look);
    const float airborne=warrior ? cast.leap : mage ? spell.hover*.34f : 0;
    return {base,r,gaze,hip,chest,head,feetTravel,airborne};
}

struct ShotPose {
    V hand[2], axis, tip;
};

ShotPose shooting(const Fight &f, const Cast &cast, const Pose &pose, Hero who) {
    const auto &base=pose.base, &r=pose.body;
    const V chest=pose.chest;
    const float charge=cast.charge, victory=ease(f.t-finale-1750,840);
    V hand[2];
    if (who==Sorcerer) {
        const auto &spell=cast.spell;
        const float point=spell.propel;
        const float lift=spell.gather+charge+.54f*victory;
        const float flare=spell.recover;
        hand[0]=chest+r.forward*(.414f+.235f*point-.23f*lift)+r.side*(.304f+.11f*flare)
                +up*(lift*.531f-.142f+.228f*point-.139f*flare);
        hand[1]=chest+r.forward*(.25f+.42f*point)+up*(-.38f+lift*.645f+.45f*point)
                -r.side*(.34f+.315f*lift-.15f*point);
        const V axis=unit(up*(1-.80f*point)+base.forward*(.091f+point-.457f*lift)
                          +base.side*(.31f*spell.gather-.26f*flare));
        const V tip=hand[0]+axis*.94f;
        return {{hand[0],hand[1]},axis,tip};
    }
    const auto &bow=cast.bow;
    const float aim=std::max(charge,bow.aim);
    const V target=cast.aim(f,Arrow);
    const V axis=unit(between(base.forward,unit(target-chest),aim));
    const V across=unit(cross(axis,up));
    const V grip=chest+axis*(.37f+.287f*aim-.089f*bow.release)
                 +up*(.527f*aim-.269f)-across*.091f;
    const V tube=chest-r.forward*.414f+up*.203f+r.side*.192f;
    const V anchor=grip-axis*(.174f+.523f*bow.arm+.167f*bow.release)+across*.12f;
    hand[0]=grip;
    hand[1]=between(anchor,tube+up*.245f,bow.fetch);
    return {{hand[0],hand[1]},axis,grip+axis*.277f};
}

[[gnu::noinline]] void hero(View &v, const Fight &f, Cast &cast, Hero who) {
    constexpr Color robes[] = {0xC51637,leaf,0x6E27BA};
    const int t=f.t, end=t-finale;
    const auto cloth=robes[who];
    const bool warrior=who==Warrior, mage=who==Sorcerer;
    const float victory=ease(end-1750,840), charge=cast.charge, run=cast.running;
    const auto feet=cast.hero[who];
    const auto &bow=cast.bow;
    const auto &spell=cast.spell;
    const Pose body=pose(f,cast,who);
    const auto &[base,r,gaze,hip,chest,head,feetTravel,airborne]=body;
    const float step=warrior ? cast.sword.advance : mage ? spell.propel : bow.aim;
    const float defend=warrior ? cast.defend : 0;
    shadow(v,feet,.60f-.135f*airborne);
    v.highlight=warrior && cast.block>=0 && cast.block<96 ? 144 : 0;
    legs(v,base,hip,feetTravel,run,.154f+.145f*defend+.139f*step,
         warrior ? plate : 0x442A37,airborne);
    cloak(v,r,chest,t,run+airborne*.41f+.43f*step+.21f*charge,cloth);

    if (mage) {
        v.bone(r(0,.14f),hip,.337f,.201f,cloth,8);
        v.bone(r(0,.165f),r(0,.21f),.34f,.33f,gold,8);
        for (int i : {-1,1}) v.line(hip+r.forward*.197f,r(.316f,.17f,i*.14f),.024f,gold);
    }
    const Color armor=warrior ? plate : mix(cloth,black,108);
    v.bone(hip-up*.087f,chest,.206f,warrior ? .364f : .267f,armor,7);
    v.bone(hip,hip+up*.105f,.239f,.237f,0x713C29,8);
    v.bone(chest-up*.04f,chest+up*.144f,.332f,.168f,cloth,7);
    v.gem(hip+r.forward*.226f,.053f,.072f,.095f,gold);
    harness(v,r,hip,chest,who,t);
    if (warrior) helm(v,gaze,head,t);
    else portrait(v,gaze,head,mage,t);

    V hand[2];
    ShotPose shot{};
    if (!warrior) {
        shot=shooting(f,cast,body,who);
        hand[0]=shot.hand[0];
        hand[1]=shot.hand[1];
        cast.muzzle[mage ? Spell : Arrow]=shot.tip;
    }
    if (warrior) {
        swordplay(v,r,chest,cast,hand,victory,cast.muzzle[Slash]);
    } else if (mage) {
        const float point=spell.propel;
        const V axis=shot.axis, tip=shot.tip;
        if (spell.gather>.02f || point>.02f) {
            const float p=std::max(spell.gather,point);
            for (int i=0;i<7;++i) {
                const float a=t*.009f+tau*i/7;
                const V orbital=hand[1]+(up*std::cos(a)+base.side*std::sin(a))*(.29f*p);
                v.spark(between(orbital,tip,point),.079f*p,i%2 ? ice : sun);
            }
        }

        v.bone(hand[0]-axis*1.20f,tip,.036f,.056f,0x92512E);
        for (int d : {-1,1}) v.bone(tip-axis*.21f,tip+r.side*(d*.177f)+axis*.15f,.068f,.011f,gold);
        // The fork and floating crystal follow the tilt of the staff.
        const V rim=unit(cross(axis,r.side));
        for (int d : {-1,1}) {
            const V out=rim*float(d), base=tip-axis*.224f;
            const V k=tip+out*.197f;
            v.bone(base,k,.067f,.043f,gilding,4);
            v.bone(k,tip+axis*.232f+out*.116f,.044f,0,gold,4);
            v.line(k,tip+axis*.13f+out*.231f,.018f,sun);
        }
        v.bone(tip-axis*.393f,tip-axis*.292f,.089f,.068f,brass);
        v.bone(tip-axis*.15f,tip,.01f,.118f,0x1287B7,5);
        v.bone(tip,tip+axis*.215f,.119f,0,ice,5,true);
        v.spark(tip,.234f+.063f*std::sin(t*.012f),0xFFFFFF);
    } else {
        const int age=f.age[Arrow];
        const float aim=std::max(charge,bow.aim);
        const V axis=shot.axis;
        const V across=unit(cross(axis,up)), vertical=cross(across,axis);
        const float tilt=.66f-.69f*aim+.38f*bow.release;
        const V limb=vertical*std::cos(tilt)+across*std::sin(tilt);
        const V grip=hand[0], string=grip-axis*bow.string;
        const V tube=chest-r.forward*.414f+up*.203f+r.side*.192f;
        for (int d : {-1,1}) {
            V prev=grip;
            for (int i=1;i<=5;++i) {
                const float u=i*.2f;
                const auto p=grip+limb*(d*(.836f-.072f*bow.pull)*u)
                            +axis*(.10f*std::sin(u*3.14f)-(.156f+bow.pull*.186f)*u*u);
                v.bone(prev,p,.046f,.031f,i==5 ? gilding : 0xB5582C,4);
                v.line(prev+axis*.033f,p+axis*.026f,.012f,ivory);
                if (i==2 || i==4) {
                    const V spur=p+axis*.112f+limb*(d*.15f);
                    v.face(prev,p,spur,gold);
                    v.line(p,spur,.018f,lime);
                }
                prev=p;
            }
            v.line(prev,string,.008f,sun);
        }
        if (bow.nock>.03f && (charge>0 || age < -Bow::flight)) {
            const V tail=between(hand[1],string,bow.nock);
            const V tip=tail+unit(between(up,axis,bow.nock))*.976f;
            v.line(tail,tip,.023f,lime);
            v.spark(tip,.103f,lime);
        }
        v.gem(grip+axis*.091f,.059f,.092f,.063f,gold);
        v.gem(grip+axis*.122f,.04f,.068f,.047f,lime,true);

        v.bone(hip-r.forward*.32f,tube,.095f,.116f,0x67362F,6);
        v.bone(tube-up*.053f,tube,.126f,.123f,brass,6);
        for (int j=0;j<3;++j) {
            const V tip=tube-r.forward*(.052f+j*.099f)+up*(.179f+j*.083f);
            v.line(tube,tip,.014f,ivory);
            v.face(tip,tip-r.forward*.098f,tip+up*.133f-r.forward*.052f,red);
            v.face(tip,tip+r.forward*.029f+up*.073f,tip+up*.133f-r.forward*.052f,gold);
        }
    }
    for (int i = 0; i < 2; ++i) {
        const float d=i ? -1.f : 1.f;
        const V shoulder=chest+r.side*(d*.302f);
        const auto elbow=joint(shoulder,hand[i],r.side*(d*.81f)-up-r.forward*.4f,.384f);
        arm(v,shoulder,elbow,hand[i],warrior ? 1.15f : .93f,armor,black);
        const float size=warrior ? .217f : .157f;
        v.gem(shoulder,size,size*.89f,size,warrior ? steel : cloth);
        v.bone(shoulder-up*.086f,shoulder-up*.053f,size*1.03f,size*1.06f,gold,7);
        pauldron(v,r,shoulder,who,d);
    }
    v.highlight=0;
}

void slime(const View &v, const Rig &r, int ms, float strike, float brace, float hit) {
    const float h=.435f+.087f*std::sin(ms*.012f)+strike*.129f-brace*.142f-hit*.153f;
    const auto at=r(.144f*strike-.191f*hit,h);
    const float size=r.scale, w=(.98f-h)*size;
    v.gem(at,w,h*size,w,0x0FBBB8);
    v.gem(at+up*(h*.43f*size),w*.84f,h*size*.59f,w*.84f,0x26E1DD);
    for (int d : {-1,1}) {
        const auto tip=at+r.forward*(w*.88f)+r.side*(d*w*.23f);
        v.bone(tip,tip+r.side*(d*w*.27f)+up*(.131f*size),size*.075f,.024f*size,black);
        v.line(tip+r.forward*(w*.13f),tip+r.side*(d*.127f*size)+up*(.075f*size)+r.forward*.043f,.026f*size,sun);
        v.gem(at+r.side*(d*.16f*size)+up*(h*size*.80f),.058f*size,.036f*size,.06f*size,ice,true);
        const V cheek=at+r.side*(d*.75f*w)+r.forward*(.54f*w);
        v.gem(cheek-up*(.096f*size),.075f*size,.046f*size,.093f*size,0x1C8BB6);
        v.spark(cheek+up*(h*size*.24f),.061f*size,sun);
        v.line(cheek,cheek-up*.073f,.018f,ice);
    }
    const auto mouth=at+r.forward*(w*.98f)-up*(.156f*size);
    v.gem(mouth,.045f*size,(.042f+.09f*strike)*size,.132f*size,black);
}

void ant(const View &v, const Rig &r, int ms, float strike, float brace, float hit) {
    const float s=r.scale;
    const float high=.41f+std::sin(ms*.014f)*.04f-.088f*brace-.113f*hit;
    for (int d : {-1,1}) for (int j=-1;j<2;++j) {
        const auto phase=ms*.017f + j*2.f + d*1.57f;
        const V k=r(j*.454f,high+.075f*std::sin(phase),d*.48f);
        const V foot=r(j*.66f+.18f*std::sin(phase),std::max(0.f,.148f*std::cos(phase)),d*.662f);
        v.bone(r(j*.206f,high-.146f),k,.078f*s,.045f*s,0xC63524,4);
        v.bone(k,foot,.061f*s,.021f*s,black,4);
        v.line(k,between(k,foot,.37f),.015f*s,gold);
    }
    v.gem(r(-.484f,high),.46f*s,.341f*s,.338f*s,0xB02A33);
    v.gem(r(-.08f,high),.261f*s,.266f*s,.24f*s,0xFF5828);
    for (int i=0;i<3;++i) {
        const auto base=r(-.38f-i*.145f,high+.051f);
        v.bone(base,base-r.forward*(s*.064f),s*.307f,s*.331f,i==1 ? gold : plate,7);
    }
    const auto face=r(.36f+.13f*strike-.15f*hit,high+.21f*strike+.23f*hit);
    v.gem(face,.304f*s,.259f*s,.296f*s,0xDB2C1F);
    for (int d : {-1,1}) {
        const V eye=face+(r.forward*.153f+r.side*(d*.225f)+up*.05f)*s;
        v.gem(eye,.085f*s,.092f*s,.079f*s,black);
        const auto ridge=eye+up*(.08f*s);
        v.bone(ridge,ridge+(up*.10f-r.forward*.241f+r.side*(d*.068f))*s,.061f*s,0,flame,4);
        v.spark(eye+(r.forward+r.side*float(d))*(.064f*s),.081f*s,lime);
        const auto base=face+up*(.18f*s)+r.side*(d*.11f*s);
        const auto k=base+(r.forward*.18f+up*.29f+r.side*(d*.144f))*s;
        v.line(base,k,.02f*s,black);
        v.line(k,k+(r.forward*.293f+up*(.115f*std::sin(.012f*ms+d)))*s,.017f*s,flame);
        const V a=face+(r.forward*.22f-up*.085f+r.side*(d*.146f))*s;
        const V b=a+(r.forward*.238f+r.side*(d*(.015f+brace*.22f-strike*.052f)))*s;
        v.bone(a,b,.086f*s,.064f*s,gold);
        v.bone(b,b+(r.forward*.18f-r.side*(d*.129f)+up*.078f)*s,.067f*s,0,sun);
    }
}

void brute(const View &v, const Rig &r, int ms, float strike, bool giant,
           float hit, float run, int t, V target) {
    const Color skin=giant ? 0xC17448 : 0x80AF33;
    const float s=r.scale;
    const float lift=hold(ms,-866,388,-354,281);
    const float crush=hold(ms,-304,304,87,381);
    const float pull=bump(ms-332,315);
    const float breathe=std::sin(t*.0057f);
    const V hip=r(.118f*crush-.09f*hit,.844f-.182f*crush+.045f*breathe-.12f*hit);
    const V chest=hip+r.forward*(s*(.169f+.293f*crush-.26f*hit-.164f*lift))
                      +up*(s*(.427f+.079f*lift-.13f*pull))+r.side*(s*(.164f*lift-.137f*crush));
    const auto head=chest+(r.forward*(.174f-.15f*hit)+up*(.332f-.092f*crush+.03f*breathe))*s;
    legs(v,r,hip,-r.at.x/s,run,.185f+.25f*strike,0x552D31);
    v.bone(hip-up*(.083f*s),chest,.296f*s,.465f*s,skin,7);
    v.gem(chest,.373f*s,.302f*s,.479f*s,skin);
    v.bone(hip-up*(.14f*s),hip+up*(.132f*s),.348f*s,.312f*s,0x5E2835);
    v.gem(hip+r.forward*(.32f*s),.06f*s,.1f*s,.11f*s,gold);
    v.gem(head,.26f*s,.331f*s,.29f*s,skin);
    const V jaw=head+(r.forward*.116f-up*.148f)*s;
    v.gem(jaw,.22f*s,.136f*s,.237f*s,mix(skin,red,44));
    v.gem(head+r.forward*(.222f*s),.164f*s,.11f*s,.106f*s,skin);
    const auto buckle=hip+r.forward*(.358f*s);
    crest(v,buckle,r.forward,r.side,.135f*s,.138f*s,giant ? red : black);
    const V strap=chest+(r.forward*.309f+r.side*.22f)*s;
    v.quad(hip+(r.forward*.301f-r.side*.22f)*s,hip+(r.forward*.32f-r.side*.094f)*s,
           strap,strap-r.side*(.162f*s),0x472639);
    v.gem(strap,.049f*s,.083f*s,.087f*s,gilding);
    if (giant) {
        v.bone(head+up*(.207f*s),head+up*(.31f*s),.237f*s,.158f*s,0x4F2530,7);
        v.bone(head+up*(.263f*s),head+(up*.506f-r.forward*.28f)*s,.131f*s,0,black,5);
    }
    if (!giant) {
        v.bone(head+up*(.136f*s),head+up*(.234f*s),.29f*s,.228f*s,red);
        v.bone(head-r.forward*(.23f*s),head-(r.forward*.828f+up*.09f)*s,.105f*s,.01f,red,4);
    }
    for (int d : {-1,1}) {
        const V side=r.side*float(d);
        const auto eye=head+(r.forward*.215f+up*.05f+side*.122f)*s;
        v.bone(eye,eye+(side*.159f+up*.073f)*s,.078f*s,.033f*s,black,4);
        v.line(eye+r.forward*(.065f*s),eye+(side*.109f+r.forward*.022f+up*.023f)*s,.027f*s,sun);
        const auto nose=head+(r.forward*.356f+side*.054f-up*.038f)*s;
        v.gem(nose,.033f*s,.027f*s,.026f*s,black);
        v.line(jaw+r.forward*(.232f*s),jaw+(r.forward*.107f+side*.216f+up*.041f)*s,.032f*s,black);
        v.line(eye+r.forward*(.083f*s),eye+(side*.11f+r.forward*.052f+up*.022f)*s,.012f*s,flame);
        const auto ear=head+side*(.379f*s);
        v.bone(ear,ear-up*(.153f*s),.048f*s,.016f*s,gold,4);
        const V tusk=jaw+(r.forward*.15f+side*.136f-up*.075f)*s;
        v.bone(tusk,tusk+(up*.161f+r.forward*.038f)*s,.059f*s,0,sun);
        v.bone(head+side*(.21f*s),head+(side*(giant ? .379f : .574f)+up*.24f-r.forward*.20f)*s,
               .122f*s,0,skin);
        const V shoulder=chest+side*(.406f*s);
        const float cycle=d*run*std::sin(4.62f*r.at.x/s);
        const float reach=d==-1 ? .35f+.29f*crush : .29f+.34f*lift-.49f*crush;
        const float raise=lift*(d==-1 ? (giant ? 1.27f : .755f) : .74f);
        V fist=shoulder+(r.forward*(reach+.317f*cycle-.26f*hit-.19f*lift)+
                         up*(-.506f+raise+.24f*hit+.079f*breathe)+side*(.21f*hit+.24f*lift))*s;
        const float angle=.39f+lift*(giant ? 1.81f : 1.01f)-.86f*pull+hit*1.2f+.17f*breathe;
        V dir=r.forward*std::cos(angle)+up*std::sin(angle);
        if (d==-1) {
            // Contact is shared with the knight's parry, including during recoil.
            const auto axis=unit(V{-1.f,giant ? -.373f : .257f,-.143f});
            dir=unit(between(dir,axis,crush));
            fist=between(fist,target-axis*(giant ? .78f*s : .89f),crush);
        }
        const auto bend=joint(shoulder,fist,side-up,.436f*s);
        arm(v,shoulder,bend,fist,s*1.45f,skin,0x48273C);
        v.gem(shoulder,.246f*s,.217f*s,.254f*s,plate);
        v.bone(shoulder-up*(.125f*s),shoulder-up*(.069f*s),.265f*s,.257f*s,brass,6);
        v.bone(between(bend,fist,.41f),between(bend,fist,.78f),s*.188f,s*.157f,plate,6);
        v.line(hip+side*(.302f*s),chest+side*(.453f*s),.057f*s,0x683339);
        for (int j=0;j<3;++j) {
            const V at=shoulder+r.forward*((j-1)*.142f*s);
            v.bone(at,at+(side*.24f+up*.31f)*s,.078f*s,0,silver,4);
        }
        if (d==-1) {
            if (!giant) blade(v,fist,dir,r.side,1.f,false);
            else {
                const auto ball=fist+dir*(.78f*s);
                v.bone(fist-dir*.19f,ball,.058f*s,.092f*s,0x964626);
                v.gem(ball,.22f*s,.262f*s,.24f*s,steel);
                for (int k=0;k<6;++k) {
                    const V out{std::sin(k*1.047f),std::cos(k*1.047f),k%2 ? -.6f : .6f};
                    v.bone(ball+out*(.17f*s),ball+out*(.391f*s),.084f*s,0,silver,4);
                }
            }
        }
    }
}

[[gnu::noinline]] void wing(const View &v, const Rig &r, int ms, int d, float power) {
    // The wrist leads the outer wing. Each rib has its own trailing edge.
    const float landing=hold(ms,475,422,1044,588);
    const float fold=ease(ms-finale,623);
    const float beat=std::sin(ms*.0055f);
    const float flap=.33f*beat+power*.54f-.56f*landing-.89f*fold;
    const float spread=1+.184f*beat+.25f*power-.32f*landing-.713f*fold;
    const V root=r(-.39f,2.77f,d*.42f), wrist=r(-.80f+.21f*beat,3.98f+flap,d*1.42f*spread);
    const auto tip=r(-.76f+.21f*beat,4.36f+flap,d*1.58f*spread);
    v.bone(root,wrist,.18f*r.scale,.095f*r.scale,black);
    v.bone(wrist,tip,.123f*r.scale,0,gold);
    V prev=root;
    for (int i=0;i<5;++i) {
        const float k=i*.25f;
        const float lag=std::sin(ms*.0055f-.91f*k);
        const float y=1.05f+2.36f*k+flap*k+.28f*lag;
        const V end=r(-1.25f-.74f*k+.56f*lag+.71f*landing,y,d*(.86f+2.21f*k)*spread);
        const V notch=between(prev,end,.5f)+up*(.28f*r.scale);
        v.face(wrist,prev,notch,i%2 ? 0x6E1837 : 0x92213D);
        v.face(wrist,notch,end,i%2 ? 0xAE203A : 0x751533);
        v.bone(wrist,end,.093f*r.scale,.018f*r.scale,0x391732,4);
        v.line(wrist+right*.045f,between(wrist,end,.82f),.019f,red);
        const V spur=end+(r.side*(d*.119f)-up*.264f)*r.scale;
        v.bone(end,spur,.057f*r.scale,0,ivory,4);
        v.line(end,notch,.019f,brass);
        const auto fork=between(wrist,end,.59f);
        v.line(fork,between(notch,wrist,.18f),.019f,red);
        prev=end;
    }
}

struct DemonPose {
    Rig rig;
    V chest, skull;
    float lift, slam, roar, spit, impact, fold, kneel, swingSide;
};

DemonPose demonPose(const Fight &f, const Cast &cast, float size) {
    const int t=f.t, rush=f.age[Rush], fire=f.age[Fire], end=t-finale;
    const float lift=hold(rush,-986,506,-319,287), slam=hold(rush,-314,304,68,402);
    const float roar=bump(fire+756,582)+bump(end+321,758);
    const float spit=bump(fire+616,288);
    const float impact=stagger(f.front);
    const float staggered=impact*(f.damage>49 ? 1.f : .68f);
    const float fold=ease(end-124,473);
    const float kneel=.42f*slam+.58f*cast.landing+.29f*staggered+.91f*fold;
    const float swingSide=(t-rush==10400 ? 1.f : -1.f);
    const float turn=(.39f*lift-.13f*slam)*swingSide+.224f*staggered-.24f*fold;
    const Rig r(cast.foe[0],3.14159f+turn,size);
    const auto chest=r(.17f+.47f*slam+.32f*spit-.45f*staggered+.38f*fold,
                       2.55f-kneel-.34f*slam+.224f*roar+.048f*std::sin(t*.006f));
    const auto skull=chest+(up*(.719f-.29f*fold-.21f*spit)+
                          r.forward*(.32f-.23f*roar+.16f*spit-.16f*staggered))*size;
    return {r,chest,skull,lift,slam,roar,spit,impact,fold,kneel,swingSide};
}

[[gnu::noinline]] void demon(const View &v, const Fight &f, Cast &cast, float size) {
    const int t=f.t;
    const auto [r,chest,skull,lift,slam,roar,spit,impact,fold,kneel,swingSide]=demonPose(f,cast,size);
    cast.mouth=skull+(r.forward*.571f-up*.275f)*size;
    shadow(v,r.at,(1.35f-.24f*r.at.y)*size);
    for (int d : {-1,1}) wing(v,r,t,d,roar+.57f*lift+.37f*impact);
    const auto hip=r(-.14f*kneel,1.41f-.75f*kneel);
    v.bone(hip,chest,.49f*size,.85f*size,0x812542,8);
    v.bone(hip-up*(.225f*size),hip+up*(.166f*size),.57f*size,.52f*size,plate,8);
    const auto hem=r(.65f,.34f,0);
    v.face(hip+V{-.55f,0,.34f}*size,hip+V{-.55f,0,-.34f}*size,hem,0x961032);
    crest(v,hip+r.forward*(.599f*size),r.forward,r.side,.256f*size,.29f*size,red);
    for (int d : {-1,1}) {
        const V side=r.side*float(d);
        const auto knee=r(.32f+d*.271f+.34f*kneel,.76f-.46f*kneel,d*(.59f+.15f*kneel));
        const auto ankle=r(d*.252f,.24f,d*.76f);
        v.bone(hip+side*(.29f*size),knee,.39f*size,.24f*size,0x882442,6);
        v.bone(knee,ankle,.32f*size,.174f*size,plate,6);
        v.gem(knee,.279f*size,.27f*size,.255f*size,plate);
        const auto point=knee+r.forward*(.266f*size);
        v.bone(point,point+(r.forward*.218f+up*.225f)*size,.132f*size,0,silver,4);
        v.bone(between(knee,ankle,.31f),between(knee,ankle,.425f),size*.327f,size*.292f,brass,6);
        v.line(point,ankle+r.forward*(size*.211f),.035f*size,gilding);
        v.bone(ankle,ankle+(r.forward*.552f-up*.118f)*size,.224f*size,.178f*size,black,6);
        for (int j=-1;j<=1;++j)
            v.bone(ankle+(r.forward*.48f-up*.072f+side*(j*.137f))*size,
                   ankle+(r.forward*.73f-up*.225f+side*(j*.17f))*size,.088f*size,0,sun);
        const V muscle=chest+(r.forward*.446f+side*.343f)*size;
        v.gem(muscle,.383f*size,.312f*size,.428f*size,0xA72A39);
        v.line(muscle+r.forward*(.38f*size),muscle+(side*.37f+r.forward*.178f+up*.08f)*size,.037f,flame);
        // Ribbed obsidian cuirass framing a molten core.
        for (int j=0;j<4;++j) {
            const float k=j*.207f;
            const auto body=between(chest,hip,k);
            const auto edge=body+(r.forward*(.42f-.35f*k)+side*(.75f-.29f*k))*size;
            const auto middle=body+(r.forward*(.83f-.39f*k)+side*.144f-up*.17f)*size;
            const auto under=middle-up*(size*.195f);
            v.face(edge,middle,under,j%2 ? 0x401433 : 0x351128);
            v.face(edge,middle,edge-up*(size*.13f),j%2 ? 0x472443 : 0x291932);
            v.line(edge,middle,.029f*size,j ? flame : gilding);
            v.line(middle,under,.025f*size,gold);
        }
        v.line(hip+(r.forward*.541f+side*.21f)*size,hem,.032f*size,gold);
        const auto shoulder=chest+side*(.79f*size);
        const bool attacking=d==swingSide;
        const float reach=attacking ? 1.f : .21f;
        const float flex=.13f*std::sin(t*.0063f+d);
        const auto draw=shoulder+(r.forward*(.45f-.516f*lift*reach-.44f*impact)
                  +up*(-1.16f+.64f*roar+2.47f*lift*reach+.57f*impact+.67f*fold+flex)
                  +side*(.31f+.48f*roar+.53f*impact+.36f*lift))*size;
        const auto hand=between(draw,cast.guard+V{.218f,.108f,.17f*d},slam*reach);
        const float grip=.16f*lift+.18f*slam-.12f*roar;
        const auto elbow=joint(shoulder,hand,side+r.forward*(-1.f),.844f*size);
        v.bone(shoulder,elbow,.365f*size,.24f*size,0x991936);
        v.bone(elbow,hand,.335f*size,.243f*size,plate,6);
        v.bone(between(elbow,hand,.72f),between(elbow,hand,.87f),.32f*size,.30f*size,gold,6);
        v.gem(hand,.31f*size,.311f*size,.298f*size,0x73223E);
        for (int j=-1;j<=1;++j)
            v.bone(hand+(r.forward*.192f+side*(j*.146f))*size,
                   hand+(r.forward*(.39f+grip)+side*(j*(.17f-grip*.3f))-up*(.31f-grip))*size,.079f*size,0,sun);
        v.gem(shoulder,.521f*size,.425f*size,.48f*size,plate);
        v.bone(shoulder-up*(.196f*size),shoulder-up*(.117f*size),.546f*size,.501f*size,brass,7);
        const V seal=shoulder+side*(.437f*size);
        crest(v,seal,side,r.forward,.203f*size,.318f*size,flame);
        v.line(shoulder+r.forward*(.542f*size),seal,.042f*size,gilding);
        v.line(shoulder+r.forward*(.519f*size),shoulder+up*(.44f*size),.037f*size,steel);
        for (int j=1;j<=3;++j) {
            const auto joint=between(hand,elbow,j*.218f);
            const auto end=joint+(side*(.50f+.07f*j)-r.forward*.24f)*size;
            v.bone(joint+side*(.175f*size),end,.112f*size,0,j==3 ? gold : steel,4);
            v.line(joint+r.forward*(size*.328f),joint+side*(size*.34f),.025f*size,flame);
        }
        for (int j=-1;j<=1;++j) {
            const auto p=shoulder+(side*.144f+up*.207f+r.forward*(j*.225f))*size;
            v.bone(p,p+(side*(.45f+j*.14f)+up*(.74f-j*.16f))*size,.153f*size,0,steel);
        }
    }
    const auto heart=chest+r.forward*(.82f*size);
    v.gem(heart,.127f*size,.288f*size,.158f*size,flame,true);
    v.spark(heart+r.forward*(.136f*size),.19f+.05f*std::sin(t*.02f),sun);
    v.gem(skull,.461f*size,.548f*size,.429f*size,0x621631);
    const V jaw=skull+(r.forward*.259f-up*(.26f+.125f*roar+.119f*spit+.089f*impact))*size;
    v.gem(jaw,.269f*size,.193f*size,.314f*size,black);
    const auto chin=jaw+(r.forward*.35f-up*.221f)*size;
    const auto crestTip=skull+(r.forward*.262f+up*.958f)*size;
    v.bone(skull+up*(size*.146f),crestTip,.284f*size,0,plate,5);
    crest(v,skull+(r.forward*.435f+up*.21f)*size,r.forward,r.side,.124f*size,.252f*size,flame);
    for (int d : {-1,1}) {
        const auto at=[&,skull=skull,r=r](float x,float y,float z){return skull+(r.forward*x+up*y+r.side*(d*z))*size;};
        v.bone(at(.34f,.03f,.027f),at(.174f,.272f,.468f),.118f*size,.04f*size,black);
        v.line(at(.461f,-.04f,.072f),at(.334f,.081f,.34f),.057f*size,flame);
        v.line(at(.47f,-.034f,.07f),at(.347f,.076f,.34f),.023f*size,sun);
        const auto temple=at(.242f,.109f,.478f), snout=at(.57f,-.158f,.026f);
        const auto cheek=at(.352f,-.121f,.359f), fang=at(.485f,-.22f,.254f);
        v.face(snout,at(.461f,.069f,0),at(.388f,-.133f,.26f),0xBE4A33);
        v.face(snout,at(.513f,-.23f,.088f),at(.388f,-.133f,.26f),black);
        v.face(cheek,fang,at(.108f,-.297f,.478f),0xBE543A);
        v.line(fang,cheek,.026f*size,gold);
        v.face(temple,at(.418f,.082f,.094f),at(.21f,.54f,.412f),plate);
        v.line(temple,at(.473f,.054f,.045f),.041f*size,brass);
        v.line(temple,crestTip,.037f*size,gilding);
        v.bone(temple,at(-.199f,.433f,.789f),.146f*size,0,0xF5C27D,5);
        v.face(chin,jaw+(r.forward*.248f+r.side*(d*.282f))*size,at(.107f,-.364f,.364f),0x802340);
        v.bone(chin,chin-(r.forward*.165f+up*.256f)*size,.108f*size,0,plate,4);
        for (int j=0;j<4;++j) {
            const float k=.066f*j;
            const V tooth=jaw+(r.forward*(.28f-.058f*j)+r.side*(d*(k+.026f))-up*.081f)*size;
            v.bone(at(.51f,-.202f,k),at(.579f,-.25f-.044f*j,k),.043f*size,0,sun,4);
            v.face(tooth,tooth+r.side*(d*.074f*size),tooth+up*(.115f*size),ivory);
        }
        v.bone(fang,at(.585f,-.50f,.209f),.093f*size,0,ivory,5);
        const V path[]={at(0,.21f,.31f),at(-.096f,.39f,.66f),at(-.11f,.676f,.94f),
                        at(.087f,.994f,.98f),at(.248f,1.178f,.816f),at(.471f,1.261f,.496f)};
        for (int j=0;j<5;++j) {
            const float a=.052f*(5-j)*size;
            v.bone(path[j],path[j+1],a,a-.052f*size,j<2 ? 0xDD8B4F : 0xFFE0A0,6);
            if (j<4) {
                v.bone(path[j],between(path[j],path[j+1],.21f),a*1.055f,a,j==1 ? gold : 0x7C4237,6);
                v.line(path[j]+r.forward*a,between(path[j],path[j+1],.81f)+r.forward*(a*.78f),.013f*size,ivory);
            }
        }
    }
}

[[gnu::noinline]] void monsters(View &v,const Fight &f,Cast &cast) {
    const int t=f.t;
    if (f.stage==Abyss) {
        if (t >= finale+820) return;
        v.highlight=f.front<100 ? 162 : int(225*ease(t-finale,620));
        demon(v,f,cast,1-.93f*ease(t-finale-325,517));
    } else for (int i=0;i<2;++i) {
        const int death=t-f.beats[i ? 2 : 6].time;
        if (death>=510) continue;
        const float scale=(1-.92f*ease(death-139,389))*(i ? .885f : 1);
        const int ms=i ? 2000 : f.age[Rush];
        const float strike=hold(ms,-431,389,93,305), brace=bump(ms+353,286);
        const float hit=stagger(i ? f.rear : f.front);
        const V base=cast.foe[i];
        v.highlight=(i ? f.rear : f.front)<95 ? 185 : 0;
        const float size=f.stage==Citadel ? 1.38f : f.stage==Ruins ? .775f : 1;
        const float yaw=(i ? .39f : -.123f)+.113f*std::sin(.005f*t+i)+.29f*brace
                       -.23f*strike-.38f*hit+2.03f*ease(death,522);
        const Rig r(base,3.14159f+yaw,size*scale);
        shadow(v,base,.78f*size*scale);
        if (f.stage==Meadow) slime(v,r,t+i*700,strike,brace,hit);
        else if (f.stage==Crystal) ant(v,r,t+i*700,strike,brace,hit);
        else brute(v,r,ms,strike,f.stage==Citadel,hit,
                   std::max(bump(t-483,622),bump(ms+251,242)),t+i*566,cast.guard);
    }
    v.highlight=0;
}

void ring(const View &v, V center, V u, V w, float radius, float width, Color color) {
    auto prev=center+u*radius;
    for (int i=1;i<=24;++i) {
        const float a=i*tau/24;
        const auto next=center+(u*std::cos(a)+w*std::sin(a))*radius;
        v.line(prev,next,width,color);
        prev=next;
    }
}

void burst(const View &v, V at, int age, Color color, bool shatter, bool final) {
    const int duration=final ? 2600 : shatter ? 940 : 475;
    if (age<0 || age>=duration) return;
    const float t=age/float(duration), speed=final ? 7.f : shatter ? 2.15f : 1.27f;
    if (t<.39f) {
        const float r=speed*(.16f+2.6f*t);
        ring(v,at,v.cam.horizontal,v.cam.vertical,r,.054f*(1-2*t),color);
        v.spark(at,.94f*speed*(1-2.55f*t),sun);
        if (final) ring(v,{at.x,.109f,at.z},right,front,r*1.35f,.078f,gold);
    }
    const int count=final ? 142 : shatter ? 39 : 17;
    for (int i=0;i<count;++i) {
        const float a=2.4f*i, y=(i*17%29-10)*.075f, k=(i*7%13+6)*.076f;
        const V axis{std::sin(a),y,std::cos(a)};
        const auto p=at+axis*(speed*k*t*(2-t))-up*(speed*t*t*.77f);
        const auto c=i%3==0 ? sun : i%2 ? color : gold;
        if (p.y<0) continue;
        if (t<.38f) v.line(p,p+axis*(.18f*speed*(1-t*2.6f)),.024f,c);
        v.spark(p,(final ? .185f : .092f)*(1-t),c);
    }
}

// Evaluate the launch and impact poses at their own timestamps. After release,
// neither a moving bow nor a bouncing target can bend the flight path.
[[gnu::noinline]] void missile(const View &v, const Fight &f, const Beat &beat,
                              const Cast &cast, int age) {
    const auto kind=beat.action;
    const bool arrow=kind==Arrow, fire=kind==Fire;
    const int duration=arrow ? Bow::flight : fire ? 780 : Spellcast::flight;
    if (age < -duration-300 || age>=0) return;
    const float progress=1+age/float(duration);
    const Color c=energy[kind];
    const float size=arrow ? .064f : fire ? .26f : .167f;
    if (progress<0) {
        if (!arrow) v.spark(fire ? cast.mouth : cast.muzzle[Spell],
                            2*size*ease(age+duration+300,300),c);
        return;
    }
    const int impact=f.stage*crossing+beat.time;
    const Fight start(impact-duration);
    const Cast launch(start), end{Fight(impact)};
    const V target=fire ? end.guard : end.hits[beat.rear];
    V origin;
    if (fire) {
        const auto demon=demonPose(start,launch,1);
        origin=demon.skull+demon.rig.forward*.571f-up*.275f;
    } else {
        const Hero who=arrow ? Ranger : Sorcerer;
        origin=shooting(start,launch,pose(start,launch,who),who).tip;
    }
    const auto path=[&](float x) {
        return between(origin,target,x)+up*(x*(1-x)*(arrow ? .55f : 2.33f));
    };
    const auto pos=path(progress);
    if (arrow) {
        const auto dir=unit(pos-path(progress-.034f));
        v.line(pos-dir*.87f,pos,.026f,lime);
        v.bone(pos-dir*.232f,pos,.082f,0,sun,4,true);
    } else {
        v.gem(pos,size,size,size,c,true);
        v.spark(pos-v.cam.look*size,size*1.47f,sun);
    }
    for (int i=1;i<=14;++i) {
        const float u=progress-i*.029f;
        if (u<0) break;
        const auto p=path(u);
        const float a=i*2.4f-age*.016f;
        const float width=size*(1-i*.061f);
        v.spark(p+(front*std::cos(a)+up*std::sin(a))*width,width,i%3 ? c : sun);
    }
}

[[gnu::noinline]] void trinity(const View &v, const Cast &cast, int age) {
    if (age < -3630) return;
    const V core{-.27f,2.38f,0}, target{1.22f,2.33f,0};
    if (age<160) {
        const float power=ease(age+3100,2230);
        const float angle=age*.005f;
        for (int i=0;i<3;++i) {
            const V at=cast.muzzle[i];
            const float p=ease(age+3630-425*i,1230);
            if (p<=0) continue;
            v.spark(at,.38f*p,energy[i]);
            const float a=angle+i*tau/3;
            const auto dir=up*std::cos(a)+front*std::sin(a);
            const auto orb=core+dir*(.66f-.66f*ease(age+1070,663));
            const V tip=between(at,orb,p);
            v.line(at,tip,.049f*p,energy[i]);
            v.spark(tip,.237f*p,sun);
            v.line(orb,between(orb,core,p),.026f*p,energy[i]);
        }
        if (power>0) {
            ring(v,core,up,front,power*(.95f+.078f*std::cos(2*angle)),.033f,sun);
            ring(v,core,up,right,power*.79f,.031f,gold);
            const auto end=between(core,target,ease(age+599,599));
            v.bone(core,end,.24f*power,.13f,sun,6,true);
            v.spark(end,.87f*power,0xFFFFFF);
        }
    }
    if (age<0) return;
    burst(v,target,age,gold,true,true);
    for (int i=0;i<106;++i) {
        const float a=i*2.4f+age*.00049f, r=.9f+(i%13)*.38f;
        const float h=((age+i*193)%3300)*.00161f;
        const V at{std::cos(a)*r,h,std::sin(a)*r};
        v.spark(at,(.031f+.053f*bump(int(h*100)-212,230))*ease(age,900),i%4 ? sun : ice);
    }
    if (age<1200) return;
    const float p=ease(age-1200,1460);
    for (int i=0;i<3;++i) {
        const V at=between(target,cast.hero[i]+up*(2.63f+.103f*std::sin(age*.005f+i)),p);
        v.gem(at,.109f,.19f,.109f,energy[i],true);
        v.spark(at-v.cam.look*.104f,.18f,sun);
    }
}

// Kick up chips of stone at the instant a descending foot hits the bridge.
void landingDust(const View &v, V feet, int age, float scale) {
    if (age<0 || age>=478) return;
    const float t=age/478.f;
    const V at{feet.x,.036f,feet.z};
    for (int i=0;i<13;++i) {
        const float a=i*2.4f;
        const V axis{std::cos(a),0,std::sin(a)};
        const auto center=at+(axis*(.27f+t*(.81f+.25f*(i%3)))+up*(t*(1-t)*(.56f+.21f*(i%4))))*scale;
        const float radius=scale*(1-t)*.068f;
        v.face(center-v.cam.horizontal*radius,center+up*radius,center+v.cam.horizontal*radius,
               i%3 ? steel : gilding);
    }
    if (scale>1 && t<.69f) ring(v,at,right,front,.57f+t*4,.036f*(1-t),gold);
}

[[gnu::noinline]] void effects(const View &v, const Fight &f, const Cast &cast) {
    const V guard=cast.guard;
    if (std::abs(cast.block)<300) {
        const float p=bump(cast.block,300);
        ring(v,guard,up,front,.71f*p,.041f,ice);
        for (int i=0;i<6;++i) {
            const float a=i*tau/6+cast.block*.006f;
            v.spark(guard+(up*std::cos(a)+front*std::sin(a))*(.71f*p),.127f*p,sun);
        }
    }
    landingDust(v,cast.hero[Warrior],cast.sword.age-293,cast.sword.style==Sword::Dive ? 1.f : .66f);
    if (f.stage==Abyss) {
        landingDust(v,cast.foe[0],f.t-1130,2.1f);
        landingDust(v,cast.foe[0],f.age[Rush],1.28f);
    }
    if (cast.spell.hover>0) {
        const V feet=cast.hero[Sorcerer];
        const float power=cast.spell.hover;
        const V base{feet.x,.044f,feet.z};
        ring(v,base,right,front,.62f*power,.021f,ice);
        for (int i=0;i<6;++i) {
            const float a=i*tau/6+f.t*.004f;
            const auto corner=base+(right*std::cos(a)+front*std::sin(a))*(.62f*power);
            v.line(corner,corner+up*(.24f*power),.019f,ice);
        }
    }
    for (int i=0;i<f.count;++i) {
        const auto &beat=f.beats[i];
        const int age=f.t-beat.time;
        const auto kind=beat.action;
        if (kind==Trinity) {
            trinity(v,cast,age);
            continue;
        }
        if (age < -1080 || age>=940) continue;
        const V target=(kind==Fire || kind==Rush) ? guard : cast.hits[beat.rear];
        if (kind==Arrow || kind==Spell || kind==Fire) missile(v,f,beat,cast,age);
        burst(v,target,age,energy[kind],f.stage!=Abyss && (i==2 || i==6),false);
    }
}
}

void ArcadeQuest3D::render(uint16_t *pixels, uint16_t *depth, int w, int h, int ms) {
    const Fight f(std::clamp(ms,0,60000));
    Cast cast(f);
    const auto shot=camera(f);
    const bool boss=f.stage==Abyss;
    const int light=std::min(ramp(f.t,f.stage==Meadow ? 470 : 190,256),
                             boss ? ramp(60000-ms,580,256) : ramp(crossing-f.t,194,256));
    const float jolt=boss ? .022f*cast.landing*std::sin((f.t-1190)*.066f) : 0;
    View v{pixels,depth,w,h,Lens(shot.focus,shot.yaw,shot.elevation,shot.distance,
                                w,h,f.dx*.0032f,f.dy*.0032f+jolt),light,f.flash};
    Realm r=realms[f.stage];
    if (boss && f.t>finale) {
        const int dawn=ramp(f.t-finale,1940,256);
        r.sky=mix(r.sky,0x2C6090,dawn);
        r.mist=mix(r.mist,0xFFD58D,dawn);
        r.peak=mix(r.peak,0x614E84,dawn);
        r.trim=mix(r.trim,sun,dawn);
    }
    std::fill_n(depth,w*h,0);
    sky(v,r,boss && f.t<finale);
    road(v,r);
    scenery(v,r,f.stage,ms);
    for (Hero who : {Warrior,Sorcerer,Ranger}) hero(v,f,cast,who);
    monsters(v,f,cast);
    effects(v,f,cast);
}
