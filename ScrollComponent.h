#pragma once

#include <stdint.h>
#include <functional>
#include <vector>

#include <deki/Component.h>
#include <deki/Math.h>
#include <deki/assets/AssetRef.h>
#include <deki/reflection/ObjectRef.h>
#include <deki/reflection/Property.h>

namespace Deki
{
class Object;
}

namespace Deki
{
class Scene;
}

namespace DekiInput
{
class InputCollider;
}

namespace Deki2D
{
class ClipComponent;
class ScrollElement;

enum class ScrollDirection : uint8_t
{
    Vertical = 0,
    Horizontal = 1
};

enum class ScrollMode : uint8_t
{
    NonTemplate = 0,  // the user creates every item child
    Template = 1      // a template is cloned into pooled slots, filled by the bind callback
};

/// Template mode: fills `slot` with the data of item `itemIndex`.
using ScrollItemCallback = std::function<void(Deki::Object* slot, int32_t itemIndex)>;

/// Scrolls a list of children by dragging, vertically or horizontally, with
/// momentum, and with the mouse wheel. Only the items in view are active.
///
/// Two modes:
/// - NonTemplate: the user creates every item child. The scroll shows,
///   hides and positions them from the scroll offset.
/// - Template: the scroll spawns a small pool of slots from itemScene and
///   reuses them as items scroll by. The bind callback fires only when a
///   slot is given a different item.
DEKI_CATEGORY("2D")
DEKI_DESCRIPTION("Scrolls its children by dragging, with momentum.")
class ScrollComponent : public Deki::Component
{
public:
    using Deki::Component::Update;

public:
    // === Editor-visible properties ===

    // The scroll receives no input without it.
    DEKI_EXPORT
    DEKI_TOOLTIP("The hit area that catches the drag. Without one nothing can scroll it.")
    Deki::ObjectRef<DekiInput::InputCollider> inputCollider;

    DEKI_EXPORT
    DEKI_TOOLTIP(
        "Whether items come from the children already present or are spawned from the scene below as they are needed.")
    ScrollMode mode = ScrollMode::NonTemplate;

    DEKI_VISIBLE_WHEN(mode, Template)
    DEKI_EXPORT
    DEKI_TOOLTIP("Scene spawned once per item, in the spawning mode. Each copy is filled in as it scrolls into view.")
    Deki::AssetRef<Deki::Scene> itemScene;

    DEKI_EXPORT
    DEKI_TOOLTIP("Vertical or horizontal travel.")
    ScrollDirection direction = ScrollDirection::Vertical;

    DEKI_EXPORT
    DEKI_TOOLTIP("Gap between items in meters.")
    DEKI_UNIT(Distance)
    float itemSpacing;

    DEKI_EXPORT
    DEKI_TOOLTIP("Empty space before the first item, in meters.")
    DEKI_UNIT(Distance)
    float paddingTop;

    DEKI_EXPORT
    DEKI_TOOLTIP("Empty space after the last item, in meters.")
    DEKI_UNIT(Distance)
    float paddingBottom;

    DEKI_EXPORT
    DEKI_TOOLTIP("Empty space at the left edge, in meters.")
    DEKI_UNIT(Distance)
    float paddingLeft;

    DEKI_EXPORT
    DEKI_TOOLTIP("Empty space at the right edge, in meters.")
    DEKI_UNIT(Distance)
    float paddingRight;

    DEKI_EXPORT
    DEKI_TOOLTIP("How quickly a flick slows down. Higher stops sooner; lower keeps gliding.")
    float deceleration;

    DEKI_EXPORT
    DEKI_TOOLTIP("How hard the list springs back after being dragged past its end. Higher snaps back faster.")
    float bounceStiffness;

    DEKI_EXPORT
    DEKI_TOOLTIP("Let the list be dragged past its end and spring back. Off, it stops dead at the edge.")
    bool enableBounce;

    DEKI_EXPORT
    DEKI_TOOLTIP("Keep moving after the finger lifts. Off, the list stops the moment the drag ends.")
    bool enableInertia;

    DEKI_EXPORT
    DEKI_TOOLTIP("Invert the drag direction, so content follows the finger the other way.")
    bool reverseDrag;

    // === Construction ===

    ScrollComponent();
    virtual ~ScrollComponent();

    // === Public API (world-space values in meters) ===

    float GetViewportWidth() const;
    float GetViewportHeight() const;

    void SetItemSpacing(float spacing);
    /// Number of items in Template mode. Every slot is bound again.
    void SetItemCount(int32_t count);
    void SetDirection(ScrollDirection dir);

    void SetOnBindItem(const ScrollItemCallback& callback);

    void ScrollTo(float position, bool smooth = true);
    void ScrollToItem(int32_t index, bool smooth = true);

    float GetScrollPosition() const;
    int32_t GetFirstVisibleIndex() const { return m_FirstVisibleIndex; }
    int32_t GetLastVisibleIndex() const { return m_LastVisibleIndex; }

    int32_t GetSlotCount() const;
    Deki::Object* GetSlotObject(int32_t slotIndex) const;
    /// The item shown in slot `slotIndex`, or -1 when the slot is unused.
    int32_t GetSlotItemIndex(int32_t slotIndex) const;

    // === Lifecycle ===

    void Start() override;
    bool NeedsRuntimeUpdate() const override;
    void RuntimeUpdate(float deltaTime) override;
    void OnPropertyChanged(const char* propertyName) override;

    // === Child management (public for editor) ===

    void EnsureChildObjects(Deki::Object* owner);
    void SyncChildObjects(Deki::Object* owner);

    // === Physics ===

    void Update(float deltaTime);

private:
    // All sizes, offsets and positions below are world meters.
    Deki::Object* m_ClipObj = nullptr;
    Deki::Object* m_TemplateObj = nullptr;  // Template mode: blueprint child (hidden)
    // Child counts at the last discovery. Discovery (name scans, component
    // lookups, prefix sums) is too slow for every frame of a scroll, so it
    // runs only when the owner's or the clip's child count changes.
    size_t m_DiscoveredOwnerChildren = static_cast<size_t>(-1);
    size_t m_DiscoveredClipChildren = static_cast<size_t>(-1);
    bool NeedsChildDiscovery(const Deki::Object* owner) const;
    std::vector<Deki::Object*> m_SlotObjs;             // Template mode: pool slots
    std::vector<int32_t> m_SlotItemIndices;            // Template mode: item index per slot (-1 = unassigned)
    std::vector<Deki::Object*> m_NonTemplateChildren;  // NonTemplate mode: all item children
    std::vector<float> m_NonTemplateSizes;             // NonTemplate mode: per-child size in scroll direction (m)
    std::vector<float> m_NonTemplateOffsets;           // NonTemplate mode: prefix-sum offsets, size = itemCount + 1 (m)

    // From the ScrollElement.
    float m_ItemSize = 0.0f;
    int32_t m_ItemCount = 0;

    // Scroll state (meters).
    float m_ScrollOffset = 0.0f;
    float m_ScrollVelocity = 0.0f;

    // Smooth scroll animation.
    float m_ScrollTarget = 0.0f;
    bool m_IsSmoothScrolling = false;

    bool m_IsDragging = false;
    bool m_DragConfirmed = false;
    // A shorter move is a tap. About 10 px at 16 pixels per meter.
    float m_DragThreshold;
    float m_LastTouchPos = 0.0f;
    float m_TouchStartPos = 0.0f;
    float m_TouchStartOffset = 0.0f;

    // Recent drag deltas, averaged into the release velocity for smoother momentum.
    static constexpr int kVelocitySamples = 5;
    float m_VelSamples[kVelocitySamples] = {};
    int32_t m_VelSampleIdx = 0;
    int32_t m_VelSampleCount = 0;

    float m_ContentSize = 0.0f;
    int32_t m_FirstVisibleIndex = 0;
    int32_t m_LastVisibleIndex = 0;

    // Template mode.
    ScrollItemCallback m_OnBindItem;

    // Registered on the InputCollider in Start(). Pointer x/y are world meters.
    void HandlePointerDown(float x, float y);
    void HandlePointerMove(float x, float y);
    void HandlePointerUp(float x, float y);
    // Returns false at the end it is turned toward, so a scroll around this
    // one moves then.
    bool HandleWheel(float steps);

    float MeasureChildSize(Deki::Object* child) const;
    int32_t GetTotalSlotCount() const;
    void CalculateContentSize();
    void AssignSlots();
    float GetMaxScrollOffset() const;
    // The viewport along the scroll direction, in meters.
    float GetViewportSize() const;
    void ClampScrollOffset();

    Deki::Object* CloneTemplate(Deki::Object* tmpl, const char* name);
    void CancelChildInput(Deki::Object* obj);
};

}  // namespace Deki2D
