#pragma once

#include <deki/providers/Buffer.h>

#include <cstdint>
#include <string>
#include <vector>
#include "deki-rendering/RendererComponent.h"
#include "BitmapFont.h"
#include <deki/Color.h>
#include <deki/assets/AssetRef.h>

namespace Deki2D
{

enum class TextAlign : uint8_t
{
    Left = 0,
    Center = 1,
    Right = 2
};

/// Vertical text alignment. Top, Middle and Bottom use the font's full
/// ascent and descent. The other anchors use font-wide typographic metrics,
/// so text centres the same whether or not it has ascenders or descenders.
enum class TextVerticalAlign : uint8_t
{
    Top = 0,
    Middle = 1,  // centres on the whole font's visual bounds (ascent+descent)
    Bottom = 2,
    CapCenter = 3,   // centres on cap height; best for uppercase and mixed UI labels
    XCenter = 4,     // centres on x-height; best for mostly lowercase body text
    TypoCenter = 5,  // Centers on typographic midline; same as Middle for single-line
    Baseline = 6     // Baseline sits on the container center line
};

/// What becomes of a text wider than its box.
enum class TextOverflow : uint8_t
{
    Wrap = 0,   // goes on in a new line, between words
    Scroll = 1,  // stays on its line and scrolls to its end and back
};

/// Draws text with a BitmapFont, with colour, alignment and word wrap.
DEKI_CATEGORY("2D")
DEKI_DESCRIPTION("Draws text with a bitmap font, alignment and word wrap.")
class TextComponent : public DekiRendering::RendererComponent
{
public:
    TextComponent();
    virtual ~TextComponent();

    // ========================================================================
    // Editor-visible properties
    // ========================================================================

    DEKI_EXPORT
    DEKI_TOOLTIP("The string to draw. Newlines start a new line. What a line wider than the box does is Overflow's.")
    std::string text;

    // The AssetRef stores the GUID and loads the font.
    DEKI_EXPORT
    DEKI_TOOLTIP("A TrueType or BDF font asset. Font Size picks the size a TrueType font is drawn at.")
    Deki::AssetRef<BitmapFont> font;

    /// Font size in pixels. A font set to Any Size is drawn at it on the
    /// device; for one baked per size the editor bakes this size the first
    /// time a text uses it.
    DEKI_EXPORT
    DEKI_TOOLTIP("Font size in pixels. A font set to Any Size is drawn at this size wherever the text runs; for a "
                 "font baked per size, the editor bakes this size the first time a text uses it, and a build ships "
                 "the sizes its texts use.")
    DEKI_RANGE(6, 128)
    int32_t fontSize = 16;

#ifdef DEKI_EDITOR
    /// True when no baked variant of fontSize exists.
    bool fontSizeUnavailable = false;

    /// What the editor's font-resolve hook last synced font.guid from. Not
    /// serialized. Working out the baked variant's GUID from (font.source,
    /// fontSize) takes a string build, a GUID hash and an asset-pipeline path
    /// lookup; these let the hook do that once per change instead of every
    /// frame for every text.
    std::string editorSyncedFontSource;
    int32_t editorSyncedFontSize = -1;
    std::string editorSyncedFontGuid;
    uint32_t editorSyncedSettingsEpoch = 0;  // font settings may switch a font to Any Size and back
#endif

    void SetText(const char* text);

    void SetText(const std::string& text);

    const std::string& GetText() const { return text; }

    /// Lets the editor resolve the font during RenderContent (GUID sync,
    /// preview, baking). The callback returns the font to use, or nullptr to
    /// fall back to font.Get().
    using FontResolveCallback = BitmapFont* (*)(TextComponent*);
    static void SetFontResolveCallback(FontResolveCallback cb);

    /// The component does not own the font.
    void SetFont(BitmapFont* f);

    /// The font, or nullptr.
    BitmapFont* GetFont() { return font.Get(); }
    const BitmapFont* GetFont() const { return font.Get(); }

    /// The font the text is drawn with: for a font kept as outlines, that
    /// font at Font Size. For measuring text as it will be drawn.
    const BitmapFont* GetDrawnFont() const;

    /// Sets Font Size and draws the text again at it.
    void SetFontSize(int32_t pixels);

    void SetColor(const Deki::Color& color);

    void SetColor(uint8_t r, uint8_t g, uint8_t b);

    const Deki::Color& GetColor() const { return color; }

    void SetAlign(TextAlign alignVal) { align = alignVal; }

    TextAlign GetAlign() const { return align; }

    void SetVerticalAlign(TextVerticalAlign alignVal) { verticalAlign = alignVal; }

    TextVerticalAlign GetVerticalAlign() const { return verticalAlign; }

    /// Text box width, in meters.
    void SetWidth(float w) { width = w; }

    float GetWidth() const { return width; }

    /// Text box height, in meters.
    void SetHeight(float h) { height = h; }

    float GetHeight() const { return height; }

    /// Width of the text on one line, in pixels.
    int32_t GetTextWidth() const;

    /// Height of the text in pixels. Counts one line only; wrapping is not included.
    int32_t GetTextHeight() const;

    // Drops the cached font so it loads again; the editor calls it after re-baking a font.
    void UnloadAssets() override;

    // Rendering through QuadBlit.
    // Culling extents (meters): the box the content is baked into.
    bool GetContentExtents(float& outWidth, float& outHeight) const override
    {
        if (width <= 0.0f || height <= 0.0f)
        {
            return false;
        }
        outWidth = width;
        outHeight = height;
        return true;
    }

    /// Changes whenever the bake of the text is filled again in place.
    bool GetContentVersion(uint32_t& outVersion) const override
    {
        outVersion = m_ScrollHidden > 0 ? m_WindowVersion : m_BakeVersion;
        return true;
    }

    bool RenderContent(const Deki::Object* owner, QuadBlit::Source& outSource, float& outPivotX, float& outPivotY,
                       uint8_t& outTintR, uint8_t& outTintG, uint8_t& outTintB, uint8_t& outTintA) override;

    /// What its drawing depends on beyond its transform: its text, box,
    /// colours, alignment, font and bake (RendererComponent::GetDrawKey), so
    /// the renderer reuses what it measured of unchanged text. None while the
    /// editor resolves fonts itself or nothing is loaded.
    bool GetDrawKey(uint64_t& outKey) const override;

    // ========================================================================
    // Layout methods (shared between runtime and editor)
    // ========================================================================

    struct GlyphLayout
    {
        const GlyphInfo* glyph;  // Glyph data from font
        float worldX;            // X position relative to component center
        float worldY;            // Y position relative to component center
    };

    /// Positions every glyph of the text, relative to the component's centre.
    /// `fontPtr` may differ from the component's font (the editor passes its
    /// own). The runtime uses the positions as they are; the editor scales
    /// them by its zoom.
    /// `pixelsPerMeter` is the density laid out at; 0 for the project's.
    void CalculateGlyphLayout(const BitmapFont* fontPtr, std::vector<GlyphLayout>& outGlyphs,
                              float pixelsPerMeter = 0.0f) const;

    /// The text split into lines: at each newline, and word-wrapped to the
    /// box width as measured with `fontPtr`. Public for the editor.
    std::vector<std::string> WrapTextWithFont(const BitmapFont* fontPtr, float pixelsPerMeter = 0.0f) const;

    // ========================================================================
    // Editor-visible properties (public for reflection)
    // ========================================================================

    DEKI_EXPORT
    DEKI_TOOLTIP("Width of the text box in meters. Alignment is measured against this, so it matters even when the "
                 "text is shorter.")
    DEKI_UNIT(Distance)
    float width = 6.25f;

    DEKI_EXPORT
    DEKI_TOOLTIP("Height of the text box in meters. Vertical alignment is measured against this.")
    DEKI_UNIT(Distance)
    float height = 1.5f;

    DEKI_EXPORT
    DEKI_TOOLTIP("Colour of the glyphs.")
    Deki::Color color;

    /// Outline or shadow colour. Used only when the font (v4 or later) was
    /// baked with a decoration.
    DEKI_EXPORT
    DEKI_TOOLTIP("Colour of the outline or shadow, when the font asset was baked with one. Ignored by a plain font.")
    Deki::Color decorationColor;

    /// Whole-number nearest-neighbour magnification (1x, 2x, 3x).
    DEKI_EXPORT
    DEKI_TOOLTIP("Whole-number magnification. 2 draws every glyph pixel as a 2x2 block, which keeps a pixel font crisp "
                 "instead of blurring it.")
    int32_t pixelScale = 1;

    DEKI_EXPORT
    DEKI_TOOLTIP("Horizontal placement inside the width above.")
    TextAlign align = TextAlign::Left;

    /// Defaults to cap centre, which looks centred to the eye.
    DEKI_EXPORT
    DEKI_TOOLTIP("Vertical placement inside the height above. Cap-centre lines up the capital letters, which usually "
                 "looks centred to the eye; true centre includes descenders.")
    TextVerticalAlign verticalAlign = TextVerticalAlign::CapCenter;

    /// What a text wider than its box does. One that scrolls looks as any
    /// other while it fits. It scrolls while the game runs; the editor shows
    /// its start.
    DEKI_EXPORT
    DEKI_TOOLTIP("What a text wider than its box does. Wrap goes on in a new line between words. Scroll keeps it on "
                 "one line: it rests at its start, scrolls to its end and back, and fades at the edge where there is "
                 "more. A text that fits never moves.")
    TextOverflow overflow = TextOverflow::Wrap;

    DEKI_VISIBLE_WHEN(overflow, Scroll)
    DEKI_EXPORT
    DEKI_TOOLTIP("How fast it scrolls, in font sizes a second: 2 moves a text of size 16 by 32 pixels a second.")
    DEKI_RANGE(0.5, 10)
    float scrollSpeed = 2.0f;

    // Only the running game calls it: a text scrolls from here on.
    void Start() override;

    // Call when the text, font, colour or size changes.
    void InvalidateRenderCache();

private:
    static FontResolveCallback s_FontResolveCallback;

    // The baked text, RGB565A8. Owning, and it knows its own size.
    Deki::Buffer<uint8_t> m_CachedBuffer;
    uint32_t m_BakeVersion = 0;  // GetContentVersion and Source::revision: QuadBlit::NextRevision() each bake
    std::string m_CachedText;
    int32_t m_CachedWidth = 0;
    int32_t m_CachedHeight = 0;
    Deki::Color m_CachedColor;
    Deki::Color m_CachedDecorationColor;
    TextAlign m_CachedAlign = TextAlign::Left;
    TextVerticalAlign m_CachedVerticalAlign = TextVerticalAlign::Top;
    BitmapFont* m_CachedFont = nullptr;
    int32_t m_CachedPixelScale = 1;

    // The rows and columns of the bake that hold glyph pixels, and the pivot
    // that keeps them where the whole bake was.
    int32_t m_CropFirstRow = 0;
    int32_t m_CropHeight = 0;
    int32_t m_CropFirstCol = 0;
    int32_t m_CropWidth = 0;
    float m_CropPivotX = 0.5f;
    float m_CropPivotY = 0.5f;

    // The bake holds only each pixel's alpha (1 byte) when the text is one
    // colour, which the blit then tints it with; a decorated font's two
    // colours take RGB565A8 (3 bytes).
    bool m_CachedAlphaOnly = false;

    // A text that scrolls is baked whole, this much wider than its box (0 when
    // it fits), and drawn from m_Window: what shows of it, its ends faded.
    TextOverflow m_CachedOverflow = TextOverflow::Wrap;
    int32_t m_ScrollHidden = 0;
    float m_ScrollPixelsPerSecond = 0.0f;
    int32_t m_ScrollFade = 0;
    bool m_Running = false;
    uint32_t m_ScrollStart = 0;
    Deki::Buffer<uint8_t> m_Window;
    uint32_t m_WindowVersion = 0;
    uint32_t m_WindowOf = 0;  // the bake it was filled from
    int32_t m_WindowOffset = 0;

    // How far it has scrolled now, in the bake's pixels.
    int32_t ScrolledNow() const;
    // Fills m_Window, when that is not what it holds. False without memory.
    bool FillWindow(int32_t offset);
    // What to draw of the bake, and the pivot that puts it in its place.
    bool BakedSource(QuadBlit::Source& outSource, float& outPivotX, float& outPivotY);

    // The crop of the bake as a blit source; `bakeWidth` is the whole bake's.
    QuadBlit::Source CroppedSource(int32_t bakeWidth) const;
    // The tint the bake is drawn with: the text colour for an alpha-only bake,
    // as RGB565 holds it (so the pixels are what a bake in that colour gives),
    // and none for one in colour.
    void BakeTint(uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) const;
};

}  // namespace Deki2D
