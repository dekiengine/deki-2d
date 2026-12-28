// Which way a ScrollComponent's content moves under a drag: with the finger,
// in both directions, through the InputCollider the scroll listens to.
//
// The two directions place their items with opposite signs (world Y is up, so
// a vertical list stacks its items downward at -centre; a horizontal one
// stacks them rightward at +centre), so one drag sign for both moved a
// horizontal list against the finger. Momentum is built from the same drag
// deltas, so a flick that goes the wrong way is the same bug.
//
// The list starts to follow only once the finger has moved past the drag
// threshold, and from where it is then: the distance before that is touch
// slop, and applying it made every swipe start with a jump.

#include <gtest/gtest.h>

#include "ClipComponent.h"
#include "ScrollComponent.h"
#include "ScrollElement.h"
#include "deki-input/InputCollider.h"
#include "deki-input/InputDispatch.h"
#include "deki-rendering/RendererComponent.h"

#include <deki/Object.h>
#include <deki/reflection/ComponentFactory.h>

#include <string>

using namespace Deki2D;

namespace
{

constexpr float kViewport = 10.0f;  // a 10 m square viewport and hit box
constexpr float kItem = 4.0f;       // five 4 m items: 20 m of content, 10 m of travel
constexpr float kTolerance = 1e-4f;
// Drag()'s first step confirms the drag (the threshold is 0.625 m) and is not
// applied, so a drag moves the list this much less than the finger.
constexpr float kSlop = 1.0f;

class ScrollDrag : public ::testing::Test
{
protected:
    void SetUp() override { DekiInput::InputDispatch::ReleaseGesture(); }
    void TearDown() override { DekiInput::InputDispatch::ReleaseGesture(); }
};

// A scroll centred on the origin, its collider covering the viewport.
struct Scroll
{
    Deki::Object root{ "Scroll" };
    DekiInput::InputCollider* collider = nullptr;
    ScrollComponent* scroll = nullptr;
    Deki::Object* item = nullptr;  // the third item, in view for every drag below

    explicit Scroll(ScrollDirection direction, bool reverseDrag = false)
    {
        collider = root.AddComponent<DekiInput::InputCollider>();
        collider->width = kViewport;
        collider->height = kViewport;

        auto* clipObj = new Deki::Object("Clip");
        root.AddChild(clipObj);
        auto* clip = clipObj->AddComponent<ClipComponent>();
        clip->width = kViewport;
        clip->height = kViewport;

        for (int i = 0; i < 5; ++i)
        {
            auto* child = new Deki::Object("Item" + std::to_string(i));
            clipObj->AddChild(child);
            auto* element = child->AddComponent<ScrollElement>();
            element->width = kItem;
            element->height = kItem;
        }
        item = clipObj->GetChildren()[2];

        // ScrollComponent overloads Update (its physics step beside
        // Component's), which AddComponent<T>'s fallback entry cannot look
        // through, and this build has no reflection tables: the entry is
        // written out here instead.
        static const Deki::ComponentTypeInfo kScrollInfo =
            Deki::MakeHandWrittenTypeInfo<ScrollComponent>(/*declaresUpdate=*/true);
        scroll = new ScrollComponent();
        scroll->SetTypeInfo(&kScrollInfo);
        Deki::Internal::AttachComponent(root, scroll);
        scroll->direction = direction;
        scroll->reverseDrag = reverseDrag;
        scroll->inputCollider.Set(&root);
        scroll->Start();
    }

    bool Horizontal() const { return scroll->direction == ScrollDirection::Horizontal; }

    // The item's position along the scroll direction.
    float ItemPos() const { return Horizontal() ? item->GetX() : item->GetY(); }

    void Pointer(float along, bool down, bool move, bool up)
    {
        const float x = Horizontal() ? along : 0.0f;
        const float y = Horizontal() ? 0.0f : along;
        collider->ProcessInput(x, y, down, move, up);
    }

    // Presses at `from`, moves to `to` in 1 m steps and lifts there. The
    // first step is the slop.
    void Drag(float from, float to)
    {
        Pointer(from, true, false, false);
        const float step = (to > from) ? 1.0f : -1.0f;
        for (float at = from + step; (step > 0.0f) ? at <= to : at >= to; at += step)
        {
            Pointer(at, false, true, false);
        }
        Pointer(to, false, false, true);
    }
};

}  // namespace

TEST_F(ScrollDrag, AHorizontalListFollowsTheFinger)
{
    Scroll s(ScrollDirection::Horizontal);
    const float start = s.ItemPos();

    s.Drag(3.0f, -1.0f);  // 4 m left
    const float afterLeft = start - (4.0f - kSlop);
    EXPECT_NEAR(s.ItemPos(), afterLeft, kTolerance);

    s.Drag(-1.0f, 1.0f);  // 2 m back right
    EXPECT_NEAR(s.ItemPos(), afterLeft + (2.0f - kSlop), kTolerance);
}

TEST_F(ScrollDrag, AVerticalListFollowsTheFinger)
{
    Scroll s(ScrollDirection::Vertical);
    const float start = s.ItemPos();

    s.Drag(-3.0f, 1.0f);  // 4 m up
    const float afterUp = start + (4.0f - kSlop);
    EXPECT_NEAR(s.ItemPos(), afterUp, kTolerance);

    s.Drag(1.0f, -1.0f);  // 2 m back down
    EXPECT_NEAR(s.ItemPos(), afterUp - (2.0f - kSlop), kTolerance);
}

// From the middle of the range, so neither end's spring can move the list and
// only the momentum does.
TEST_F(ScrollDrag, AFlickKeepsGoingTheWayTheFingerWent)
{
    Scroll h(ScrollDirection::Horizontal);
    h.scroll->ScrollTo(5.0f, false);
    h.Drag(3.0f, -1.0f);
    const float hReleased = h.ItemPos();
    h.scroll->Update(1.0f / 60.0f);
    EXPECT_LT(h.ItemPos(), hReleased);

    Scroll v(ScrollDirection::Vertical);
    v.scroll->ScrollTo(5.0f, false);
    v.Drag(-3.0f, 1.0f);
    const float vReleased = v.ItemPos();
    v.scroll->Update(1.0f / 60.0f);
    EXPECT_GT(v.ItemPos(), vReleased);
}

TEST_F(ScrollDrag, ReverseDragMovesTheListAgainstTheFinger)
{
    Scroll h(ScrollDirection::Horizontal, true);
    const float hStart = h.ItemPos();
    h.Drag(-3.0f, 1.0f);  // 4 m right
    EXPECT_NEAR(h.ItemPos(), hStart - (4.0f - kSlop), kTolerance);

    Scroll v(ScrollDirection::Vertical, true);
    const float vStart = v.ItemPos();
    v.Drag(3.0f, -1.0f);  // 4 m down
    EXPECT_NEAR(v.ItemPos(), vStart + (4.0f - kSlop), kTolerance);
}

// On the device a swipe moved 10-14 px under the threshold before it
// confirmed, and the list jumped by all of it in one frame.
TEST_F(ScrollDrag, TheSlopBeforeTheDragConfirmsIsNotApplied)
{
    for (ScrollDirection direction : { ScrollDirection::Horizontal, ScrollDirection::Vertical })
    {
        Scroll s(direction);
        s.scroll->ScrollTo(5.0f, false);
        const float start = s.ItemPos();
        // The finger goes left, or up.
        const float along = s.Horizontal() ? -1.0f : 1.0f;

        s.Pointer(0.0f, true, false, false);
        for (float at : { 0.2f, 0.4f, 0.6f })  // under the 0.625 m threshold
        {
            s.Pointer(at * along, false, true, false);
            EXPECT_NEAR(s.ItemPos(), start, kTolerance);
        }

        s.Pointer(1.5f * along, false, true, false);  // confirms
        EXPECT_NEAR(s.ItemPos(), start, kTolerance);

        s.Pointer(2.5f * along, false, true, false);  // only this metre applies
        EXPECT_NEAR(s.ItemPos(), start + along, kTolerance);
        s.Pointer(2.5f * along, false, false, true);
    }
}

// A list that uses its rows again binds a row only as it comes in. Binding
// each one at every step cost a frame whenever a row went by.
TEST_F(ScrollDrag, ARowInViewKeepsItsSlot)
{
    Deki::Object root{ "Scroll" };
    auto* clipObj = new Deki::Object("Clip");
    root.AddChild(clipObj);
    auto* clip = clipObj->AddComponent<ClipComponent>();
    clip->width = kViewport;
    clip->height = kViewport;
    for (const char* name : { "Template", "Slot0", "Slot1", "Slot2", "Slot3", "Slot4", "Slot5", "Slot6", "Slot7" })
    {
        auto* child = new Deki::Object(name);
        clipObj->AddChild(child);
        auto* element = child->AddComponent<ScrollElement>();
        element->width = kItem;
        element->height = kItem;
    }
    static const Deki::ComponentTypeInfo kScrollInfo =
        Deki::MakeHandWrittenTypeInfo<ScrollComponent>(/*declaresUpdate=*/true);
    auto* list = new ScrollComponent();
    list->SetTypeInfo(&kScrollInfo);
    Deki::Internal::AttachComponent(root, list);
    list->mode = ScrollMode::Template;
    int bound = 0;
    list->SetOnBindItem([&bound](Deki::Object*, int32_t) { ++bound; });
    list->SetItemCount(40);
    const int slots = list->GetSlotCount();
    ASSERT_GT(slots, 2);

    list->ScrollTo(kItem * 5.0f, false);
    Deki::Object* row = nullptr;
    for (int s = 0; s < slots; ++s)
    {
        row = list->GetSlotItemIndex(s) == 6 ? list->GetSlotObject(s) : row;
    }
    ASSERT_NE(row, nullptr);
    const float before = row->GetY();
    bound = 0;
    list->ScrollTo(kItem * 6.0f, false);
    EXPECT_EQ(bound, 1);
    EXPECT_NEAR(row->GetY(), before + kItem, kTolerance);

    // Each item is in one slot, at any place
    for (int s = 0; s < slots; ++s)
    {
        for (int t = s + 1; t < slots; ++t)
        {
            EXPECT_NE(list->GetSlotItemIndex(s), list->GetSlotItemIndex(t));
        }
    }

    // Once the screen's density is known, rows move by whole pixels: each is
    // drawn the same at every step. The list's own position keeps its
    // fractions.
    DekiRendering::SetCurrentDrawView({ 16.0f, 1024, 600 });
    const float part = kItem * 6.0f + 0.4f / 16.0f;
    list->ScrollTo(part, false);
    EXPECT_FLOAT_EQ(list->GetScrollPosition(), part);
    EXPECT_FLOAT_EQ(row->GetY(), before + kItem);
    list->ScrollTo(part + 0.3f / 16.0f, false);
    EXPECT_FLOAT_EQ(row->GetY(), before + kItem + 1.0f / 16.0f);
    // So fine that it rounds nothing off, for the tests after this one
    DekiRendering::SetCurrentDrawView({ 1.0e5f, 1024, 600 });
    DekiRendering::SetCurrentDrawView({});

    // A list that ends up empty shows none of the rows it had
    list->SetItemCount(0);
    for (int t = 0; t < slots; ++t)
    {
        EXPECT_FALSE(list->GetSlotObject(t)->IsActive()) << t;
    }
    list->SetItemCount(3);
    list->ScrollTo(0.0f, false);
    EXPECT_TRUE(list->GetSlotObject(0)->IsActive());
}

// A step of the wheel moves a quarter of the 10 m viewport, and glides there.
TEST_F(ScrollDrag, TheWheelScrollsAndStepsAddUp)
{
    for (ScrollDirection direction : { ScrollDirection::Vertical, ScrollDirection::Horizontal })
    {
        Scroll s(direction);
        const auto glide = [&s]
        {
            for (int i = 0; i < 60; ++i)
            {
                s.scroll->Update(1.0f / 60.0f);
            }
        };
        // Already at the top: whatever is around it may have the turn.
        EXPECT_FALSE(s.collider->ProcessWheel(0.0f, 0.0f, 1.0f));

        EXPECT_TRUE(s.collider->ProcessWheel(0.0f, 0.0f, -1.0f));
        s.scroll->Update(1.0f / 60.0f);
        EXPECT_GT(s.scroll->GetScrollPosition(), 0.0f);
        EXPECT_LT(s.scroll->GetScrollPosition(), 2.5f);
        // Turned again while it still moves.
        EXPECT_TRUE(s.collider->ProcessWheel(0.0f, 0.0f, -1.0f));
        glide();
        EXPECT_NEAR(s.scroll->GetScrollPosition(), 5.0f, kTolerance);

        // To the end, 10 m along, and no further.
        EXPECT_TRUE(s.collider->ProcessWheel(0.0f, 0.0f, -9.0f));
        glide();
        EXPECT_NEAR(s.scroll->GetScrollPosition(), 10.0f, kTolerance);
        EXPECT_FALSE(s.collider->ProcessWheel(0.0f, 0.0f, -1.0f));

        EXPECT_TRUE(s.collider->ProcessWheel(0.0f, 0.0f, 0.5f));
        glide();
        EXPECT_NEAR(s.scroll->GetScrollPosition(), 8.75f, kTolerance);

        // Not over it.
        EXPECT_FALSE(s.collider->ProcessWheel(6.0f, 0.0f, 1.0f));
    }
}

TEST_F(ScrollDrag, AHeldListIgnoresTheWheel)
{
    Scroll s(ScrollDirection::Vertical);
    s.Pointer(0.0f, true, false, false);
    EXPECT_TRUE(s.collider->ProcessWheel(0.0f, 0.0f, -1.0f));
    s.Pointer(0.0f, false, false, true);
    s.scroll->Update(1.0f / 60.0f);
    EXPECT_NEAR(s.scroll->GetScrollPosition(), 0.0f, kTolerance);
}
