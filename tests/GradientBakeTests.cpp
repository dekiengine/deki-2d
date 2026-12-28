// The gradient bake.
//
// RenderToBuffer reuses the last pixel's colour and fills runs instead of
// working every pixel out from scratch. These pin it to the bake worked out
// pixel by pixel, for every type, tiling and dither, at the art's size and
// bigger and smaller than it; and check the one-column and one-row strips a
// gradient along an axis is baked as.

#include <gtest/gtest.h>

#include <GradientComponent.h>
#include "PixelFormat.h"
#include "QuadBlit.h"
#include "RendererComponent.h"

#include <deki/Engine.h>
#include <deki/Object.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace Deki2D;

namespace
{

const uint8_t kBayer2[4] = { 0, 2, 3, 1 };
const uint8_t kBayer4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

// The bake worked out every pixel on its own. Only the 2x2 and 4x4
// dithers are here, which is enough to reach every branch.
std::vector<uint8_t> PixelByPixel(const GradientComponent& g, int32_t outW, int32_t outH, int32_t artW, int32_t artH,
                                  int32_t ditherArt, bool rgb888)
{
    const float ppm = Deki::EngineSettings::Global().pixelsPerMeter;
    float cosA = cosf(g.angle);
    float sinA = sinf(g.angle);
    // A whole number of right angles is drawn exactly straight.
    if (std::fabs(cosA) < 1e-6f)
    {
        cosA = 0.0f;
        sinA = sinA < 0.0f ? -1.0f : 1.0f;
    }
    else if (std::fabs(sinA) < 1e-6f)
    {
        sinA = 0.0f;
        cosA = cosA < 0.0f ? -1.0f : 1.0f;
    }
    const int32_t tileWPx = static_cast<int32_t>(g.tileWidth * ppm);
    const int32_t tileHPx = static_cast<int32_t>(g.tileHeight * ppm);
    const int32_t tw = tileWPx > 0 ? tileWPx : artW;
    const int32_t th = tileHPx > 0 ? tileHPx : artH;
    const bool ditherOnArt = outW >= artW && outH >= artH;
    const int32_t outCell =
        std::max<int32_t>(1, static_cast<int32_t>(std::lround(static_cast<double>(ditherArt) * outW / artW)));

    auto position = [&](float nx, float ny) -> float
    {
        switch (g.gradientType)
        {
            case GradientType::Linear:
            {
                const float p = nx * cosA + ny * sinA;
                const float lo = std::min(0.0f, cosA) + std::min(0.0f, sinA);
                const float hi = std::max(0.0f, cosA) + std::max(0.0f, sinA);
                return std::clamp((p - lo) / (hi - lo), 0.0f, 1.0f);
            }
            case GradientType::Radial:
            {
                const float dx = nx - g.centerX;
                const float dy = ny - g.centerY;
                return std::clamp(sqrtf(dx * dx + dy * dy) / g.radius, 0.0f, 1.0f);
            }
            case GradientType::Conical:
            {
                const float a = atan2f(ny - g.centerY, nx - g.centerX) + 3.14159265358979323846;
                return a / (2.0f * 3.14159265358979323846);
            }
        }
        return nx;
    };

    auto blend = [&](float p) -> Deki::Color
    {
        const int n = g.stopCount;
        p = std::clamp(p, 0.0f, 1.0f);
        if (n == 1 || p <= g.stops[0].position)
        {
            return g.stops[0].color;
        }
        if (p >= g.stops[n - 1].position)
        {
            return g.stops[n - 1].color;
        }
        for (int i = 0; i < n - 1; i++)
        {
            if (p >= g.stops[i].position && p <= g.stops[i + 1].position)
            {
                const float t = (p - g.stops[i].position) / (g.stops[i + 1].position - g.stops[i].position);
                const Deki::Color& a = g.stops[i].color;
                const Deki::Color& b = g.stops[i + 1].color;
                return Deki::Color(static_cast<uint8_t>(a.r + t * (b.r - a.r)),
                                   static_cast<uint8_t>(a.g + t * (b.g - a.g)),
                                   static_cast<uint8_t>(a.b + t * (b.b - a.b)));
            }
        }
        return Deki::Color(0, 0, 0);
    };

    auto pick = [&](float p, float threshold) -> Deki::Color
    {
        const int n = g.stopCount;
        if (n == 1 || p < g.stops[0].position)
        {
            return g.stops[0].color;
        }
        if (p >= g.stops[n - 1].position)
        {
            return g.stops[n - 1].color;
        }
        for (int i = 0; i < n - 1; i++)
        {
            if (p >= g.stops[i].position && p < g.stops[i + 1].position)
            {
                const float range = g.stops[i + 1].position - g.stops[i].position;
                const float t = range > 0.0f ? (p - g.stops[i].position) / range : 0.0f;
                return t >= threshold ? g.stops[i + 1].color : g.stops[i].color;
            }
        }
        return Deki::Color(0, 0, 0);
    };

    auto norm = [&](int32_t i, int32_t full, int32_t tile, bool tiled) -> float
    {
        if (g.tileMode == GradientTileMode::Mirror)
        {
            const int32_t t = i % (tile * 2);
            return t < tile ? static_cast<float>(t) / tile : 1.0f - static_cast<float>(t - tile) / tile;
        }
        return tiled ? static_cast<float>(i % tile) / tile : static_cast<float>(i) / full;
    };
    const bool across = g.tileMode == GradientTileMode::Horizontal || g.tileMode == GradientTileMode::Both;
    const bool down = g.tileMode == GradientTileMode::Vertical || g.tileMode == GradientTileMode::Both;

    const size_t bpp = rgb888 ? 3 : 2;
    std::vector<uint8_t> out(static_cast<size_t>(outW) * outH * bpp);
    for (int32_t oy = 0; oy < outH; oy++)
    {
        const int32_t y = static_cast<int32_t>((static_cast<int64_t>(oy) * artH) / outH);
        const int32_t cellY = ditherOnArt ? y / ditherArt : oy / outCell;
        for (int32_t ox = 0; ox < outW; ox++)
        {
            const int32_t x = static_cast<int32_t>((static_cast<int64_t>(ox) * artW) / outW);
            const float p = position(norm(x, artW, tw, across), norm(y, artH, th, down));
            Deki::Color c;
            if (g.ditherMode == GradientDitherMode::None)
            {
                c = blend(p);
            }
            else
            {
                const int32_t cellX = ditherOnArt ? x / ditherArt : ox / outCell;
                const float threshold = g.ditherMode == GradientDitherMode::Ordered2x2
                                            ? kBayer2[(cellY & 1) * 2 + (cellX & 1)] / 4.0f
                                            : kBayer4[(cellY & 3) * 4 + (cellX & 3)] / 16.0f;
                c = pick(p, threshold);
            }
            uint8_t* to = &out[(static_cast<size_t>(oy) * outW + ox) * bpp];
            if (rgb888)
            {
                to[0] = c.r;
                to[1] = c.g;
                to[2] = c.b;
                continue;
            }
            const uint16_t rgb = DekiPixel::ToMemory565(((c.r >> 3) << 11) | ((c.g >> 2) << 5) | (c.b >> 3));
            std::memcpy(to, &rgb, 2);
        }
    }
    return out;
}

void SetThreeStops(GradientComponent& g)
{
    g.stopCount = 3;
    g.stop1Position = 0.1f;
    g.stop1Color = Deki::Color(250, 40, 10);
    g.stop2Position = 0.55f;
    g.stop2Color = Deki::Color(20, 200, 90);
    g.stop3Position = 0.9f;
    g.stop3Color = Deki::Color(30, 60, 240);
}

// Bakes `g` at every size and dither cell below and compares each with the
// pixel-by-pixel bake.
void ExpectSameAsPixelByPixel(GradientComponent& g)
{
    struct Size
    {
        int32_t outW, outH, artW, artH;
    };
    // At the art's size, a whole-number upscale, an uneven one, and smaller.
    const Size sizes[] = { { 96, 64, 96, 64 }, { 192, 128, 96, 64 }, { 131, 77, 96, 64 }, { 41, 29, 96, 64 } };
    for (const Size& s : sizes)
    {
        for (int32_t ditherArt : { 1, 2, 4 })
        {
            for (bool rgb888 : { false, true })
            {
                std::vector<uint8_t> baked(static_cast<size_t>(s.outW) * s.outH * (rgb888 ? 3 : 2), 0xAD);
                ASSERT_TRUE(g.RenderToBuffer(baked.data(), s.outW, s.outH, s.artW, s.artH, ditherArt, rgb888));
                // RenderToBuffer copies the stopN properties into stops[] first.
                const std::vector<uint8_t> expected =
                    PixelByPixel(g, s.outW, s.outH, s.artW, s.artH, ditherArt, rgb888);
                ASSERT_EQ(baked, expected) << s.outW << "x" << s.outH << " from " << s.artW << "x" << s.artH
                                           << ", dither cell " << ditherArt << (rgb888 ? ", RGB888" : ", RGB565");
            }
        }
    }
}

}  // namespace

TEST(GradientBake, LinearAtEveryAngle)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);
    for (float angle : { 0.0f, 0.4f, 1.5707963705062866f, 2.5f, 3.14159265f, -1.2f })
    {
        g.SetLinearGradient(angle);
        for (GradientDitherMode d :
             { GradientDitherMode::None, GradientDitherMode::Ordered2x2, GradientDitherMode::Ordered4x4 })
        {
            g.SetDithering(d);
            ExpectSameAsPixelByPixel(g);
        }
    }
}

TEST(GradientBake, RadialAndConical)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);
    g.SetRadialGradient(0.3f, 0.6f, 0.7f);
    for (GradientType type : { GradientType::Radial, GradientType::Conical })
    {
        g.SetGradientType(type);
        for (GradientDitherMode d : { GradientDitherMode::None, GradientDitherMode::Ordered4x4 })
        {
            g.SetDithering(d);
            ExpectSameAsPixelByPixel(g);
        }
    }
}

TEST(GradientBake, EveryTiling)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);
    g.SetLinearGradient(0.7f);
    const float tile = 25.0f / Deki::EngineSettings::Global().pixelsPerMeter;  // 25 art pixels
    for (GradientTileMode mode :
         { GradientTileMode::Horizontal, GradientTileMode::Vertical, GradientTileMode::Both, GradientTileMode::Mirror })
    {
        g.SetTiling(mode, tile, tile * 0.6f);
        for (GradientDitherMode d : { GradientDitherMode::None, GradientDitherMode::Ordered2x2 })
        {
            g.SetDithering(d);
            ExpectSameAsPixelByPixel(g);
        }
    }
}

// The demo's background: two stops, straight down, no dither.
TEST(GradientBake, TwoStopsStraightDown)
{
    GradientComponent g(48.0f, 24.0f);
    g.stop1Position = 0.0f;
    g.stop1Color = Deki::Color(18, 24, 48);
    g.stop2Position = 1.0f;
    g.stop2Color = Deki::Color(70, 40, 110);
    g.SetLinearGradient(1.5707963705062866f);
    g.SetDithering(GradientDitherMode::None);
    ExpectSameAsPixelByPixel(g);
}

namespace
{

struct Straight
{
    bool across, down;
};

// FindStraightAxes for `g` at 96x64, checked against the full bake: what it
// says is one colour is, and its strip holds the full bake's colours.
Straight ExpectStripsMatch(GradientComponent& g, bool rgb888)
{
    const size_t bpp = rgb888 ? 3 : 2;
    const int32_t w = 96;
    const int32_t h = 64;
    Straight s{ false, false };
    g.FindStraightAxes(w, h, s.across, s.down, rgb888);

    std::vector<uint8_t> whole(static_cast<size_t>(w) * h * bpp);
    EXPECT_TRUE(g.RenderToBuffer(whole.data(), w, h, w, h, 1, rgb888));
    auto same = [&](int32_t x, int32_t y, const std::vector<uint8_t>& strip, int32_t at)
    { return std::memcmp(&whole[(static_cast<size_t>(y) * w + x) * bpp], &strip[at * bpp], bpp) == 0; };
    if (s.across)
    {
        std::vector<uint8_t> column(h * bpp);
        EXPECT_TRUE(g.RenderToBuffer(column.data(), 1, h, w, h, 1, rgb888));
        for (int32_t y = 0; y < h; y++)
        {
            for (int32_t x = 0; x < w; x++)
            {
                EXPECT_TRUE(same(x, y, column, y)) << "row " << y << " column " << x;
            }
        }
    }
    if (s.down)
    {
        std::vector<uint8_t> row(w * bpp);
        EXPECT_TRUE(g.RenderToBuffer(row.data(), w, 1, w, h, 1, rgb888));
        for (int32_t y = 0; y < h; y++)
        {
            for (int32_t x = 0; x < w; x++)
            {
                EXPECT_TRUE(same(x, y, row, x)) << "row " << y << " column " << x;
            }
        }
    }
    return s;
}

// In both pixel formats, which have to agree on which way it is straight.
Straight ExpectStripsMatch(GradientComponent& g)
{
    const Straight s = ExpectStripsMatch(g, false);
    const Straight full = ExpectStripsMatch(g, true);
    EXPECT_EQ(s.across, full.across);
    EXPECT_EQ(s.down, full.down);
    return s;
}

}  // namespace

TEST(GradientStrip, StraightDownIsOneColumn)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);
    g.SetDithering(GradientDitherMode::None);
    for (float angle : { 1.5707963705062866f, -1.5707963705062866f })
    {
        g.SetLinearGradient(angle);
        const Straight s = ExpectStripsMatch(g);
        EXPECT_TRUE(s.across) << "angle " << angle;
        EXPECT_FALSE(s.down) << "angle " << angle;
    }
}

TEST(GradientStrip, StraightAcrossIsOneRow)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);
    g.SetDithering(GradientDitherMode::None);
    for (float angle : { 0.0f, 3.14159265f })
    {
        g.SetLinearGradient(angle);
        const Straight s = ExpectStripsMatch(g);
        EXPECT_TRUE(s.down) << "angle " << angle;
        EXPECT_FALSE(s.across) << "angle " << angle;
    }
}

TEST(GradientStrip, TiledAndMirroredStayStraight)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);
    g.SetDithering(GradientDitherMode::None);
    g.SetLinearGradient(1.5707963705062866f);
    const float tile = 25.0f / Deki::EngineSettings::Global().pixelsPerMeter;
    for (GradientTileMode mode :
         { GradientTileMode::Horizontal, GradientTileMode::Vertical, GradientTileMode::Both, GradientTileMode::Mirror })
    {
        g.SetTiling(mode, tile, tile * 0.6f);
        EXPECT_TRUE(ExpectStripsMatch(g).across) << "tile mode " << static_cast<int>(mode);
    }
}

TEST(GradientStrip, EverythingElseIsBakedWhole)
{
    GradientComponent g(6.0f, 4.0f);
    SetThreeStops(g);

    // At an angle.
    g.SetDithering(GradientDitherMode::None);
    g.SetLinearGradient(0.4f);
    Straight s = ExpectStripsMatch(g);
    EXPECT_FALSE(s.across || s.down);

    // Dithered: the pattern changes along both axes.
    g.SetLinearGradient(1.5707963705062866f);
    g.SetDithering(GradientDitherMode::Ordered4x4);
    s = ExpectStripsMatch(g);
    EXPECT_FALSE(s.across || s.down);

    // Radial.
    g.SetDithering(GradientDitherMode::None);
    g.SetRadialGradient(0.5f, 0.5f, 0.5f);
    s = ExpectStripsMatch(g);
    EXPECT_FALSE(s.across || s.down);
}

// A screen with 8 bits a channel gets every step of a dark gradient, which
// RGB565 rounds to a few wide bands; another screen's bake is not reused.
TEST(GradientFormat, FollowsTheScreen)
{
    GradientComponent g(6.0f, 4.0f);
    g.stopCount = 2;
    g.stop1Position = 0.0f;
    g.stop1Color = Deki::Color(0, 0, 0);
    g.stop2Position = 1.0f;
    g.stop2Color = Deki::Color(60, 60, 60);
    g.SetDithering(GradientDitherMode::None);
    g.SetLinearGradient(0.0f);

    Deki::Object owner("Gradient");
    auto coloursOn = [&](bool fullColour, size_t bpp)
    {
        const float ppm = Deki::EngineSettings::Global().pixelsPerMeter;
        DekiRendering::SetCurrentDrawView({ ppm, 640, 480, fullColour });
        QuadBlit::Source source;
        float pivotX, pivotY;
        uint8_t r, gr, b, a;
        EXPECT_TRUE(g.RenderContent(&owner, source, pivotX, pivotY, r, gr, b, a));
        DekiRendering::SetCurrentDrawView({});
        EXPECT_EQ(source.bytesPerPixel, static_cast<int32_t>(bpp));
        int colours = 1;
        for (int32_t x = 1; x < source.width; ++x)
        {
            colours += std::memcmp(source.pixels + x * bpp, source.pixels + (x - 1) * bpp, bpp) != 0;
        }
        return colours;
    };
    const int in16 = coloursOn(false, 2);
    const int in24 = coloursOn(true, 3);
    EXPECT_LE(in16, 16);
    EXPECT_GE(in24, 50);
    EXPECT_EQ(coloursOn(false, 2), in16);
}
