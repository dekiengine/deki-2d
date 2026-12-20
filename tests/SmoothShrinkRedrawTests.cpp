// A picture drawn smaller, with a filter, is sampled the first frame it has
// that size and drawn from its averaged copy after. Where only what changed
// is drawn again, it is drawn again a frame later by itself, so the sampled
// pixels do not stay while nothing else changes.

#include <gtest/gtest.h>

#include <PixelFormat.h>
#include <Sprite.h>
#include <SpriteComponent.h>
#include <deki/Object.h>
#include <deki/Scene.h>
#include <deki/assets/Texture2D.h>
#include "deki-rendering/CameraComponent.h"
#include "deki-rendering/DirtyRegion.h"
#include "deki-rendering/QuadBlit.h"
#include "deki-rendering/Standard2DRenderer.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

using namespace Deki2D;
using namespace DekiRendering;

namespace
{
constexpr int kW = 256, kH = 192;
// More pixels than a copy made at once has (an icon's)
constexpr int kSide = 80;
using Format = Deki::Texture2D::TextureFormat;

const Deki::ComponentTypeInfo kSpriteInfo =
    Deki::MakeHandWrittenTypeInfo<SpriteComponent, RendererComponent>(/*declaresUpdate=*/false);

// Thin lines, one pixel wide, across and down: sampling drops some of them,
// averaging keeps a part of each.
std::unique_ptr<Sprite> Lines()
{
    std::vector<uint8_t> pixels;
    for (int y = 0; y < kSide; ++y)
    {
        for (int x = 0; x < kSide; ++x)
        {
            const bool line = x % 5 == 0 || y % 7 == 0;
            const uint16_t c = line ? DekiPixel::PackRGB565(240, 240, 250) : DekiPixel::PackRGB565(40, 60, 90);
            pixels.push_back(static_cast<uint8_t>(c & 0xFF));
            pixels.push_back(static_cast<uint8_t>(c >> 8));
            pixels.push_back(255);
        }
    }
    Deki::Texture2D::Header header{};
    std::memcpy(header.magic, "2DTX", 4);
    header.version = 1;
    header.width = kSide;
    header.height = kSide;
    header.format = Format::RGB565A8;
    header.dataSize = static_cast<uint32_t>(pixels.size());
    header.flags = DTEX_FLAG_HAS_ALPHA;
    std::vector<uint8_t> file(sizeof(header) + pixels.size());
    std::memcpy(file.data(), &header, sizeof(header));
    std::memcpy(file.data() + sizeof(header), pixels.data(), pixels.size());
    std::unique_ptr<Sprite> sprite(Sprite::LoadFromFileData(file.data(), file.size()));
    sprite->filter = Deki::TextureFilter::Trilinear;
    return sprite;
}

struct Wall
{
    Deki::Scene scene;
    CameraComponent* camera = nullptr;
    Deki::Object* picture = nullptr;
    Standard2DRenderer renderer;

    explicit Wall(Sprite* sprite)
    {
        auto* camObj = new Deki::Object("Camera");
        camera = camObj->AddComponent<CameraComponent>();
        // The picture at its own size on 256 x 192
        camera->orthoHeight = 12.0f;
        camera->clearColor = Deki::Color(20, 30, 45);
        scene.AddObject(camObj);
        picture = new Deki::Object("Picture");
        auto* s = picture->AddComponent<SpriteComponent>();
        s->SetTypeInfo(&kSpriteInfo);
        s->sprite = sprite;
        s->sortingOrder = 1;
        s->alphaMode = AlphaMode::Blend;
        scene.AddObject(picture);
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

    // One frame of a panel that keeps its last frame and draws only what
    // changed into it. How many parts it drew (-1: the whole frame).
    int Changes(std::vector<uint8_t>& frame, uint32_t id)
    {
        RenderContext ctx{ camera, frame.data(), kW, kH, Deki::ColorFormat::RGB565 };
        ctx.contentFrame = id;
        DirtyRegion changed;
        EXPECT_TRUE(renderer.FindChanges(&scene, ctx, changed));
        int parts = -1;
        if (changed.IsFull())
        {
            frame = Whole();
        }
        else
        {
            parts = static_cast<int>(changed.Rects().size());
            for (const Deki::Rect& part : changed.Rects())
            {
                Clear(frame, part);
                RenderContext p = ctx;
                p.redraw = part;
                renderer.Render(&scene, p);
            }
        }
        QuadBlit::NextFrame();
        return parts;
    }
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

TEST(SmoothShrinkRedraw, APictureMadeSmallerIsSmoothedAFrameLaterByItself)
{
    QuadBlit::ClearScaledCache();
    const std::unique_ptr<Sprite> lines = Lines();
    ASSERT_TRUE(lines);
    Wall wall(lines.get());
    std::vector<uint8_t> frame = wall.Whole();
    QuadBlit::NextFrame();
    uint32_t id = 1;
    wall.Changes(frame, id++);
    wall.Changes(frame, id++);
    ASSERT_EQ(wall.Changes(frame, id++), 0) << "a picture that stays as it is draws nothing";

    // Made smaller: this frame it is sampled
    wall.picture->SetScale(0.9f, 0.9f);
    ASSERT_NE(wall.Changes(frame, id++), 0);
    const std::vector<uint8_t> sampled = frame;
    // Nothing moves any more, and it is drawn again all the same
    for (int i = 0; i < 3; ++i)
    {
        wall.Changes(frame, id++);
    }
    // By now its copy is made: a whole frame shows it averaged
    const std::vector<uint8_t> smooth = wall.Whole();
    QuadBlit::NextFrame();
    ASSERT_GT(Differences(sampled, smooth), 0) << "sampling and averaging give the same pixels: nothing is tested";
    EXPECT_EQ(Differences(frame, smooth), 0) << "the sampled pixels stayed on the panel";

    // And then it rests
    wall.Changes(frame, id++);
    EXPECT_EQ(wall.Changes(frame, id++), 0);
    EXPECT_EQ(wall.Changes(frame, id++), 0);
    QuadBlit::ClearScaledCache();
}
