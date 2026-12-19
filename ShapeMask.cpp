#include "ShapeMask.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Deki2D
{

// Each shape is a signed distance: how far a point is outside the shape's
// edge, in pixels, negative inside. Coverage is that distance turned into a
// one-pixel ramp across the edge, which is what makes the edges smooth.

namespace
{

float Length(float x, float y)
{
    return std::sqrt(x * x + y * y);
}

float Clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// Distance from (px, py) to the segment a-b.
float SegmentDistance(float px, float py, float ax, float ay, float bx, float by)
{
    const float pax = px - ax;
    const float pay = py - ay;
    const float bax = bx - ax;
    const float bay = by - ay;
    const float lengthSquared = bax * bax + bay * bay;
    const float t = lengthSquared > 0.0f ? Clamp01((pax * bax + pay * bay) / lengthSquared) : 0.0f;
    return Length(pax - bax * t, pay - bay * t);
}

float RectangleDistance(float x, float y, float halfW, float halfH, float radius)
{
    const float qx = std::fabs(x) - (halfW - radius);
    const float qy = std::fabs(y) - (halfH - radius);
    const float outside = Length(std::max(qx, 0.0f), std::max(qy, 0.0f));
    const float inside = std::min(std::max(qx, qy), 0.0f);
    return outside + inside - radius;
}

float EllipseDistance(float x, float y, float halfW, float halfH)
{
    if (std::fabs(halfW - halfH) < 0.001f)
    {
        return Length(x, y) - halfW;
    }
    // A close estimate rather than the exact distance, which needs a cubic
    // solve: the ratio of the point's distance in the ellipse's own scale to
    // the gradient of that scale. Exact on the edge, which is what the
    // coverage ramp reads.
    const float k0 = Length(x / halfW, y / halfH);
    const float k1 = Length(x / (halfW * halfW), y / (halfH * halfH));
    if (k1 <= 0.0f)
    {
        return -std::min(halfW, halfH);
    }
    return k0 * (k0 - 1.0f) / k1;
}

// Distance to the triangle a-b-c, negative inside.
float TriangleDistance(float px, float py, const float* v)
{
    float best = 1e30f;
    float sign = 1.0f;
    bool inside = true;
    for (int i = 0; i < 3; ++i)
    {
        const float ax = v[i * 2];
        const float ay = v[i * 2 + 1];
        const float bx = v[((i + 1) % 3) * 2];
        const float by = v[((i + 1) % 3) * 2 + 1];
        best = std::min(best, SegmentDistance(px, py, ax, ay, bx, by));
        // The vertices run counter-clockwise, so inside is left of every edge.
        if ((bx - ax) * (py - ay) - (by - ay) * (px - ax) < 0.0f)
        {
            inside = false;
        }
    }
    if (inside)
    {
        sign = -1.0f;
    }
    return best * sign;
}

// Distance from a point to a ray from the origin along (ux, uy), a unit vector.
float RayDistance(float x, float y, float ux, float uy)
{
    const float t = x * ux + y * uy;
    if (t <= 0.0f)
    {
        return Length(x, y);
    }
    return std::fabs(x * uy - y * ux);
}

// What an arc's distance needs that is the same for every pixel, worked out
// once per mask: the trigonometry would otherwise run on each pixel.
struct ArcGeometry
{
    float halfLine = 0.0f;
    float radius = 0.0f;
    float sweep = 0.0f;
    bool fullTurn = false;
    bool empty = false;
    bool roundCaps = false;
    float u0x = 0.0f;
    float u0y = 0.0f;
    float u1x = 0.0f;
    float u1y = 0.0f;
    // Squared distances from the centre between which a pixel can be
    // covered. Caps sit on the ring's middle line, so they stay inside too.
    float coverMin2 = -1.0f;
    float coverMax2 = 0.0f;
};

ArcGeometry MakeArcGeometry(const ShapeMaskParams& p, float lineWidth)
{
    ArcGeometry g;
    g.halfLine = lineWidth * 0.5f;
    g.radius = std::max(0.0f, std::min(p.width, p.height) * 0.5f - g.halfLine);
    g.roundCaps = p.roundCaps;

    // Coverage is 0 from half a pixel outside the edge; a whole pixel leaves room.
    const float coverMin = g.radius - g.halfLine - 1.0f;
    const float coverMax = g.radius + g.halfLine + 1.0f;
    g.coverMin2 = coverMin > 0.0f ? coverMin * coverMin : -1.0f;
    g.coverMax2 = coverMax * coverMax;

    float sweep = p.endAngle - p.startAngle;
    if (sweep >= kTwoPi - 1e-4f || sweep <= -kTwoPi + 1e-4f)
    {
        g.fullTurn = true;
        return g;
    }
    sweep = std::fmod(sweep, kTwoPi);
    if (sweep < 0.0f)
    {
        sweep += kTwoPi;
    }
    if (sweep <= 0.0f)
    {
        g.empty = true;
        return g;
    }
    g.sweep = sweep;
    g.u0x = std::cos(p.startAngle);
    g.u0y = std::sin(p.startAngle);
    g.u1x = std::cos(p.startAngle + sweep);
    g.u1y = std::sin(p.startAngle + sweep);
    return g;
}

float ArcDistance(const ArcGeometry& g, float x, float y)
{
    if (g.empty)
    {
        return 1e30f;
    }
    const float ring = std::fabs(Length(x, y) - g.radius) - g.halfLine;
    if (g.fullTurn)
    {
        return ring;
    }

    // Inside the angle range, worked out with cross products instead of
    // atan2 on every pixel. A sweep over half a turn is the complement of a
    // wedge under half a turn.
    const float c0 = g.u0x * y - g.u0y * x;  // > 0: counter-clockwise of the start
    const float c1 = x * g.u1y - y * g.u1x;  // > 0: clockwise of the end
    const bool within = g.sweep <= kTwoPi * 0.5f ? (c0 >= 0.0f && c1 >= 0.0f) : !(c0 < 0.0f && c1 < 0.0f);

    if (g.roundCaps)
    {
        if (within)
        {
            return ring;
        }
        const float cap0 = Length(x - g.u0x * g.radius, y - g.u0y * g.radius);
        const float cap1 = Length(x - g.u1x * g.radius, y - g.u1y * g.radius);
        return std::min(cap0, cap1) - g.halfLine;
    }

    const float toRays = std::min(RayDistance(x, y, g.u0x, g.u0y), RayDistance(x, y, g.u1x, g.u1y));
    return std::max(ring, within ? -toRays : toRays);
}

// What an arc's mask needs beyond its geometry, worked out once per mask.
struct ArcBake
{
    ArcGeometry g;
    float halfW = 0.0f;
    float halfH = 0.0f;
    // Round caps: outside the angles, a pixel is covered only within a cap's
    // reach of its centre. Outside both boxes its distance is over a pixel,
    // its coverage 0, so the two square roots are not taken there.
    bool capBoxes = false;
    float reach = 0.0f;
    float c0x = 0.0f, c0y = 0.0f, c1x = 0.0f, c1y = 0.0f;
    // Within the angles, a pixel half a pixel or more inside both edges of
    // the line is covered whole: most of a thick ring, found from its squared
    // distance alone. A hair narrower than that, so a pixel the square root
    // would put on the edge still takes it. (Square ends cut the ring too, so
    // only a full turn or round caps.)
    bool fullBand = false;
    float fullMin2 = 0.0f;
    float fullMax2 = 0.0f;
};

ArcBake MakeArcBake(const ShapeMaskParams& p, int32_t w, int32_t h)
{
    ArcBake b;
    const float line = p.lineWidth > 0.0f ? p.lineWidth : DefaultShapeLineWidth(p);
    b.g = MakeArcGeometry(p, line);
    const ArcGeometry& g = b.g;
    b.halfW = static_cast<float>(w) * 0.5f;
    b.halfH = static_cast<float>(h) * 0.5f;
    b.capBoxes = g.roundCaps && !g.fullTurn && !g.empty;
    b.reach = g.halfLine + 1.0f;
    b.c0x = g.u0x * g.radius;
    b.c0y = g.u0y * g.radius;
    b.c1x = g.u1x * g.radius;
    b.c1y = g.u1y * g.radius;
    const float fullIn = g.radius - g.halfLine + 0.5f + 1e-3f;
    const float fullOut = g.radius + g.halfLine - 0.5f - 1e-3f;
    b.fullBand = (g.fullTurn || g.roundCaps) && !g.empty && fullOut > std::max(fullIn, 0.0f);
    b.fullMin2 = fullIn > 0.0f ? fullIn * fullIn : 0.0f;
    b.fullMax2 = fullOut * fullOut;
    return b;
}

// One pixel of an arc's mask, at (x, y) from its centre, y up.
inline uint8_t ArcPixel(const ArcBake& b, float x, float y)
{
    const ArcGeometry& g = b.g;
    const float r2 = x * x + y * y;
    if (g.empty || r2 < g.coverMin2 || r2 > g.coverMax2)
    {
        return 0;
    }
    bool within = true;
    if (!g.fullTurn)
    {
        const float c0 = g.u0x * y - g.u0y * x;
        const float c1 = x * g.u1y - y * g.u1x;
        within = g.sweep <= kTwoPi * 0.5f ? (c0 >= 0.0f && c1 >= 0.0f) : !(c0 < 0.0f && c1 < 0.0f);
    }
    if (b.capBoxes && !within &&
        !((std::fabs(x - b.c0x) <= b.reach && std::fabs(y - b.c0y) <= b.reach) ||
          (std::fabs(x - b.c1x) <= b.reach && std::fabs(y - b.c1y) <= b.reach)))
    {
        // off the arc and far from its caps
        return 0;
    }
    if (b.fullBand && within && r2 >= b.fullMin2 && r2 <= b.fullMax2)
    {
        return 255;
    }
    return static_cast<uint8_t>(Clamp01(0.5f - ArcDistance(g, x, y)) * 255.0f + 0.5f);
}

// An arc's mask, row 0 at the top. Pixels off the ring are skipped without a
// square root, and they are most of the mask.
void BakeArcMask(uint8_t* mask, int32_t w, int32_t h, int32_t stride, const ShapeMaskParams& p)
{
    const ArcBake b = MakeArcBake(p, w, h);
    const ArcGeometry& g = b.g;
    const float halfW = b.halfW;
    // The pixels of [from, to) of a row that the ring may cover, the rest 0.
    auto span = [&](uint8_t* row, float y, int32_t from, int32_t to)
    {
        for (int32_t i = std::max<int32_t>(from, 0); i < std::min(to, w); ++i)
        {
            row[i] = ArcPixel(b, (static_cast<float>(i) + 0.5f) - halfW, y);
        }
    };
    for (int32_t j = 0; j < h; ++j)
    {
        uint8_t* row = mask + static_cast<size_t>(j) * stride;
        std::memset(row, 0, static_cast<size_t>(w));
        const float y = b.halfH - (static_cast<float>(j) + 0.5f);
        const float y2 = y * y;
        if (g.empty || y2 > g.coverMax2)
        {
            continue;
        }
        // Only the ring's two stretches of the row, found from the circles
        // around it and a pixel wider each way: ArcPixel still decides each
        // pixel, so the mask is the same as testing every one.
        const float outer = std::sqrt(g.coverMax2 - y2);
        const int32_t left = static_cast<int32_t>(std::floor(halfW - outer - 0.5f)) - 1;
        const int32_t right = static_cast<int32_t>(std::ceil(halfW + outer - 0.5f)) + 2;
        if (g.coverMin2 > y2)
        {
            const float inner = std::sqrt(g.coverMin2 - y2);
            const int32_t holeLeft = static_cast<int32_t>(std::ceil(halfW - inner - 0.5f)) + 1;
            const int32_t holeRight = static_cast<int32_t>(std::floor(halfW + inner - 0.5f)) - 1;
            if (holeLeft < holeRight)
            {
                span(row, y, left, holeLeft);
                span(row, y, holeRight, right);
                continue;
            }
        }
        span(row, y, left, right);
    }
}

// The box, from the centre with y up, of what an end of a round-capped arc
// changes as it turns from direction (ax, ay) to (bx, by), a quarter turn at
// most: the ring between the two, and the cap at each. False when it turned
// further.
bool GrowByTurnedEnd(const ArcBake& b, float ax, float ay, float bx, float by, float& minX, float& minY,
                     float& maxX, float& maxY)
{
    if (ax == bx && ay == by)
    {
        return true;
    }
    const float cross = ax * by - ay * bx;
    const float dot = ax * bx + ay * by;
    if (dot < 0.0f)
    {
        return false;
    }
    auto add = [&](float x, float y)
    {
        minX = std::min(minX, x);
        minY = std::min(minY, y);
        maxX = std::max(maxX, x);
        maxY = std::max(maxY, y);
    };
    const ArcGeometry& g = b.g;
    const float outer = std::sqrt(g.coverMax2);
    const float inner = g.coverMin2 > 0.0f ? std::sqrt(g.coverMin2) : 0.0f;
    auto addEnd = [&](float ux, float uy)
    {
        add(ux * outer, uy * outer);
        add(ux * inner, uy * inner);
        add(ux * g.radius - b.reach, uy * g.radius - b.reach);
        add(ux * g.radius + b.reach, uy * g.radius + b.reach);
    };
    addEnd(ax, ay);
    addEnd(bx, by);
    // The ring bulges past both ends where the turn passes an axis.
    const float axes[4][2] = { { 1.0f, 0.0f }, { 0.0f, 1.0f }, { -1.0f, 0.0f }, { 0.0f, -1.0f } };
    for (const auto& a : axes)
    {
        const float fromA = ax * a[1] - ay * a[0];
        const float toB = a[0] * by - a[1] * bx;
        if (cross >= 0.0f ? (fromA >= 0.0f && toB >= 0.0f) : (fromA <= 0.0f && toB <= 0.0f))
        {
            add(a[0] * outer, a[1] * outer);
        }
    }
    return true;
}

}

bool RebakeArcMask(uint8_t* mask, int32_t w, int32_t h, int32_t stride, const ShapeMaskParams& was,
                   const ShapeMaskParams& now)
{
    if (!mask || w <= 0 || h <= 0 || stride < w || was.kind != ShapeKind::Arc || now.kind != ShapeKind::Arc ||
        !was.roundCaps || !now.roundCaps || was.width != now.width || was.height != now.height ||
        was.lineWidth != now.lineWidth)
    {
        return false;
    }
    const ArcBake old = MakeArcBake(was, w, h);
    const ArcBake b = MakeArcBake(now, w, h);
    // An end that passed the other (the sweep wrapping through nothing or a
    // whole turn) turns the whole arc over.
    if (old.g.fullTurn || old.g.empty || b.g.fullTurn || b.g.empty ||
        std::fabs(b.g.sweep - old.g.sweep) > kTwoPi * 0.5f)
    {
        return false;
    }
    // A box for each end: one around both would take in everything between
    // them, most of the mask for a long arc, when both turned (or one only
    // by the last bit of its direction, as an end worked out again may).
    struct Box
    {
        float minX = 1e30f, minY = 1e30f, maxX = -1e30f, maxY = -1e30f;
    };
    Box boxes[2];
    if (!GrowByTurnedEnd(b, old.g.u0x, old.g.u0y, b.g.u0x, b.g.u0y, boxes[0].minX, boxes[0].minY, boxes[0].maxX,
                         boxes[0].maxY) ||
        !GrowByTurnedEnd(b, old.g.u1x, old.g.u1y, b.g.u1x, b.g.u1y, boxes[1].minX, boxes[1].minY, boxes[1].maxX,
                         boxes[1].maxY))
    {
        return false;
    }
    // Over half a turn, a pixel is between the ends when it is past either
    // one; under, past both. Going from one to the other (or close to it), the
    // pixels opposite what an end turned through may change too.
    constexpr float kHalf = kTwoPi * 0.5f;
    if ((old.g.sweep <= kHalf) != (b.g.sweep <= kHalf) || std::fabs(old.g.sweep - kHalf) < 0.05f ||
        std::fabs(b.g.sweep - kHalf) < 0.05f)
    {
        // Rare (an arc passing half a turn): one box for all of it.
        Box& all = boxes[0];
        all.minX = std::min(all.minX, boxes[1].minX);
        all.minY = std::min(all.minY, boxes[1].minY);
        all.maxX = std::max(all.maxX, boxes[1].maxX);
        all.maxY = std::max(all.maxY, boxes[1].maxY);
        boxes[1] = Box{};
        if (!GrowByTurnedEnd(b, -old.g.u0x, -old.g.u0y, -b.g.u0x, -b.g.u0y, all.minX, all.minY, all.maxX,
                             all.maxY) ||
            !GrowByTurnedEnd(b, -old.g.u1x, -old.g.u1y, -b.g.u1x, -b.g.u1y, all.minX, all.minY, all.maxX, all.maxY))
        {
            return false;
        }
    }
    for (const Box& box : boxes)
    {
        if (box.minX > box.maxX)
        {
            // this end did not move
            continue;
        }
        // Pixel centres in the box, and one more each way.
        const int32_t i0 = std::max<int32_t>(0, static_cast<int32_t>(std::floor(b.halfW + box.minX - 0.5f)) - 1);
        const int32_t i1 = std::min<int32_t>(w - 1, static_cast<int32_t>(std::ceil(b.halfW + box.maxX - 0.5f)) + 1);
        const int32_t j0 = std::max<int32_t>(0, static_cast<int32_t>(std::floor(b.halfH - box.maxY - 0.5f)) - 1);
        const int32_t j1 = std::min<int32_t>(h - 1, static_cast<int32_t>(std::ceil(b.halfH - box.minY - 0.5f)) + 1);
        for (int32_t j = j0; j <= j1; ++j)
        {
            uint8_t* row = mask + static_cast<size_t>(j) * stride;
            const float y = b.halfH - (static_cast<float>(j) + 0.5f);
            for (int32_t i = i0; i <= i1; ++i)
            {
                row[i] = ArcPixel(b, (static_cast<float>(i) + 0.5f) - b.halfW, y);
            }
        }
    }
    return true;
}

namespace
{

float CheckDistance(const ShapeMaskParams& p, float x, float y, float lineWidth)
{
    // The tick in a unit box, scaled evenly so it keeps its shape.
    const float s = std::min(p.width, p.height);
    const float ax = -0.36f * s;
    const float ay = 0.02f * s;
    const float bx = -0.12f * s;
    const float by = -0.24f * s;
    const float cx = 0.36f * s;
    const float cy = 0.26f * s;
    const float d = std::min(SegmentDistance(x, y, ax, ay, bx, by), SegmentDistance(x, y, bx, by, cx, cy));
    return d - lineWidth * 0.5f;
}

float ShapeDistance(const ShapeMaskParams& p, float x, float y)
{
    const float halfW = p.width * 0.5f;
    const float halfH = p.height * 0.5f;
    float d = 1e30f;
    switch (p.kind)
    {
        case ShapeKind::Rectangle:
        {
            const float radius = std::max(0.0f, std::min(p.cornerRadius, std::min(halfW, halfH)));
            d = RectangleDistance(x, y, halfW, halfH, radius);
            break;
        }
        case ShapeKind::Ellipse: d = EllipseDistance(x, y, halfW, halfH); break;
        case ShapeKind::Triangle:
        {
            // Counter-clockwise, pointing down; the others are this turned.
            float v[6] = { 0.0f, -halfH, halfW, halfH, -halfW, halfH };
            if (p.direction == ShapeDirection::Up)
            {
                const float up[6] = { 0.0f, halfH, -halfW, -halfH, halfW, -halfH };
                std::memcpy(v, up, sizeof(v));
            }
            else if (p.direction == ShapeDirection::Left)
            {
                const float left[6] = { -halfW, 0.0f, halfW, -halfH, halfW, halfH };
                std::memcpy(v, left, sizeof(v));
            }
            else if (p.direction == ShapeDirection::Right)
            {
                const float right[6] = { halfW, 0.0f, -halfW, halfH, -halfW, -halfH };
                std::memcpy(v, right, sizeof(v));
            }
            d = TriangleDistance(x, y, v);
            break;
        }
        case ShapeKind::Arc:
        {
            const float line = p.lineWidth > 0.0f ? p.lineWidth : DefaultShapeLineWidth(p);
            return ArcDistance(MakeArcGeometry(p, line), x, y);
        }
        case ShapeKind::Check:
        {
            const float line = p.lineWidth > 0.0f ? p.lineWidth : DefaultShapeLineWidth(p);
            return CheckDistance(p, x, y, line);
        }
        case ShapeKind::Custom: return 1e30f;
    }

    // An outline: the band lineWidth deep inside the edge.
    if (p.lineWidth > 0.0f)
    {
        const float half = p.lineWidth * 0.5f;
        d = std::fabs(d + half) - half;
    }
    return d;
}

}  // namespace

float DefaultShapeLineWidth(const ShapeMaskParams& params)
{
    const float scale = params.kind == ShapeKind::Check ? 0.14f : 0.12f;
    return std::max(1.0f, std::min(params.width, params.height) * scale);
}

float ShapeCoverage(const ShapeMaskParams& params, float x, float y)
{
    return Clamp01(0.5f - ShapeDistance(params, x, y));
}

bool BakeShapeMask(uint8_t* mask, int32_t w, int32_t h, int32_t stride, const ShapeMaskParams& params)
{
    if (!mask || w <= 0 || h <= 0 || stride < w)
    {
        return false;
    }
    if (params.kind == ShapeKind::Custom)
    {
        return true;
    }
    if (params.kind == ShapeKind::Arc)
    {
        BakeArcMask(mask, w, h, stride, params);
        return true;
    }

    // Rectangles and ellipses are the same mirrored left to right and top
    // to bottom, so a quarter is worked out and copied to the rest.
    const bool mirrored = params.kind == ShapeKind::Rectangle || params.kind == ShapeKind::Ellipse;
    const int32_t cols = mirrored ? (w + 1) / 2 : w;
    const int32_t rows = mirrored ? (h + 1) / 2 : h;
    const float halfW = static_cast<float>(w) * 0.5f;
    const float halfH = static_cast<float>(h) * 0.5f;

    // A rectangle: past its corner, its side's line and half a pixel, a row
    // is one value, what its distance from the top or bottom edge gives. Only
    // the columns before that are worked out one by one: a bar remade every
    // frame it grows, or a wide button that gives when pressed, is a few
    // columns and a fill.
    int32_t plainFrom = cols;
    if (params.kind == ShapeKind::Rectangle)
    {
        const float corner = std::min(params.cornerRadius, std::min(params.width, params.height) * 0.5f);
        const float inside = std::max(corner, std::max(params.lineWidth, 0.0f) + 0.5f);
        // The first column whose centre is at least that far inside.
        const float edge = halfW - params.width * 0.5f + inside;
        plainFrom = std::min(cols, std::max<int32_t>(0, static_cast<int32_t>(std::ceil(edge - 0.5f)) + 1));
    }

    // A filled circle: a pixel half a pixel or more inside its edge is
    // solid, one as far outside is clear, and which it is shows from its
    // distance squared. Only the ring between is worked out, a square root
    // each: a circle remade every frame it grows is mostly the other two.
    const bool disc = params.kind == ShapeKind::Ellipse && params.lineWidth <= 0.0f &&
                      std::fabs(params.width * 0.5f - params.height * 0.5f) < 0.001f;
    const float radius = params.width * 0.5f;
    const float solidWithin = radius > 0.5f ? (radius - 0.5f) * (radius - 0.5f) : -1.0f;
    const float clearFrom = (radius + 0.5f) * (radius + 0.5f);

    for (int32_t j = 0; j < rows; ++j)
    {
        uint8_t* row = mask + static_cast<size_t>(j) * stride;
        const float y = halfH - (static_cast<float>(j) + 0.5f);
        if (plainFrom < cols)
        {
            const float x = (static_cast<float>(plainFrom) + 0.5f) - halfW;
            std::memset(row + plainFrom, static_cast<uint8_t>(ShapeCoverage(params, x, y) * 255.0f + 0.5f),
                        static_cast<size_t>(w - 2 * plainFrom));
        }
        for (int32_t i = 0; i < std::min(cols, plainFrom); ++i)
        {
            const float x = (static_cast<float>(i) + 0.5f) - halfW;
            if (disc)
            {
                const float squared = x * x + y * y;
                if (squared <= solidWithin || squared >= clearFrom)
                {
                    row[i] = squared <= solidWithin ? 255 : 0;
                    continue;
                }
            }
            row[i] = static_cast<uint8_t>(ShapeCoverage(params, x, y) * 255.0f + 0.5f);
        }
        if (mirrored)
        {
            for (int32_t i = std::max(cols, w - plainFrom); i < w; ++i)
            {
                row[i] = row[w - 1 - i];
            }
        }
    }
    if (mirrored)
    {
        for (int32_t j = rows; j < h; ++j)
        {
            std::memcpy(mask + static_cast<size_t>(j) * stride, mask + static_cast<size_t>(h - 1 - j) * stride, w);
        }
    }
    return true;
}

}  // namespace Deki2D
