#pragma once

#include <algorithm>
#include <cstdint>

namespace Deki2D
{

// How long a text that scrolls rests at each of its two ends, so it can be read.
inline constexpr uint32_t kScrollRestMs = 2000;

/// How many pixels of a text that is `hidden` pixels wider than its box have
/// gone out at the box's start, `ms` after it began: it rests at its start,
/// scrolls to its end, rests there and scrolls back, over and over.
inline int32_t ScrollOffset(uint32_t ms, int32_t hidden, float pixelsPerSecond)
{
    if (hidden <= 0 || pixelsPerSecond <= 0.0f)
    {
        return 0;
    }
    // At most eleven days, which fits: that slow, it stands still
    const float wanted = std::min(static_cast<float>(hidden) * 1000.0f / pixelsPerSecond, 1e9f);
    const uint32_t travel = static_cast<uint32_t>(wanted) + 1;
    const uint32_t oneWay = kScrollRestMs + travel;
    uint32_t at = ms % (2 * oneWay);
    const bool back = at >= oneWay;
    at -= back ? oneWay : 0;
    const uint32_t moving = at > kScrollRestMs ? at - kScrollRestMs : 0;
    const int32_t gone = static_cast<int32_t>(static_cast<uint64_t>(hidden) * moving / travel);
    return back ? hidden - gone : gone;
}

}  // namespace Deki2D
