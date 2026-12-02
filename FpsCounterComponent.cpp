#include "FpsCounterComponent.h"

#include "TextComponent.h"

#include <deki/Object.h>
#include <deki/Time.h>

#include <algorithm>
#include <cstdio>

namespace Deki2D
{

void FpsCounterComponent::Start()
{
    m_Text = GetOwner() ? GetOwner()->GetComponent<TextComponent>() : nullptr;
    m_Counted = 0.0f;
    m_Frames = 0;
    m_Longest = 0.0f;
}

void FpsCounterComponent::Update()
{
    if (!m_Text)
    {
        m_Text = GetOwner() ? GetOwner()->GetComponent<TextComponent>() : nullptr;
        if (!m_Text)
        {
            return;
        }
    }
    const float frame = Deki::Time::GetDeltaTimeF() * 0.001f;
    m_Counted += frame;
    m_Longest = std::max(m_Longest, frame);
    ++m_Frames;
    if (m_Counted < std::max(interval, 0.1f))
    {
        return;
    }
    const float fps = static_cast<float>(m_Frames) / m_Counted;
    char line[64];
    if (showFrameTime)
    {
        std::snprintf(line, sizeof(line), "%.0f fps  %.1f ms (%.0f)", static_cast<double>(fps),
                      static_cast<double>(m_Counted * 1000.0f / static_cast<float>(m_Frames)),
                      static_cast<double>(m_Longest * 1000.0f));
    }
    else
    {
        std::snprintf(line, sizeof(line), "%.0f fps", static_cast<double>(fps));
    }
    if (m_Written != line)
    {
        m_Written = line;
        m_Text->SetText(m_Written);
    }
    m_Counted = 0.0f;
    m_Frames = 0;
    m_Longest = 0.0f;
}

}  // namespace Deki2D
