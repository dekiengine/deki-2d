// A round button that grows and shrinks on a card (a pencil that bounces),
// between pixels: every frame redrawn where it changed matches one drawn
// whole, so no edge of a bigger circle is left behind and none is cut.

#include <gtest/gtest.h>

#include <PixelFormat.h>
#include <ShapeComponent.h>
#include <deki/Object.h>
#include <deki/Scene.h>
#include "deki-rendering/CameraComponent.h"
#include "deki-rendering/DirtyRegion.h"
#include "deki-rendering/Standard2DRenderer.h"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace Deki2D;
using namespace DekiRendering;

namespace
{
constexpr int kW = 96, kH = 72;

const Deki::ComponentTypeInfo kShapeInfo =
    Deki::MakeHandWrittenTypeInfo<ShapeComponent, RendererComponent>(/*declaresUpdate=*/false);

struct Board
{
    Deki::Scene scene;
    CameraComponent* camera = nullptr;
    Deki::Object* pencil = nullptr;
    Standard2DRenderer renderer;

    Board(float x, float y)
    {
        auto* camObj = new Deki::Object("Camera");
        camera = camObj->AddComponent<CameraComponent>();
        // 16 px/m on 96 x 72
        camera->orthoHeight = 2.25f;
        camera->clearColor = Deki::Color(20, 60, 110);
        scene.AddObject(camObj);
        AddShape(nullptr, "Card", 0.0f, 0.0f, 4.5f, 3.5f, 0.375f, ShapeKind::Rectangle, Deki::Color(40, 70, 95), 1);
        pencil = new Deki::Object("Pencil");
        pencil->SetX(x);
        pencil->SetY(y);
        scene.AddObject(pencil);
        AddShape(pencil, "Circle", 0.0f, 0.0f, 2.5f, 2.5f, 0.0f, ShapeKind::Ellipse, Deki::Color(80, 220, 240), 2);
    }

    void AddShape(Deki::Object* parent, const char* name, float x, float y, float w, float h, float corner,
                  ShapeKind kind, Deki::Color c, int order)
    {
        auto* o = new Deki::Object(name);
        o->SetX(x);
        o->SetY(y);
        if (parent)
        {
            parent->AddChild(o);
        }
        else
        {
            scene.AddObject(o);
        }
        auto* s = o->AddComponent<ShapeComponent>();
        s->SetTypeInfo(&kShapeInfo);
        s->kind = kind;
        s->width = w;
        s->height = h;
        s->cornerRadius = corner;
        s->color = c;
        s->sortingOrder = order;
    }

    void Clear(std::vector<uint8_t>& frame, const Deki::Rect& r) const
    {
        const uint16_t c = DekiPixel::PackRGB565(camera->clearColor.r, camera->clearColor.g, camera->clearColor.b);
        for (int y = r.top; y < r.bottom; ++y)
        {
            for (int x = r.left; x < r.right; ++x)
            {
                DekiPixel::Store565(&frame[(static_cast<size_t>(y) * kW + x) * 2], c);
            }
        }
    }

    std::vector<uint8_t> Whole()
    {
        std::vector<uint8_t> frame(static_cast<size_t>(kW) * kH * 2);
        Clear(frame, Deki::Rect{ 0, 0, kW, kH });
        RenderContext ctx{ camera, frame.data(), kW, kH, Deki::ColorFormat::RGB565 };
        renderer.Render(&scene, ctx);
        return frame;
    }

    // Drawn into `frame` only where something changed, as a panel that keeps
    // its last frame and redraws the changes into it.
    void Changes(std::vector<uint8_t>& frame, uint32_t id)
    {
        RenderContext ctx{ camera, frame.data(), kW, kH, Deki::ColorFormat::RGB565 };
        ctx.contentFrame = id;
        DirtyRegion changed;
        ASSERT_TRUE(renderer.FindChanges(&scene, ctx, changed));
        if (changed.IsFull())
        {
            frame = Whole();
            return;
        }
        if (recorded)
        {
            // As a panel drawing strips on two cores: the frame drawn in one
            // walk, and only the changed rows, whole, sent on.
            std::vector<uint8_t> walk(frame.size());
            Clear(walk, Deki::Rect{ 0, 0, kW, kH });
            RenderContext w{ camera, walk.data(), kW, kH, Deki::ColorFormat::RGB565 };
            renderer.Render(&scene, w);
            for (const Deki::Rect& part : changed.Rects())
            {
                const size_t at = static_cast<size_t>(part.top) * kW * 2;
                std::copy(walk.begin() + at, walk.begin() + at + static_cast<size_t>(part.Height()) * kW * 2,
                          frame.begin() + at);
            }
            return;
        }
        for (const Deki::Rect& part : changed.Rects())
        {
            Clear(frame, part);
            RenderContext p = ctx;
            p.redraw = part;
            renderer.Render(&scene, p);
        }
    }
    bool recorded = false;
};

int Differences(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
{
    int n = 0;
    for (size_t i = 0; i + 1 < a.size(); i += 2)
    {
        n += (a[i] != b[i] || a[i + 1] != b[i + 1]) ? 1 : 0;
    }
    return n;
}
}  // namespace

TEST(ScaledShapeRedraw, ABouncingCircleOnACardMatchesWholeFrames)
{
    // On whole pixels, and between them as a button in a laid out tile is.
    const float places[][2] = { { 0.0f, 0.0f }, { 0.37f / 16.0f, -0.61f / 16.0f }, { 0.5f / 16.0f, 0.5f / 16.0f } };
    for (int walk = 0; walk < 2; ++walk)
    for (const auto& at : places)
    {
        Board board(at[0], at[1]);
        board.recorded = walk == 1;
        Board reference(at[0], at[1]);
        std::vector<uint8_t> frame = board.Whole();
        uint32_t id = 1;
        board.Changes(frame, id++);
        board.Changes(frame, id++);
        int bad = 0;
        // Two bounces: 1 to 1.14 and back, eased, 48 frames each way.
        for (int i = 0; i < 192 && bad < 3; ++i)
        {
            const float t = static_cast<float>(i % 96) / 48.0f;
            const float p = t <= 1.0f ? t : 2.0f - t;
            const float s = 1.0f + 0.14f * (0.5f - 0.5f * std::cos(p * 3.14159265f));
            board.pencil->SetScale(s, s);
            reference.pencil->SetScale(s, s);
            board.Changes(frame, id++);
            const int diff = Differences(frame, reference.Whole());
            if (diff != 0)
            {
                ++bad;
                ADD_FAILURE() << "at " << at[0] * 16.0f << ", " << at[1] * 16.0f << " px, frame " << i << ", scale "
                              << s << ": " << diff << " pixels differ";
            }
        }
    }
}

// A circle in the middle of the view is the same on its left as on its right,
// and above as below, at every size it grows through: none of them is drawn
// a pixel narrower and off to one side.
TEST(ScaledShapeRedraw, AGrowingCircleStaysEvenOnAllSides)
{
    Board board(0.0f, 0.0f);
    int bad = 0;
    for (int i = 0; i <= 2000 && bad < 5; ++i)
    {
        const float s = 1.0f + 0.14f * static_cast<float>(i) / 2000.0f;
        board.pencil->SetScale(s, s);
        const std::vector<uint8_t> frame = board.Whole();
        int uneven = 0;
        for (int y = 0; y < kH; ++y)
        {
            for (int x = 0; x < kW / 2; ++x)
            {
                const size_t a = (static_cast<size_t>(y) * kW + x) * 2;
                const size_t across = (static_cast<size_t>(y) * kW + (kW - 1 - x)) * 2;
                const size_t under = (static_cast<size_t>(kH - 1 - y) * kW + x) * 2;
                uneven += (frame[a] != frame[across] || frame[a + 1] != frame[across + 1]) ? 1 : 0;
                uneven += (frame[a] != frame[under] || frame[a + 1] != frame[under + 1]) ? 1 : 0;
            }
        }
        if (uneven != 0)
        {
            ++bad;
            ADD_FAILURE() << "scale " << s << " (step " << i << "): " << uneven << " pixels are not mirrored";
        }
    }
}
