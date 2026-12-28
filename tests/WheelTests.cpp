// The mouse wheel and the other buttons, from the host (the editor's Play
// view) through the input system to the widget under the pointer: the
// innermost scroll takes the turn, and passes it on once it is at its end.

#include <gtest/gtest.h>

#include "ClipComponent.h"
#include "FocusSystem.h"
#include "RollerComponent.h"
#include "ScrollComponent.h"
#include "ScrollElement.h"
#include "deki-input/DekiInput.h"
#include "deki-input/DekiInputSystem.h"
#include "deki-input/InputCollider.h"
#include "deki-input/InputDispatch.h"

#include <deki/Engine.h>
#include <deki/HostMouse.h>
#include <deki/Object.h>
#include <deki/Scene.h>
#include <deki/reflection/ComponentFactory.h>

#include <string>
#include <vector>

using namespace Deki2D;

namespace
{

constexpr float kTolerance = 1e-3f;

// ScrollComponent and RollerComponent overload Update, which AddComponent
// cannot look through without reflection tables: their entries are written out.
template <typename T>
T* Attach(Deki::Object& object)
{
    static const Deki::ComponentTypeInfo kInfo = Deki::MakeHandWrittenTypeInfo<T>(/*declaresUpdate=*/true);
    T* component = new T();
    component->SetTypeInfo(&kInfo);
    Deki::Internal::AttachComponent(object, component);
    return component;
}

DekiInput::InputCollider* AddCollider(Deki::Object& object, float width, float height)
{
    auto* collider = object.AddComponent<DekiInput::InputCollider>();
    collider->width = width;
    collider->height = height;
    return collider;
}

// A scroll of `items` square items on `object`, its viewport `viewport` across.
ScrollComponent* MakeScroll(Deki::Object& object, float viewport, ScrollDirection direction,
                            const std::vector<Deki::Object*>& items, float itemSize)
{
    AddCollider(object, viewport, viewport);
    auto* clipObj = new Deki::Object("Clip");
    object.AddChild(clipObj);
    auto* clip = clipObj->AddComponent<ClipComponent>();
    clip->width = viewport;
    clip->height = viewport;
    for (Deki::Object* item : items)
    {
        clipObj->AddChild(item);
        auto* element = item->AddComponent<ScrollElement>();
        element->width = itemSize;
        element->height = itemSize;
    }
    auto* scroll = Attach<ScrollComponent>(object);
    scroll->direction = direction;
    scroll->inputCollider.Set(&object);
    scroll->Start();
    return scroll;
}

std::vector<Deki::Object*> MakeItems(int count)
{
    std::vector<Deki::Object*> items;
    for (int i = 0; i < count; ++i)
    {
        items.push_back(new Deki::Object("Item" + std::to_string(i)));
    }
    return items;
}

// A scene in the engine and the input system running, as in the Play view.
// With no camera, screen positions are world positions.
class Wheel : public ::testing::Test
{
protected:
    void SetUp() override
    {
        DekiInput::InputDispatch::ReleaseGesture();
        scene = new Deki::Scene();
        Deki::Engine::GetInstance().SetRootScene(scene, /*takeOwnership=*/false);
        input.Initialize();
    }

    void TearDown() override
    {
        // At once, not at the next frame as the engine would: its widgets must
        // not be there for the next test.
        Deki::Engine::GetInstance().SetRootScene(nullptr);
        delete scene;
        input.Shutdown();
    }

    static void Turn(int32_t x, int32_t y, float steps) { Deki::HostMouse::GetHandler().wheel(x, y, steps); }

    template <typename T>
    static void Settle(T* component)
    {
        for (int i = 0; i < 120; ++i)
        {
            component->Update(1.0f / 60.0f);
        }
    }

    Deki::Scene* scene = nullptr;
    DekiInput::DekiInputSystem input;
};

}  // namespace

TEST_F(Wheel, TheInnerListScrollsAndAtItsEndTheOneAroundIt)
{
    auto* page = new Deki::Object("Page");
    auto pageItems = MakeItems(3);
    Deki::Object* first = pageItems[0];
    ScrollComponent* outer = MakeScroll(*page, 20.0f, ScrollDirection::Vertical, pageItems, 20.0f);
    auto* listObj = new Deki::Object("List");
    first->AddChild(listObj);
    ScrollComponent* inner = MakeScroll(*listObj, 8.0f, ScrollDirection::Vertical, MakeItems(3), 4.0f);
    scene->AddObject(page);

    // Over the inner list, which has 4 m to go, 2 m a step.
    Turn(0, 0, -1.0f);
    Settle(inner);
    Turn(0, 0, -1.0f);
    Settle(inner);
    Settle(outer);
    EXPECT_NEAR(inner->GetScrollPosition(), 4.0f, kTolerance);
    EXPECT_NEAR(outer->GetScrollPosition(), 0.0f, kTolerance);

    // At its end, the page moves.
    Turn(0, 0, -1.0f);
    Settle(outer);
    EXPECT_NEAR(inner->GetScrollPosition(), 4.0f, kTolerance);
    EXPECT_NEAR(outer->GetScrollPosition(), 5.0f, kTolerance);

    // Beside the inner list only the page does.
    Turn(9, -9, 1.0f);
    Settle(outer);
    EXPECT_NEAR(outer->GetScrollPosition(), 0.0f, kTolerance);
}

TEST_F(Wheel, ASidewaysListLeavesTheWheelToThePageAroundIt)
{
    auto* page = new Deki::Object("Page");
    auto pageItems = MakeItems(3);
    Deki::Object* first = pageItems[0];
    ScrollComponent* outer = MakeScroll(*page, 20.0f, ScrollDirection::Vertical, pageItems, 20.0f);
    auto* rowObj = new Deki::Object("Row");
    first->AddChild(rowObj);
    ScrollComponent* row = MakeScroll(*rowObj, 8.0f, ScrollDirection::Horizontal, MakeItems(3), 4.0f);
    scene->AddObject(page);

    Turn(0, 0, -1.0f);
    Settle(outer);
    Settle(row);
    EXPECT_NEAR(row->GetScrollPosition(), 0.0f, kTolerance);
    EXPECT_NEAR(outer->GetScrollPosition(), 5.0f, kTolerance);
}

TEST_F(Wheel, OnlyWhatIsShownAndInFrontOfADialogTakesIt)
{
    auto* page = new Deki::Object("Page");
    ScrollComponent* scroll = MakeScroll(*page, 20.0f, ScrollDirection::Vertical, MakeItems(3), 20.0f);
    auto* dialog = new Deki::Object("Dialog");
    scene->AddObject(page);
    scene->AddObject(dialog);

    FocusSystem::PushScope(dialog, nullptr);
    Turn(0, 0, -1.0f);
    Settle(scroll);
    EXPECT_NEAR(scroll->GetScrollPosition(), 0.0f, kTolerance);
    FocusSystem::PopScope(dialog);

    page->SetActive(false);
    Turn(0, 0, -1.0f);
    Settle(scroll);
    EXPECT_NEAR(scroll->GetScrollPosition(), 0.0f, kTolerance);

    page->SetActive(true);
    Turn(0, 0, -1.0f);
    Settle(scroll);
    EXPECT_NEAR(scroll->GetScrollPosition(), 5.0f, kTolerance);
}

TEST_F(Wheel, ARollerTurnsOneValueAStepAndWrapsTheShortWay)
{
    auto* object = new Deki::Object("Roller");
    AddCollider(*object, 6.0f, 6.0f);
    auto* roller = Attach<RollerComponent>(*object);
    roller->options = { "A", "B", "C", "D", "E", "F" };
    roller->inputCollider.Set(object);
    roller->Start();
    scene->AddObject(object);
    std::vector<int32_t> seen;
    roller->SetOnSelectionChanged([&seen](int32_t index, const std::string&) { seen.push_back(index); });
    int32_t committed = -1;
    roller->SetOnValueCommitted([&committed](int32_t index, const std::string&) { committed = index; });

    // Two steps turned before it has moved add up.
    Turn(0, 0, -1.0f);
    Turn(0, 0, -1.0f);
    Settle(roller);
    EXPECT_EQ(roller->GetSelectedIndex(), 2);
    EXPECT_EQ(committed, 2);

    Turn(0, 0, 9.0f);
    Settle(roller);
    EXPECT_EQ(roller->GetSelectedIndex(), 0);

    roller->infiniteScroll = true;
    seen.clear();
    Turn(0, 0, 1.0f);
    Settle(roller);
    EXPECT_EQ(seen, std::vector<int32_t>{ 5 });
}

TEST_F(Wheel, TheHostsOtherButtonsAreEventsAndNotClicks)
{
    auto* object = new Deki::Object("Button");
    auto* collider = AddCollider(*object, 6.0f, 6.0f);
    int pressed = 0;
    collider->onPointerDown.push_back([&pressed](float, float) { ++pressed; });
    scene->AddObject(object);

    std::vector<DekiInput::InputEvent> heard;
    const size_t id = DekiInput::DekiInput::RegisterEventCallback([&heard](const DekiInput::InputEvent& event)
                                                                  { heard.push_back(event); });
    using DekiInput::InputEventType;
    const auto button = Deki::HostMouse::GetHandler().button;
    button(Deki::HostMouse::Button::Right, 1, 2, true);
    button(Deki::HostMouse::Button::Right, 1, 2, false);
    button(Deki::HostMouse::Button::Middle, 1, 2, true);
    button(Deki::HostMouse::Button::Middle, 1, 2, false);
    Turn(1, 2, 1.5f);
    DekiInput::DekiInput::UnregisterEventCallback(id);

    ASSERT_EQ(heard.size(), 5u);
    EXPECT_EQ(heard[0].type, InputEventType::MouseRightButtonDown);
    EXPECT_EQ(heard[1].type, InputEventType::MouseRightButtonUp);
    EXPECT_EQ(heard[2].type, InputEventType::MouseMiddleButtonDown);
    EXPECT_EQ(heard[3].type, InputEventType::MouseMiddleButtonUp);
    EXPECT_EQ(heard[4].type, InputEventType::MouseWheel);
    EXPECT_FLOAT_EQ(heard[4].wheel, 1.5f);
    EXPECT_EQ(heard[0].x, 1);
    EXPECT_EQ(heard[0].y, 2);
    EXPECT_EQ(pressed, 0);
}

TEST(WheelHost, NobodyHearsItOnceTheInputSystemIsGone)
{
    {
        DekiInput::DekiInputSystem input;
        input.Initialize();
        EXPECT_NE(Deki::HostMouse::GetHandler().wheel, nullptr);
        EXPECT_NE(Deki::HostMouse::GetHandler().button, nullptr);
    }
    EXPECT_EQ(Deki::HostMouse::GetHandler().wheel, nullptr);
    EXPECT_EQ(Deki::HostMouse::GetHandler().button, nullptr);
}
