#pragma once

#include <algorithm>
#include <cstdint>

namespace Deki2D
{

/// Turns a mouse wheel's steps into whole rows, for a widget that moves a row
/// at a time. A fine wheel sends parts of a step, which add up here.
class WheelRows
{
public:
    /// How many rows a turn of `steps` moves toward the end of the list,
    /// negative toward its start, at `rowsPerStep`.
    int32_t Take(float steps, int32_t rowsPerStep)
    {
        const float turned = -steps * static_cast<float>(rowsPerStep);
        // Turned back, what was left of the other way does not count.
        if (turned * m_Rest < 0.0f)
        {
            m_Rest = 0.0f;
        }
        m_Rest += turned;
        const int32_t rows = static_cast<int32_t>(m_Rest);
        m_Rest -= static_cast<float>(rows);
        return rows;
    }

    /// The rows a step moves a list that shows `shown`: a quarter of them.
    static int32_t PerStep(int32_t shown) { return std::max<int32_t>(1, shown / 4); }

private:
    float m_Rest = 0.0f;
};

}  // namespace Deki2D
