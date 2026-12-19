#include "ShapeComponent.h"

#include <deki/Engine.h>
#include <deki/LogSystem.h>
#include <deki/providers/Memory.h>
#include "deki-rendering/Fingerprint.h"
#include "deki-rendering/QuadBlit.h"

#include <algorithm>
#include <cmath>
#include <cstring>


namespace Deki2D
{

namespace
{

// Empty pixels baked around a shape on each side. The soft edge reaches half a
// pixel past the shape, and landing between screen pixels can move it one more.
constexpr int32_t kBakePad = 2;

}  // namespace

ShapeComponent::~ShapeComponent() = default;

void ShapeComponent::SetSize(float newWidth, float newHeight)
{
    width = newWidth;
    height = newHeight;
}

void ShapeComponent::SetArc(float newStartAngle, float newEndAngle)
{
    startAngle = newStartAngle;
    endAngle = newEndAngle;
}

ShapeMaskParams ShapeComponent::MaskParams(float pixelsPerMeter) const
{
    ShapeMaskParams p;
    p.kind = kind;
    p.width = width * pixelsPerMeter;
    p.height = height * pixelsPerMeter;
    p.cornerRadius = cornerRadius * pixelsPerMeter;
    p.lineWidth = lineWidth * pixelsPerMeter;
    p.startAngle = startAngle;
    p.endAngle = endAngle;
    p.roundCaps = roundCaps;
    p.direction = direction;
    return p;
}

bool ShapeComponent::Reserve(int32_t w, int32_t h)
{
    const size_t need = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (m_Mask && m_Mask.Count() >= need)
    {
        return true;
    }
    // Allocate() frees the old mask first, so the two never exist at once.
    if (!m_Mask.Allocate(need, Deki::Memory::External))
    {
        DEKI_LOG_WARNING("ShapeComponent: no room for a %dx%d mask (%u bytes); not drawing it", static_cast<int>(w),
                         static_cast<int>(h), static_cast<unsigned>(need));
        m_HasBake = false;
        return false;
    }
    return true;
}

void ShapeComponent::FindSolidRows()
{
    // A filled rectangle, ellipse or triangle is one run a row: what lies
    // between its first and last solid pixel is solid, and is not read.
    m_HasSolidRows =
        (kind == ShapeKind::Rectangle || kind == ShapeKind::Ellipse || kind == ShapeKind::Triangle) && lineWidth <= 0.0f;
    const size_t need = static_cast<size_t>(m_MaskH) * 2;
    if (!m_HasSolidRows || ((!m_SolidRows || m_SolidRows.Count() < need) &&
                            !m_SolidRows.Allocate(need, Deki::Memory::External)))
    {
        m_HasSolidRows = false;
        return;
    }
    for (int32_t y = 0; y < m_MaskH; y++)
    {
        const uint8_t* row = m_Mask.Data() + static_cast<size_t>(y) * m_MaskW;
        int32_t start = 0;
        while (start < m_MaskW && row[start] != 255)
        {
            start++;
        }
        int32_t end = start < m_MaskW ? m_MaskW : start;
        while (end > start && row[end - 1] != 255)
        {
            end--;
        }
        m_SolidRows.Data()[y * 2] = static_cast<int16_t>(end > start ? start : 0);
        m_SolidRows.Data()[y * 2 + 1] = static_cast<int16_t>(end > start ? end : 0);
    }
}

uint8_t* ShapeComponent::BeginCustomMask(int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0 || !Reserve(w, h))
    {
        return nullptr;
    }
    m_MaskW = w;
    m_MaskH = h;
    m_MaskPPM = 0.0f;
    m_HasSolidRows = false;
    // not a baked shape now
    m_BakeParams = ShapeMaskParams{};
    m_BakeParams.kind = ShapeKind::Custom;
    std::memset(m_Mask.Data(), 0, static_cast<size_t>(w) * static_cast<size_t>(h));
    m_BakeVersion = QuadBlit::NextRevision();
    return m_Mask.Data();
}

void ShapeComponent::EndCustomMask()
{
    m_HasBake = m_Mask && m_MaskW > 0 && m_MaskH > 0;
    m_BakeVersion = QuadBlit::NextRevision();
}

uint64_t ShapeComponent::ComputeBakeKey(int32_t w, int32_t h, float pixelsPerMeter) const
{
    DekiRendering::Fingerprint f;
    f.Add(static_cast<uint32_t>(kind));
    f.Add(w);
    f.Add(h);
    f.Add(width * pixelsPerMeter);
    f.Add(height * pixelsPerMeter);
    f.Add(cornerRadius * pixelsPerMeter);
    f.Add(lineWidth * pixelsPerMeter);
    f.Add(startAngle);
    f.Add(endAngle);
    f.Add(static_cast<uint32_t>(roundCaps));
    f.Add(static_cast<uint32_t>(direction));
    return f.Value();
}

bool ShapeComponent::GetDrawKey(uint64_t& outKey) const
{
    // Everything RenderContent reads but the view's scale, which the renderer
    // already keys (it measures in full when the view changes). The bake
    // version covers a custom mask and each new bake.
    DekiRendering::Fingerprint f;
    f.Add(static_cast<uint32_t>(kind));
    f.Add(width);
    f.Add(height);
    f.Add(cornerRadius);
    f.Add(lineWidth);
    f.Add(startAngle);
    f.Add(endAngle);
    f.Add(static_cast<uint32_t>(roundCaps) | (static_cast<uint32_t>(direction) << 8) |
          (static_cast<uint32_t>(m_HasBake) << 16));
    f.Add(static_cast<uint32_t>(color.r) | (static_cast<uint32_t>(color.g) << 8) |
          (static_cast<uint32_t>(color.b) << 16) | (static_cast<uint32_t>(color.a) << 24));
    f.Add(m_BakeVersion);
    f.Add(m_MaskPPM);
    f.Add(Deki::EngineSettings::Global().pixelsPerMeter);
    outKey = f.Value();
    return true;
}

bool ShapeComponent::RenderContent(const Deki::Object* owner, QuadBlit::Source& outSource, float& outPivotX,
                                   float& outPivotY, uint8_t& outTintR, uint8_t& outTintG, uint8_t& outTintB,
                                   uint8_t& outTintA)
{
    if (!owner || width <= 0.0f || height <= 0.0f || color.a == 0)
    {
        return false;
    }

    if (kind != ShapeKind::Custom)
    {
        // Baked at the density it is drawn at, so the edges stay smooth when
        // the editor zooms in, but never past twice the view's area: a big
        // shape mostly off the view is drawn a little magnified instead.
        const float artPPM = Deki::EngineSettings::Global().pixelsPerMeter;
        const DekiRendering::DrawView& view = DekiRendering::CurrentDrawView();
        float bakePPM = view.pixelsPerMeter > 0.0f ? view.pixelsPerMeter : artPPM;
        // Scaled the same both ways (a button that grows when pressed, a
        // pulse), at the size it is drawn too: a mask baked unscaled and
        // stretched by the blit would lose and double rows of its edge.
        const float scaleX = owner->GetWorldScaleX();
        const float scaleY = owner->GetWorldScaleY();
        if (scaleX > 0.0f && std::fabs(scaleX - scaleY) <= scaleX * 1e-4f)
        {
            bakePPM *= scaleX;
        }
        const double viewArea = static_cast<double>(view.width) * view.height;
        const double bakeArea = static_cast<double>(width) * bakePPM * height * bakePPM;
        if (viewArea > 0.0 && bakeArea > viewArea * 2.0)
        {
            bakePPM *= static_cast<float>(std::sqrt(viewArea * 2.0 / bakeArea));
        }
        // The shape keeps its exact size in pixels, fractions included, and
        // the mask is drawn at the bake's own scale. A mask scaled to fit a
        // rounded size would scale both ways, so a fill that only grows wider
        // (a slider's) would also jump a pixel taller and shorter as it moved.
        // An even mask keeps the shape's centre on a pixel corner.
        const float shapeW = width * bakePPM;
        const float shapeH = height * bakePPM;
        const int32_t w = std::max<int32_t>(2, static_cast<int32_t>(std::ceil(shapeW * 0.5f)) * 2);
        const int32_t h = std::max<int32_t>(2, static_cast<int32_t>(std::ceil(shapeH * 0.5f)) * 2);

        const uint64_t key = ComputeBakeKey(w, h, bakePPM);
        if (!m_HasBake || key != m_BakeKey || m_MaskPPM != bakePPM)
        {
            const int32_t maskW = w + kBakePad * 2;
            const int32_t maskH = h + kBakePad * 2;
            if (!Reserve(maskW, maskH))
            {
                return false;
            }
            ShapeMaskParams params = MaskParams(bakePPM);
            // The same mask with an arc's ends turned a little (a dial's value
            // moving): only what they turned through is baked again.
            const bool sameMask = m_HasBake && m_MaskPPM == bakePPM && m_MaskW == maskW && m_MaskH == maskH;
            if (!sameMask || !RebakeArcMask(m_Mask.Data(), maskW, maskH, maskW, m_BakeParams, params))
            {
                BakeShapeMask(m_Mask.Data(), maskW, maskH, maskW, params);
            }
            m_BakeParams = params;
            m_MaskW = maskW;
            m_MaskH = maskH;
            m_MaskPPM = bakePPM;
            FindSolidRows();
            m_BakeKey = key;
            m_HasBake = true;
            m_BakeVersion = QuadBlit::NextRevision();
        }
    }

    if (!m_HasBake || m_MaskW <= 0 || m_MaskH <= 0)
    {
        return false;
    }

    outSource = QuadBlit::MakeSource(m_Mask.Data(), m_MaskW, m_MaskH, QuadBlit::PixelLayout::Alpha8(),
                                     false,  // ownsPixels: the component keeps its mask
                                     m_HasSolidRows ? m_SolidRows.Data() : nullptr);
    outSource.stride = m_MaskW;
    outSource.revision = m_BakeVersion;
    // A baked mask, padding and all, is drawn at the scale it was baked at; a
    // custom mask covers the shape's size.
    outSource.pixelsPerMeter = m_MaskPPM > 0.0f ? m_MaskPPM : static_cast<float>(m_MaskW) / width;

    outPivotX = 0.5f;
    outPivotY = 0.5f;

    outTintR = color.r;
    outTintG = color.g;
    outTintB = color.b;
    outTintA = color.a;
    return true;
}

}  // namespace Deki2D
