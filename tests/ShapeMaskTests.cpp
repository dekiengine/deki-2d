// What a ShapeComponent's coverage mask holds: solid inside, clear outside,
// a smooth edge between, and only the angles an arc covers. The UI widgets
// draw every track, knob and ring with it, so a wrong pixel here is a wrong
// pixel on every slider.
//
// And that the component bakes only when the geometry changes, into memory
// it keeps: a bar's fill changes size every frame of a drag.

#include <gtest/gtest.h>

#include "ShapeComponent.h"
#include "ShapeMask.h"

#include <deki/Engine.h>
#include <deki/Object.h>

#include <cmath>
#include <utility>
#include <vector>

using namespace Deki2D;

namespace
{

constexpr float kPi = 3.14159265f;

std::vector<uint8_t> Bake(const ShapeMaskParams& p, int32_t w, int32_t h)
{
    std::vector<uint8_t> mask(static_cast<size_t>(w) * h, 7);
    EXPECT_TRUE(BakeShapeMask(mask.data(), w, h, w, p));
    return mask;
}

ShapeMaskParams Params(ShapeKind kind, float w, float h)
{
    ShapeMaskParams p;
    p.kind = kind;
    p.width = w;
    p.height = h;
    return p;
}

uint8_t At(const std::vector<uint8_t>& mask, int32_t w, int32_t x, int32_t y)
{
    return mask[static_cast<size_t>(y) * w + x];
}

}  // namespace

TEST(ShapeMask, SquareCornersFillEveryPixel)
{
    const auto mask = Bake(Params(ShapeKind::Rectangle, 20, 10), 20, 10);
    for (uint8_t v : mask)
    {
        EXPECT_EQ(v, 255);
    }
}

TEST(ShapeMask, RoundedCornersAreClearAndTheMiddleSolid)
{
    ShapeMaskParams p = Params(ShapeKind::Rectangle, 20, 20);
    p.cornerRadius = 8.0f;
    const auto mask = Bake(p, 20, 20);
    EXPECT_EQ(At(mask, 20, 0, 0), 0);
    EXPECT_EQ(At(mask, 20, 19, 0), 0);
    EXPECT_EQ(At(mask, 20, 0, 19), 0);
    EXPECT_EQ(At(mask, 20, 19, 19), 0);
    EXPECT_EQ(At(mask, 20, 10, 10), 255);
    // Straight edges between the corners stay solid.
    EXPECT_EQ(At(mask, 20, 10, 0), 255);
    EXPECT_EQ(At(mask, 20, 0, 10), 255);
}

TEST(ShapeMask, CircleCoversItsArea)
{
    const int32_t size = 40;
    const auto mask = Bake(Params(ShapeKind::Ellipse, size, size), size, size);
    double covered = 0.0;
    for (uint8_t v : mask)
    {
        covered += v / 255.0;
    }
    const double expected = kPi * 20.0 * 20.0;
    EXPECT_NEAR(covered, expected, expected * 0.01);
}

TEST(ShapeMask, EdgesAreSmooth)
{
    // A circle's edge pixels sit between solid and clear.
    const auto mask = Bake(Params(ShapeKind::Ellipse, 31, 31), 31, 31);
    int partial = 0;
    for (uint8_t v : mask)
    {
        if (v > 0 && v < 255)
        {
            ++partial;
        }
    }
    EXPECT_GT(partial, 40);
}

TEST(ShapeMask, MirroredHalvesMatchOnOddSizes)
{
    // Rectangles and ellipses bake a quarter and mirror it; an odd size has a
    // middle row and column that must not be copied twice.
    const int32_t w = 9;
    const int32_t h = 7;
    ShapeMaskParams p = Params(ShapeKind::Ellipse, w, h);
    const auto mask = Bake(p, w, h);
    const float halfW = w * 0.5f;
    const float halfH = h * 0.5f;
    for (int32_t y = 0; y < h; ++y)
    {
        for (int32_t x = 0; x < w; ++x)
        {
            const float cover = ShapeCoverage(p, (x + 0.5f) - halfW, halfH - (y + 0.5f));
            EXPECT_EQ(At(mask, w, x, y), static_cast<uint8_t>(cover * 255.0f + 0.5f)) << x << "," << y;
        }
    }
}

// A rectangle's rows are filled past its corners, not worked out pixel by
// pixel: the same mask as if they were.
TEST(ShapeMask, RectangleMaskIsCoverageAtEveryPixel)
{
    const float sizes[][2] = { { 60, 24 }, { 61, 25 }, { 40.5f, 17.25f }, { 12, 40 }, { 9, 9 }, { 3, 2 }, { 1, 1 } };
    for (const auto& size : sizes)
    {
        for (float radius : { 0.0f, 0.3f, 1.0f, 4.5f, 8.0f, 100.0f })
        {
            for (float line : { 0.0f, 0.5f, 1.0f, 2.5f, 30.0f })
            {
                ShapeMaskParams p = Params(ShapeKind::Rectangle, size[0], size[1]);
                p.cornerRadius = radius;
                p.lineWidth = line;
                for (int32_t pad : { 0, 1, 2 })
                {
                    const int32_t w = static_cast<int32_t>(std::ceil(size[0])) + pad;
                    const int32_t h = static_cast<int32_t>(std::ceil(size[1])) + pad;
                    const auto mask = Bake(p, w, h);
                    int wrong = 0;
                    for (int32_t y = 0; y < (h + 1) / 2; ++y)
                    {
                        for (int32_t x = 0; x < w; ++x)
                        {
                            const int32_t quarter = std::min(x, w - 1 - x);
                            const float want =
                                ShapeCoverage(p, static_cast<float>(quarter) + 0.5f - static_cast<float>(w) * 0.5f,
                                              static_cast<float>(h) * 0.5f - (static_cast<float>(y) + 0.5f));
                            const int off = At(mask, w, x, y) - static_cast<int>(want * 255.0f + 0.5f);
                            wrong += off > 1 || off < -1 || At(mask, w, x, h - 1 - y) != At(mask, w, x, y) ? 1 : 0;
                        }
                    }
                    EXPECT_EQ(wrong, 0) << size[0] << "x" << size[1] << " corner " << radius << " line " << line
                                        << " in " << w << "x" << h;
                }
            }
        }
    }
}

TEST(ShapeMask, OutlineHasAClearMiddle)
{
    ShapeMaskParams p = Params(ShapeKind::Rectangle, 20, 20);
    p.lineWidth = 2.0f;
    const auto mask = Bake(p, 20, 20);
    EXPECT_EQ(At(mask, 20, 10, 10), 0);
    EXPECT_EQ(At(mask, 20, 0, 10), 255);
    EXPECT_EQ(At(mask, 20, 1, 10), 255);
    EXPECT_EQ(At(mask, 20, 3, 10), 0);
}

TEST(ShapeMask, ArcCoversOnlyItsAngles)
{
    // A quarter from 0 (right) counter-clockwise to up: the top-right.
    ShapeMaskParams p = Params(ShapeKind::Arc, 40, 40);
    p.lineWidth = 4.0f;
    p.startAngle = 0.0f;
    p.endAngle = kPi * 0.5f;
    const auto mask = Bake(p, 40, 40);
    // On the ring's middle (radius 18) at 45 degrees (top-right) and at 225
    // degrees (bottom-left): pixel 33 and 7 are 12.5 and 13.5 from the centre.
    const int32_t d = 13;
    EXPECT_GT(At(mask, 40, 20 + d, 20 - d), 200);
    EXPECT_EQ(At(mask, 40, 20 - d, 20 + d), 0);
    // The middle of the ring is clear.
    EXPECT_EQ(At(mask, 40, 20, 20), 0);
}

TEST(ShapeMask, ArcPastHalfATurnLeavesOnlyTheGap)
{
    // Three quarters, from right round to down: everything but bottom-right.
    ShapeMaskParams p = Params(ShapeKind::Arc, 40, 40);
    p.lineWidth = 4.0f;
    p.startAngle = 0.0f;
    p.endAngle = kPi * 1.5f;
    const auto mask = Bake(p, 40, 40);
    const int32_t d = 13;                          // on the ring's middle, as above
    EXPECT_GT(At(mask, 40, 20 + d, 20 - d), 200);  // top-right
    EXPECT_GT(At(mask, 40, 20 - d, 20 - d), 200);  // top-left
    EXPECT_GT(At(mask, 40, 20 - d, 20 + d), 200);  // bottom-left
    EXPECT_EQ(At(mask, 40, 20 + d, 20 + d), 0);    // bottom-right
}

TEST(ShapeMask, RoundCapsReachPastTheEnds)
{
    ShapeMaskParams p = Params(ShapeKind::Arc, 40, 40);
    p.lineWidth = 6.0f;
    p.startAngle = 0.0f;
    p.endAngle = kPi * 0.5f;
    // Just below the start (right, on the ring), past the square end.
    const float x = 17.0f;
    const float y = -2.0f;
    EXPECT_LT(ShapeCoverage(p, x, y), 0.01f);
    p.roundCaps = true;
    EXPECT_GT(ShapeCoverage(p, x, y), 0.9f);
}

// An arc's mask, which visits only the ring's stretch of each row, holds for
// every pixel what ShapeCoverage gives there, at odd and even sizes, thin and
// thick, under and over half a turn, a full turn, round caps or square.
// A dial moving: each rebake from the value before must leave the mask byte
// for byte what a whole bake of the new value makes, whichever way the ends
// turn, and over many steps, as a dragged dial does.
TEST(ShapeMask, ArcRebakeMatchesAWholeBake)
{
    struct Case
    {
        int32_t w;
        int32_t h;
        float line;
    };
    for (const Case c : { Case{ 48, 48, 6.0f }, Case{ 61, 37, 0.0f }, Case{ 120, 120, 14.0f } })
    {
        ShapeMaskParams was = Params(ShapeKind::Arc, static_cast<float>(c.w), static_cast<float>(c.h));
        was.lineWidth = c.line;
        was.roundCaps = true;
        was.startAngle = 1.25f * kPi;
        was.endAngle = 1.4f * kPi;
        std::vector<uint8_t> mask = Bake(was, c.w, c.h);

        // Up the dial, back down, then both ends turning together.
        std::vector<std::pair<float, float>> steps;
        for (int i = 1; i <= 30; ++i)
        {
            steps.emplace_back(1.25f * kPi, 1.4f * kPi + 0.05f * static_cast<float>(i));
        }
        for (int i = 29; i >= 10; --i)
        {
            steps.emplace_back(1.25f * kPi, 1.4f * kPi + 0.05f * static_cast<float>(i) - 0.013f);
        }
        for (int i = 1; i <= 10; ++i)
        {
            const float turn = 0.07f * static_cast<float>(i);
            steps.emplace_back(1.25f * kPi + turn, 1.4f * kPi + 0.487f + turn);
        }

        int rebaked = 0;
        for (const auto& [start, end] : steps)
        {
            ShapeMaskParams now = was;
            now.startAngle = start;
            now.endAngle = end;
            if (RebakeArcMask(mask.data(), c.w, c.h, c.w, was, now))
            {
                ++rebaked;
            }
            else
            {
                mask = Bake(now, c.w, c.h);
            }
            const std::vector<uint8_t> whole = Bake(now, c.w, c.h);
            int differ = 0;
            for (size_t i = 0; i < whole.size(); ++i)
            {
                differ += mask[i] != whole[i] ? 1 : 0;
            }
            ASSERT_EQ(differ, 0) << c.w << "x" << c.h << " line " << c.line << ", start " << start << " end "
                                 << end;
            was = now;
        }
        // Small turns are what it is for: they must not all fall back.
        EXPECT_GT(rebaked, static_cast<int>(steps.size()) / 2);
    }
}

// What it refuses it leaves alone: square ends, and an end turned a quarter
// turn or more, bake whole.
TEST(ShapeMask, ArcRebakeRefusesAndWritesNothing)
{
    ShapeMaskParams was = Params(ShapeKind::Arc, 40, 40);
    was.roundCaps = true;
    was.startAngle = 0.0f;
    was.endAngle = 1.0f;
    const std::vector<uint8_t> before = Bake(was, 40, 40);

    ShapeMaskParams far = was;
    far.endAngle = 1.0f + 0.5f * kPi;
    std::vector<uint8_t> mask = before;
    EXPECT_FALSE(RebakeArcMask(mask.data(), 40, 40, 40, was, far));
    EXPECT_EQ(mask, before);

    ShapeMaskParams square = was;
    square.roundCaps = false;
    ShapeMaskParams squareNow = square;
    squareNow.endAngle = 1.05f;
    EXPECT_FALSE(RebakeArcMask(mask.data(), 40, 40, 40, square, squareNow));
    EXPECT_EQ(mask, before);
}

TEST(ShapeMask, ArcMaskIsCoverageAtEveryPixel)
{
    struct Case
    {
        int32_t w, h;
        float line, start, end;
        bool caps;
    };
    const Case cases[] = {
        { 40, 40, 4.0f, 0.0f, kPi * 0.5f, false },  { 41, 39, 3.0f, 0.3f, kPi * 1.7f, true },
        { 148, 148, 12.0f, -kPi * 1.25f, kPi * 0.25f, true }, { 148, 148, 12.0f, 0.0f, 2.0f * kPi, false },
        { 9, 9, 0.0f, 1.0f, 2.5f, true },           { 64, 30, 20.0f, -0.5f, kPi, false },
        { 33, 33, 15.0f, 0.0f, 0.01f, true },       { 120, 120, 1.0f, 2.0f, 6.0f, false },
    };
    for (const Case& c : cases)
    {
        ShapeMaskParams p = Params(ShapeKind::Arc, static_cast<float>(c.w), static_cast<float>(c.h));
        p.lineWidth = c.line;
        p.startAngle = c.start;
        p.endAngle = c.end;
        p.roundCaps = c.caps;
        const auto mask = Bake(p, c.w, c.h);
        const float halfW = c.w * 0.5f, halfH = c.h * 0.5f;
        int wrong = 0;
        for (int32_t y = 0; y < c.h; ++y)
        {
            for (int32_t x = 0; x < c.w; ++x)
            {
                const float cover = ShapeCoverage(p, (x + 0.5f) - halfW, halfH - (y + 0.5f));
                const auto want = static_cast<uint8_t>(cover * 255.0f + 0.5f);
                wrong += At(mask, c.w, x, y) != want ? 1 : 0;
            }
        }
        EXPECT_EQ(wrong, 0) << c.w << "x" << c.h << " line " << c.line << " from " << c.start << " to " << c.end;
    }
}

TEST(ShapeMask, ACircleIsCoverageAtEveryPixel)
{
    // A filled circle of any size, in a mask of any size around it (a shape
    // that grows is baked at each size in a mask of whole pixels): what is
    // decided without working out a pixel's distance is what that gives.
    for (int step = 0; step <= 400; ++step)
    {
        const float size = 0.4f + static_cast<float>(step) * 0.173f;
        const int32_t w = static_cast<int32_t>(size) + 4 + (step & 1);
        const ShapeMaskParams p = Params(ShapeKind::Ellipse, size, size);
        const auto mask = Bake(p, w, w);
        const float half = w * 0.5f;
        int wrong = 0;
        for (int32_t y = 0; y < w; ++y)
        {
            for (int32_t x = 0; x < w; ++x)
            {
                const float cover = ShapeCoverage(p, (x + 0.5f) - half, half - (y + 0.5f));
                const auto want = static_cast<uint8_t>(cover * 255.0f + 0.5f);
                wrong += At(mask, w, x, y) != want ? 1 : 0;
            }
        }
        EXPECT_EQ(wrong, 0) << "a circle " << size << " across in " << w << "x" << w;
    }
}

TEST(ShapeMask, TrianglePointsTheWayAsked)
{
    ShapeMaskParams p = Params(ShapeKind::Triangle, 20, 10);
    const auto down = Bake(p, 20, 10);
    EXPECT_GT(At(down, 20, 10, 1), 200);  // wide at the top
    EXPECT_EQ(At(down, 20, 0, 9), 0);     // narrow at the bottom
    EXPECT_EQ(At(down, 20, 19, 9), 0);

    p.direction = ShapeDirection::Up;
    const auto up = Bake(p, 20, 10);
    EXPECT_GT(At(up, 20, 10, 8), 200);
    EXPECT_EQ(At(up, 20, 0, 0), 0);
}

TEST(ShapeMask, CustomLeavesTheMaskAlone)
{
    const auto mask = Bake(Params(ShapeKind::Custom, 4, 4), 4, 4);
    for (uint8_t v : mask)
    {
        EXPECT_EQ(v, 7);
    }
}

TEST(ShapeComponent, BakesOnlyWhenTheGeometryChanges)
{
    Deki::Object obj("Shape");
    auto* shape = obj.AddComponent<ShapeComponent>();
    shape->width = 4.0f;
    shape->height = 2.0f;
    shape->cornerRadius = 1.0f;

    QuadBlit::Source src;
    float px = 0;
    float py = 0;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
    uint32_t first = 0;
    shape->GetContentVersion(first);
    const uint8_t* pixels = src.pixels;
    EXPECT_EQ(src.bytesPerPixel, 1);

    // A colour change is a tint, not a bake.
    shape->color = Deki::Color(10, 20, 30, 200);
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
    uint32_t second = 0;
    shape->GetContentVersion(second);
    EXPECT_EQ(first, second);
    EXPECT_EQ(r, 10);
    EXPECT_EQ(g, 20);
    EXPECT_EQ(b, 30);
    EXPECT_EQ(a, 200);

    // A smaller shape bakes again into the same memory.
    shape->width = 3.0f;
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
    uint32_t third = 0;
    shape->GetContentVersion(third);
    EXPECT_NE(second, third);
    EXPECT_EQ(src.pixels, pixels);
    // The same memory, new pixels: a GPU drawing it must upload them again.
    EXPECT_NE(third, 0u);
    EXPECT_EQ(src.revision, third);
    const float ppm = Deki::EngineSettings::Global().pixelsPerMeter;
    // Drawn at the scale it was baked at, with an empty margin around it.
    EXPECT_FLOAT_EQ(src.pixelsPerMeter, ppm);
    EXPECT_GE(src.width, static_cast<int32_t>(std::ceil(3.0f * ppm)) + 4);
}

TEST(ShapeComponent, AFillGrowingWiderKeepsItsHeight)
{
    Deki::Object obj("Fill");
    auto* shape = obj.AddComponent<ShapeComponent>();
    shape->height = 0.5f;
    shape->cornerRadius = 0.25f;

    QuadBlit::Source src;
    float px = 0;
    float py = 0;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
    const float ppm = Deki::EngineSettings::Global().pixelsPerMeter;
    int32_t height = -1;
    // A slider's fill, a fraction of a pixel wider each step: its scale and
    // height must not move, or it is drawn a pixel taller and shorter.
    for (int i = 1; i <= 40; ++i)
    {
        shape->width = 1.0f + static_cast<float>(i) * 0.037f;
        ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
        EXPECT_FLOAT_EQ(src.pixelsPerMeter, ppm) << "step " << i;
        if (height < 0)
        {
            height = src.height;
        }
        EXPECT_EQ(src.height, height) << "step " << i;
    }
}

TEST(ShapeComponent, EdgesAreNotCutByTheMask)
{
    Deki::Object obj("Shape");
    auto* shape = obj.AddComponent<ShapeComponent>();
    shape->kind = ShapeKind::Ellipse;
    shape->width = 2.0f;
    shape->height = 2.0f;

    QuadBlit::Source src;
    float px = 0;
    float py = 0;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));

    // The outermost rows and columns are empty, so the soft edge fits whole
    // wherever the shape lands between pixels.
    for (int32_t i = 0; i < src.width; ++i)
    {
        EXPECT_EQ(src.pixels[i], 0) << "top, column " << i;
        EXPECT_EQ(src.pixels[static_cast<size_t>(src.height - 1) * src.stride + i], 0) << "bottom, column " << i;
    }
    for (int32_t j = 0; j < src.height; ++j)
    {
        EXPECT_EQ(src.pixels[static_cast<size_t>(j) * src.stride], 0) << "left, row " << j;
        EXPECT_EQ(src.pixels[static_cast<size_t>(j) * src.stride + src.width - 1], 0) << "right, row " << j;
    }
}

TEST(ShapeComponent, CustomMaskDrawsWhatCodeWrote)
{
    Deki::Object obj("Shape");
    auto* shape = obj.AddComponent<ShapeComponent>();
    shape->kind = ShapeKind::Custom;
    shape->width = 2.0f;
    shape->height = 1.0f;

    QuadBlit::Source src;
    float px = 0;
    float py = 0;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
    EXPECT_FALSE(shape->RenderContent(&obj, src, px, py, r, g, b, a));

    uint8_t* mask = shape->BeginCustomMask(8, 4);
    ASSERT_NE(mask, nullptr);
    EXPECT_EQ(mask[5], 0);
    mask[5] = 255;
    shape->EndCustomMask();
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
    EXPECT_EQ(src.width, 8);
    EXPECT_EQ(src.height, 4);
    EXPECT_EQ(src.pixels[5], 255);
    EXPECT_FLOAT_EQ(src.pixelsPerMeter, 4.0f);
}

// A filled shape says where each row of its mask is solid, so the renderer
// fills it without reading it: every pixel it names is, and none beside it.
// A line, an arc and a custom mask say nothing.
TEST(ShapeComponent, SaysWhereItsRowsAreSolid)
{
    Deki::Object obj("Shape");
    auto* shape = obj.AddComponent<ShapeComponent>();
    QuadBlit::Source src;
    float px = 0;
    float py = 0;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
    for (ShapeKind kind : { ShapeKind::Rectangle, ShapeKind::Ellipse, ShapeKind::Triangle })
    {
        for (float corner : { 0.0f, 0.4f, 1.0f })
        {
            for (float height : { 2.0f, 3.3f, 0.06f })
            {
                shape->kind = kind;
                shape->width = 4.1f;
                shape->height = height;
                shape->cornerRadius = corner;
                ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
                ASSERT_NE(src.alphaRowSpans, nullptr);
                for (int32_t y = 0; y < src.height; ++y)
                {
                    const int32_t from = src.alphaRowSpans[y * 2], to = src.alphaRowSpans[y * 2 + 1];
                    for (int32_t x = 0; x < src.width; ++x)
                    {
                        const bool solid = src.pixels[static_cast<size_t>(y) * src.stride + x] == 255;
                        ASSERT_EQ(solid, x >= from && x < to)
                            << "kind " << static_cast<int>(kind) << " corner " << corner << " height " << height
                            << " at " << x << "," << y;
                    }
                }
            }
        }
    }
    shape->kind = ShapeKind::Rectangle;
    shape->lineWidth = 0.1f;
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
    EXPECT_EQ(src.alphaRowSpans, nullptr);
    shape->kind = ShapeKind::Arc;
    shape->lineWidth = 0.0f;
    ASSERT_TRUE(shape->RenderContent(&obj, src, px, py, r, g, b, a));
    EXPECT_EQ(src.alphaRowSpans, nullptr);
}
