#pragma once

#include <stdint.h>

#include <deki/Component.h>
#include <deki/reflection/Property.h>

#include <string>

namespace Deki2D
{

class TextComponent;

/// Shows how fast the game runs: the frames a second and the time a frame
/// takes, written into the Text on its object a few times a second while
/// the game runs. Pin it to a corner of the screen with a Screen Anchor.
DEKI_CATEGORY("2D")
DEKI_DISPLAY_NAME("FPS Counter")
DEKI_DESCRIPTION("Writes the frames a second and the time a frame takes into the Text on its object.")
class FpsCounterComponent : public Deki::Component
{
public:
    DEKI_EXPORT
    DEKI_TOOLTIP("How often it writes, in seconds: the frames a second are counted over this long.")
    DEKI_RANGE(0.1f, 5.0f)
    float interval = 0.5f;

    DEKI_EXPORT
    DEKI_TOOLTIP("Writes the time a frame takes too, in milliseconds, and the longest frame in the interval.")
    bool showFrameTime = true;

    FpsCounterComponent() = default;
    ~FpsCounterComponent() override = default;

    void Start() override;
    void Update() override;

private:
    TextComponent* m_Text = nullptr;
    float m_Counted = 0.0f;  // seconds counted toward the next write
    uint32_t m_Frames = 0;   // frames in them
    float m_Longest = 0.0f;  // the longest frame in them, in seconds
    std::string m_Written;
};

}  // namespace Deki2D
