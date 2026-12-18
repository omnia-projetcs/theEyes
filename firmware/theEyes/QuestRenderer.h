#pragma once

#include "ArcadeCanvas.h"

namespace QuestRenderer {
using ArcadeArt::Color;
using ArcadeArt::mix;
using ArcadeArt::tau;

struct V {
    float x, y, z;
    V operator+(V v) const { return {x + v.x, y + v.y, z + v.z}; }
    V operator-(V v) const { return {x - v.x, y - v.y, z - v.z}; }
    V operator*(float s) const { return {x * s, y * s, z * s}; }
};

constexpr V up{0,1,0}, right{1,0,0}, front{0,0,1};
inline float dot(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline V cross(V a, V b) { return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
inline V unit(V a) { return a * (1.f / std::sqrt(std::max(.0000001f, dot(a, a)))); }
inline V between(V a, V b, float t) { return a + (b - a) * t; }
inline float sat(float x) { return std::clamp(x, 0.f, 1.f); }
inline float smooth(float p) { p = sat(p); return p*p*(3 - 2*p); }
inline float ease(int ms, int duration) { return smooth(ms / float(duration)); }
inline float bump(int ms, int radius) { return 1 - ease(std::abs(ms), radius); }

// Local frame for an articulated figure facing along its positive X axis.
struct Rig {
    V at, forward, side;
    float scale;

    Rig(V origin, float heading, float size = 1) : at(origin),
        forward{std::cos(heading),0,std::sin(heading)}, side{-forward.z,0,forward.x}, scale(size) {}
    V operator()(float x, float y, float z = 0) const {
        return at + (forward*x + up*y + side*z) * scale;
    }
};

struct Lens {
    V eye, look, horizontal, vertical;
    float focal, cx, cy;

    Lens(V target, float yaw, float elevation, float distance, int w, int h, float shakeX, float shakeY) {
        horizontal = {std::cos(yaw), 0, -std::sin(yaw)};
        const auto axis = cross(horizontal, up);
        look = axis * -std::cos(elevation) - up * std::sin(elevation);
        vertical = cross(horizontal, look);
        eye = target - look * distance;
        focal = h * 1.095f;
        cx = w * .5f + shakeX * h;
        cy = h * .5f + shakeY * h;
    }
};

// q is reciprocal eye-space depth. It is linear across a projected triangle.
struct Vertex { float x, y, q; };
inline float winding(Vertex a, Vertex b, Vertex c) {
    return (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
}

struct View {
    uint16_t *pixels, *depth;
    int w, h;
    Lens cam;
    int light;
    int flash;
    int highlight = 0;

    uint16_t pixel(Color rgb) const {
        if (flash) rgb = mix(rgb,0xFFF9DE,flash);
        if (light < 256)
            rgb = ((rgb & 0xFF00FF) * light >> 8 & 0xFF00FF) | ((rgb & 0xFF00) * light >> 8 & 0xFF00);
        return Board::lcdColor(rgb);
    }
    Vertex project(V p) const {
        const auto v = p - cam.eye;
        const float z = dot(cam.look,v);
        if (z <= .48f) return {0,0,0};
        const float iz = 1.f / z, f = cam.focal * iz;
        return {cam.cx + dot(cam.horizontal,v)*f, cam.cy - dot(cam.vertical,v)*f, 30000*iz};
    }
    Color lit(Color col, V n) const {
        // Blue shadows, warm key and a cold grazing highlight on steel.
        constexpr V key{-.47f,.82f,.32f};
        const float sun = dot(n,key), edge = std::abs(dot(n,cam.look));
        const int exposure = 174 + int(111*sun);
        Color base = exposure < 256 ? mix(0x12142E, col, exposure) : mix(col, 0xFFF4DC, exposure - 256);
        if (edge < .28f) base = mix(base, 0x95BEFA, int((.28f-edge)*330));
        if (sun > .91f) base = mix(base, 0xFFF1CB, int((sun-.91f)*950));
        return highlight ? mix(base, 0xFFF2B3, highlight) : base;
    }

    // Only the visible horizontal span touches PSRAM. All depth stepping
    // inside it is integer arithmetic. No triangle list or frame allocation.
    void triangle(Vertex a, Vertex b, Vertex c, Color color) const {
        if (!a.q || !b.q || !c.q) return;
        if (a.y > b.y) std::swap(a,b);
        if (a.y > c.y) std::swap(a,c);
        if (b.y > c.y) std::swap(b,c);
        if (a.y >= h || c.y <= 0 || c.y-a.y < .01f) return;
        // The same half-open pixel-centre rule on adjacent triangles avoids seams.
        const int start = std::max(0, int(a.y+.5f));
        const int end = std::min(h, int(c.y+.5f));
        if (start >= end) return;
        const float dy = 1.f / (c.y-a.y), slope = (c.x-a.x)*dy;
        const float depthSlope = (c.q-a.q)*dy;
        const float span = b.x-a.x - slope*(b.y-a.y);
        if (std::abs(span) < .02f) return;
        const float dz = (b.q-a.q - depthSlope*(b.y-a.y))/span;
        const int step = int(std::clamp(dz,-65535.f,65535.f)*256);
        const uint16_t fill = pixel(color);
        for (int half = 0; half < 2; ++half) {
            const Vertex p = half ? b : a, q = half ? c : b;
            const int split = int(b.y+.5f);
            const int from = half ? std::max(split,start) : start;
            const int to = half ? end : std::min(split,end);
            if (from >= to || q.y == p.y) continue;
            const float dx = (q.x-p.x)/(q.y-p.y);
            for (int y = from; y < to; ++y) {
                const float v = y+.5f;
                const float x = a.x+(v-a.y)*slope, u = p.x+(v-p.y)*dx;
                const int left = std::max(0,int(std::min(x,u)+.5f));
                const int last = std::min(w,int(std::max(x,u)+.5f));
                if (left >= last) continue;
                int z = int((a.q+(v-a.y)*depthSlope + (left+.5f-x)*dz)*256);
                const int stop = y*w+last;
                for (int i = y*w+left; i < stop; ++i, z += step) {
                    if ((z >> 8) > depth[i]) {
                        depth[i] = uint16_t(z >> 8);
                        pixels[i] = fill;
                    }
                }
            }
        }
    }

    void face(V a, V b, V c, Color col) const {
        triangle(project(a),project(b),project(c),col);
    }
    void quad(V a, V b, V c, V d, Color col) const {
        const auto u = project(a), v = project(b), s = project(c), t = project(d);
        triangle(u,v,s,col);
        triangle(u,s,t,col);
    }
    // Tapered polygonal bones with flat normals. Rings also form the waist,
    // crown and skirt of the figures, so joints share the same coordinates.
    void bone(V a, V b, float r, float end, Color color, int sides = 5, bool glow = false) const {
        const auto va = project(a), vb = project(b);
        if (!va.q && !vb.q) return;
        const auto axis = unit(b-a);
        V ex = unit(cross(axis,std::abs(axis.y) > .9f ? front : up));
        V ey = cross(axis,ex);
        // Cosine, sine and normal scale of a regular 4..8 sided section.
        constexpr V turns[] = {{0,1,.707107f},{.309017f,.951057f,.618034f},{.5f,.866025f,.57735f},
                               {.62349f,.781831f,.554958f},{.707107f,.707107f,.541196f}};
        const auto turn = turns[std::clamp(sides,4,8)-4];
        const float co = turn.x, si = turn.y;
        Vertex la = project(a + ex*r), lb = project(b + ex*end);
        const bool top = end > 0 && dot(axis,cam.eye-b) > 0;
        const bool bottom = r > 0 && dot(axis,cam.eye-a) < 0;
        const Color cap = glow ? color : lit(color,top ? axis : axis*-1);
        for (int i = 0; i < sides; ++i) {
            const V dir = ex*co + ey*si;
            ey = ey*co - ex*si;
            const Vertex ra = project(a + dir*r), rb = project(b + dir*end);
            // Reject the back of each closed mesh before shading and scan conversion.
            if ((r > 0 ? winding(la,ra,lb) : winding(ra,rb,lb)) < 0) {
                const Color shade = glow ? color : lit(color,(ex+dir)*turn.z);
                if (r > 0) triangle(la,ra,lb,shade);
                if (end > 0) triangle(ra,rb,lb,shade);
            }
            if (top) triangle(lb,rb,vb,cap);
            if (bottom) triangle(la,ra,va,cap);
            la = ra;
            lb = rb;
            ex = dir;
        }
    }

    // Faceted ellipsoid with a pair of hexagonal latitude rings.
    void gem(V p, float rx, float ry, float rz, Color col, bool glow = false) const {
        const auto top = project(p + up*ry), bottom = project(p - up*ry);
        if (!top.q && !bottom.q) return;
        constexpr V radial[] = {{1,0,0},{.5f,0,.866f},{-.5f,0,.866f},{-1,0,0},
                                {-.5f,0,-.866f},{.5f,0,-.866f},{1,0,0}};
        Vertex high{}, low{};
        for (int i = 0; i <= 6; ++i) {
            const V d = radial[i], offset{rx*d.x,0,rz*d.z};
            const Vertex u = project(p + offset + up*(ry*.43f));
            const Vertex v = project(p + offset - up*(ry*.43f));
            if (i) {
                const V n = (d+radial[i-1])*.57735f;
                if (winding(high,low,u)>0) {
                    const Color side = glow ? col : lit(col,n);
                    triangle(high,low,u,side);
                    triangle(low,u,v,side);
                }
                if (winding(high,u,top)>0) triangle(high,u,top,glow ? col : lit(col,n*.49f+up*.87f));
                if (winding(low,v,bottom)<0) triangle(low,v,bottom,glow ? col : lit(col,n*.49f-up*.87f));
            }
            high = u;
            low = v;
        }
    }

    // Projected luminous strokes are depth-tested like the actor meshes.
    void line(V a, V b, float radius, Color col) const {
        const auto p = project(a), q = project(b);
        if (!p.q || !q.q) return;
        const float dx = q.x-p.x, dy = q.y-p.y;
        const float f = std::max(.55f, radius * cam.focal * (p.q+q.q)/60000);
        const float scale = f / std::sqrt(std::max(.001f, dx*dx+dy*dy));
        const float x = dy*scale, y = dx*scale;
        const Vertex l{p.x-x,p.y+y,p.q+1}, r{p.x+x,p.y-y,p.q+1};
        const Vertex s{q.x-x,q.y+y,q.q+1}, t{q.x+x,q.y-y,q.q+1};
        triangle(l,r,s,col);
        triangle(r,s,t,col);
    }

    void spark(V at, float radius, Color color) const {
        const auto p = project(at);
        if (!p.q) return;
        const float r = std::max(1.f, radius*cam.focal*p.q/30000);
        if (p.x < -r || p.x >= w+r || p.y < -r || p.y >= h+r) return;
        for (int i = 0; i < 2; ++i) {
            const float x = i ? r : r*.24f, y = i ? r*.24f : r;
            Vertex a{p.x-x,p.y,p.q+3}, b{p.x,p.y-y,p.q+3};
            Vertex c{p.x+x,p.y,p.q+3}, d{p.x,p.y+y,p.q+3};
            triangle(a,b,c,color);
            triangle(a,c,d,color);
        }
    }
};
}
