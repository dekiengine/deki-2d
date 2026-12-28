# Changelog

Notable changes to `deki-2d`. Engine and editor changes are in the
[engine changelog](https://github.com/dekiengine/deki-engine/blob/master/CHANGELOG.md).

A package's `minEngine` names the engine version it needs. Before 1.0 a
breaking change bumps the minor across the editor, the engine and every
package together, so a package with no changes of its own is still released
alongside one that has them.

## Unreleased

### Added
- **The mouse wheel scrolls** a Scroll, a List and an open Dropdown, and turns
  a Roller, whichever the pointer is over. A list at its end passes the turn to
  the scroll around it. Needs the deki-input released with it.

### Changed
- **Gradients are smooth on 24-bit screens.** They were made in 16-bit colour
  on every screen, so a dark or slow one showed steps on a screen that can do
  better. There they are made in 24-bit now, which takes 3 bytes a pixel
  instead of 2; without memory for that, in 16-bit as before. 16-bit screens
  look the same. Needs the deki-rendering released with it.

## 0.70.0

### Changed
- A filled circle's mask is made faster: only its ring is worked out pixel
  by pixel.
- **A list moves by whole pixels**, so a row's text, icon and card keep their
  places against each other while it scrolls.
- **A rounded card is remade much faster when its size changes**, such as a
  wide button that gives when pressed: only its corners are worked out.
- **A filled shape says where it is solid**, so the renderer fills it and
  skips what is behind it: a list of cards scrolls at a fraction of the cost.
- **A long list scrolls without a hitch.** A scroll that uses its rows again
  filled every row in view anew each time one went by; a row in view now keeps
  its slot, and only the one that comes in is filled.
- **A list that becomes empty shows no rows.** A scroll that uses its rows
  again left the last ones on screen.
- **Text stays sharp on a screen smaller than its layout.** A font kept as
  outlines is drawn at the size it shows there, as it already was on a bigger
  one, where it was drawn whole and then shrunk into broken letters.
- **A shape that is scaled stays smooth.** One grown or shrunk the same both
  ways, such as a button that bounces, is drawn at the size it shows; its
  edge was stretched before, and lost or doubled rows.

### Added
- **A text too long for its box can scroll by itself.** Set a Text's new
  **Overflow** to Scroll: the text stays on one line, rests at its start,
  scrolls to its end and back, and fades where there is more of it. *Scroll
  Speed* says how fast. One that fits looks as before. Wrap, which starts a new
  line, stays the default.
- **A text area takes pasted text**: Ctrl+V (Cmd+V on a Mac) on a desktop and
  in the editor's Play view. A one-line box leaves line ends out, so a copied
  password with one at its end does not submit the box.
- **Holding the delete key of the on-screen keyboard keeps deleting**, after a
  short pause, as on a phone.

## 0.60.1

### Changed
- **A focused text area asks for typed text.** On a desktop, Shift, accented
  letters and an input method's Japanese, Chinese or Korean now reach it, and
  not only the bare key. Needs `deki-input` 0.60.1, which asks the system for
  typed text: `minEngine` is 0.60.1.

## 0.60.0

### Added
- **More symbols on the on-screen keyboard** (`KeyboardMode::More`): a `#+=`
  key on the symbols page opens a second page, with `[ ] { } # % ^ * + = _ \ |
  ~ < >`, the backtick, `£` and `¥`. Any WiFi password can now be typed.

### Changed
- The keyboard's symbols page has `#+=` where `#` was (`#` moved to the
  second page), and its backspace is 1.5 keys wide, as on the letters.
- **An arc whose ends turn a little bakes only what they turned through**
  (`RebakeArcMask`): a dial whose value moves no longer bakes its whole mask
  again each frame. Any other change bakes the mask whole, as before.
- Code moved off C idioms, with no change in behaviour: `[[maybe_unused]]` in
  place of `(void)x`, `()` in place of `(void)` in parameter lists, no
  hand-written `!=` where C++20 makes it from `==`, `std::unique_ptr` in place
  of `delete` on each error path, named casts in place of C casts,
  `std::numbers::pi` in place of `M_PI`, unused locals removed.

## 0.50.0

### Added
- **FPS Counter**: writes the frames a second, the time a frame takes and
  the longest frame into the Text on its object, twice a second while the
  game runs. Pin it to a corner with a Screen Anchor.
- Sprite and Text content scopes are in the Profiler's "rendering" category.
- **Pictures read while the app runs.** `CreateSpriteFromPng` makes a sprite
  from a PNG in memory, such as a picture an app downloaded, shrunk to fit a
  size you give. The reader (`PngDecoder.h`) is our own: it reads row by row
  and shrinks as it reads, so a large picture never needs its full size in
  memory. It reads every PNG that is not interlaced (each colour type and
  bit depth, palettes, transparency) and refuses one it cannot read.
- **Text at any size.** A TrueType font set to **Any Size** (in its
  inspector) ships as one file of its letters' outlines (`.dvec`, about
  16 KB for Inter's ASCII) instead of a bake per size, and a text draws at
  whatever `fontSize` it has, set in the editor or from code
  (`SetFontSize`). Each letter is drawn on the device the first time a text
  at that size shows it, by our own rasterizer (`OutlineFont.h`): each
  pixel covered by its share of the outline, the x-height fitted to whole
  pixels so small text stays sharp. `fontSize` is now kept on the device
  too. On a screen that shows the layout bigger (320x240 on 640x480), it
  is drawn with the screen's own pixels, so it stays sharp instead of
  being scaled up.
- The on-screen keyboard passes a real keyboard's keys to its text box, so
  a desktop's or a T-Deck's keys still type while it has the focus.

### Changed
- `minEngine` 0.50.0: uses what is new in engine 0.50.0, so an older editor keeps
  this package's previous version.
- A one-colour text keeps its bake when only its colour changes: it is
  tinted as it is drawn.
- An arc's mask (a `ShapeComponent` of kind Arc, the rings of `ArcComponent`)
  is baked visiting only the ring's stretch of each row instead of every
  pixel of its box, and with round caps works out the caps only near them,
  with the same pixels (checked against `ShapeCoverage` at
  every pixel, for arcs under and over half a turn, full turns and both
  caps).

### Fixed
- Text could be drawn from freed memory, and came out garbled on a board:
  `SetText`, `SetColor` and `SetFont` let the text's bake go (even when set
  to what they already were), but its draw key did not change, so the
  renderer kept drawing the pixels it held a pointer to instead of asking
  for the text again. Letting the bake go now gives it a new version, which
  the key holds; and setting a text, colour or font to what it already is
  keeps the bake (`DrawKeys.ATextThatLetsItsBakeGoIsAskedForItAgain`).
- Text with a character past 127 (the degree sign, accented letters, the
  pound sign) was centred and right-aligned off to the left with a font of
  a contiguous range (a TTF baked past 126): `BitmapFont::MeasureWidth` read
  such fonts a byte at a time, so the two bytes of a degree sign in UTF-8
  measured as two characters while the text drew one. It now decodes UTF-8 for every
  font, as `TextComponent` lays text out (`DrawKeys.ALatinFontMeasuresUtf8AsItDrawsIt`).
- A TrueType font's characters 128 to 255 (a font's Last Character above 126:
  the degree sign, accented letters, the pound sign) baked as the font's
  missing-glyph box on Windows, where `char` is signed. They now bake as the
  font's own glyphs. Fonts baked before keep the box until they are baked
  again (Rebake in the font's Inspector).

## 0.40.1

### Fixed
- Fonts baked at about 100 px and more draw their letters apart again. The
  baker could pick an atlas narrower than its widest letter, and letters ran
  over each other. Fonts are baked again by themselves when the editor opens
  a project with this version.


## 0.40.0

### Changed
- `minEngine` 0.40.0: built against engine 0.40.0. A build of this package
  from before does not load and is rebuilt.

### Added
- **`SpriteBatchComponent`.** Draws many pieces of one sprite from one
  component, each with its own place, frame, flips, tint and sorting order
  (`Add`, `SetPlace`, `SetFrameRect`, `SetVisible`, `SetFlip`, `SetTint`), with
  the same pixels as that many sprite objects and far less to walk each
  frame. Each piece sorts on its own, so a character can pass in front of one
  and behind another. Pieces are added from code and are not saved with the
  scene. The first game guide's soil and turnips are two batches.
- `SpriteComponent` gives a draw key (`RendererComponent::GetDrawKey`): with
  the project's `redrawChanges` on, a sprite whose sprite, frame, tint, mode,
  flips and size stay the same is not measured again each frame, only where
  it is.
- `ShapeComponent` and `TextComponent` give draw keys too: a shape whose kind,
  size, radius, line width, angles and colour stay the same, and text whose
  string, box, colours, alignment, font and scale stay the same, are not
  measured again each frame either. A HUD of panels and labels was measured
  in full every frame.
- **Raised procedural sprites.** A procedural sprite can have an outline all
  round (`outline_width`, `outline_color`) and a band along its bottom
  (`depth`, `depth_color`) under a face that much shorter: the raised look of
  a key or a HUD panel, in one sprite instead of three stacked shapes, and
  stretched in NineSlice mode. The inspector's **Raised** section sets them.
  Sprites without them bake as before.

### Fixed
- The sprite sheet and animation editor windows no longer risk a crash: the package now takes the editor's ImGui context.

## 0.30.0

### Changed
- `minEngine` 0.30.0: built against engine 0.30.0. A build of this package
  from before does not load and is rebuilt.
- The animation loader is registered once, as "Animation"
  (`FrameAnimationData::kAssetTypeName`); its second name,
  "FrameAnimationData", was only for the reflection's old naming (engine
  changelog). The asset picker of an animation reference now lists
  animations, where it listed every asset.

### Added
- Images have a Filter, per platform (Point, Bilinear, Trilinear), in the
  image's inspector, which can set several selected images at once. A sprite
  carries it (`Sprite::filter`, from its header) into the sources it hands
  QuadBlit, so a GPU draws it filtered; a platform without one draws Point,
  and the image's card for it says so. An image compiled before reads as
  Point.
- Every source the components hand QuadBlit carries a revision
  (`QuadBlit::Source::revision`): new at each bake of text, a gradient, a
  shape, a sliced or tiled sprite, and one per sprite for its own pixels
  (`Sprite::Revision()`). A GPU drawing the 2D (deki-rendering's
  `GLBlitSink`) uploads each once, and again only when it changes.
  `GetContentVersion` returns the same number.

### Fixed
- deki-2d builds with internal logging on: `BitmapFont::CreateFromMemory`,
  a static function, logged `m_LineHeight` rather than the new font's.

## 0.22.1

### Fixed
- Clip and Sorting Group work on boards. Their renderer hookup was only
  registered by a static initialiser, which an ESP-IDF link drops, so on a
  board every Clip drew its children uncut (a roller's hidden rows above and
  below it) and every Sorting Group sorted as a plain parent. Deki2DInitSystem
  now registers both.

## 0.22.0

### Changed
- Inspector rows line up with the rest: the sprite's 9-slice borders are a
  row with an Edit 9-Slice button, Clip's Edit Rect and Roller's Fill Options
  use the editor's action button, and the Text component's font size and
  preview rows are rows and hints.
- The font asset inspector is sections of rows, like the other asset
  inspectors: character range, rasterization, sizes (each with whether it is
  baked), bake and preview.
- The editor's previews (fonts, BDF fonts, icon fonts, spritesheets) make
  their textures with `EditorTexture` instead of OpenGL, which the editor no
  longer uses. Needs editor 0.22.
- Roller's Fill Options is a dialog like the editor's others: labels over
  fields, Cancel and Fill.
- Widgets show and hide their pages, lists and dialogs with plain
  `Object::SetActive`, now that engine 0.22 starts what it shows; deki-2d's
  own workaround is gone, so it needs engine 0.22.
- `minEngine` 0.22.0: built against engine 0.22.0. A build of this package
  from before does not load and is rebuilt.

### Fixed
- Letters in a word are evenly spaced. A TrueType font is drawn at twice its
  size and filtered down, and each glyph was filtered from its own corner, so
  one starting on an odd column or row landed half a pixel off its
  neighbours. Glyphs are now filtered on the pixel grid. Fonts bake again on
  the next open, and every text's pixels change.

### Added
- List widget: a scrolling column of rows to tap, with section titles (an
  item that starts with "# "), a scroll thumb, drag to scroll, and Up, Down and
  Enter with keyboard focus. Feature `list`, so builds that do not use it
  leave it out.

## 0.21.0

### Changed
- `minEngine` 0.21.0: built against engine 0.21.0. A build of this package
  from before does not load and is rebuilt.
- **Plain sprites fill their solid middles.** A sprite with soft edges drawn
  at its own size gets each row's transparent run and its run of one colour
  at load (`Sprite::clearRowSpans`, `uniformRuns`), as resized and 9-slice
  sprites had: the first is skipped unread, the second filled.
- Sprites, text and gradients say when their pixels change in place
  (`GetContentVersion`), for deki-rendering's redraw-only-what-changed.
- A gradient's check for a new bake costs a third less: its settings are
  fingerprinted a word at a time.
- Sprites and fonts loaded one after another give the device's other tasks a
  turn after every 50 ms of loading, not after every load: a few milliseconds
  off opening a scene with many sprites.
- **Scenes open faster.** A `GradientComponent` worked out every pixel of its
  bake from scratch on the first frame of every scene: a full-screen
  background took 0.7 s on an ESP32-S3. The bake now fills runs of one colour,
  and a gradient that changes along one axis only (straight down or across,
  undithered) is baked as one column or one row that QuadBlit stretches: a few
  hundred bytes instead of a screenful, and well under a millisecond. Needs
  deki-rendering with `Source::stretchWidth`.

### Fixed
- A gradient at a whole number of right angles is exactly straight. `cos(pi/2)`
  is not 0 in float, which tilted it by a hair, and where a row met a colour's
  edge one pixel of it turned.

## 0.20.1

### Fixed
- A short line of text at the start of a wide `TextComponent` hung the game:
  finding where to draw its crop never finished. Left-aligned labels were the
  usual case.
- Text drawn scaled, as on a desktop window, lost a pixel at its right edge
  and gained one at its left. It draws as it did in 0.19 again.

## 0.20.0

### Added
- Big-endian RGB565 (`DEKI_RGB565_BIG_ENDIAN`): a sprite's RGB565 and RGB565A8 pixels
  are swapped into memory's byte order once, when it loads; so are the text
  cache's colours, gradients and solid sprites. On such a board, code that
  reads a sprite's `data` bytes directly must use `DekiPixel::Load565`.

### Changed
- `minEngine` 0.20.0: built against engine 0.20.0. A build of this package from before does not load and is rebuilt.
- A sliced or tiled sprite's tint bake reads and writes each pixel with one
  16-bit access on the ESP32's Xtensa cores (`DekiPixel::LoadU16` and
  `StoreU16`). Needs the deki-rendering released with it.
- `Sprite::CreateSolid` and `CreateSolidRGBA` pack the colour like the rest of
  the engine (`PackRGB565`, the top bits), not by `* 31 / 255`, so a solid
  sprite compares equal to the same colour after a blend or a chroma key. Some
  colours change by one step of 565.
- A horizontal `ScrollComponent` moves its items with the finger, as a
  vertical one always has; it moved them the opposite way, and so did a
  flick's momentum. A project that set `reverseDrag` on a horizontal scroll to
  make up for it should clear it, or its list now moves against the finger.

### Fixed
- A `ScrollComponent` jumped at the start of every swipe: the distance the
  finger moved before the drag was recognised (10-14 px on a T-Display S3
  AMOLED) was applied in one frame. The list now follows the finger from the
  point the drag starts.
- In the editor, a sprite made by `CreateSolid`, `CreateSolidRGBA`,
  `CreateTiled` or `CreateNineSlice` freed its pixels with `free()`, though
  they came from `Deki::Memory`, and crashed when it was deleted.
- The T-Deck demo's meadow scene rebooted the board as it loaded: its
  sprites' row spans and its fonts' glyph tables went to internal RAM, used
  up the part ESP-IDF keeps for internal-only allocations, and the next
  FreeRTOS lock (a file's) could not be made, which aborts. Row spans (a
  sprite's, and a tiled or 9-slice bake's) and glyph tables now go to
  external RAM where the board has it, beside the pixels they describe.
  Frame times are unchanged; meadow runs at 62 fps with 22 KB of internal
  RAM to spare.

## 0.19.0

### Changed
- `minEngine` 0.19.0: built against engine 0.19.0, whose component metadata records the package each class is in. A build of this package from before does not load and is rebuilt.

### Added
- Japanese, Simplified Chinese and Korean: `editor/lang/ja.json`, `zh.json`
  and `ko.json` translate the names, tooltips and enum values this
  package's components show in the Inspector.
- The package's editor text goes through the editor's translation (`Tr`), so
  it shows in the editor's language. Needs the editor release that adds
  `Localization.h`; raise `minEngine` to it when releasing.

## 0.18.2

### Added
- `sprite_nine_slice` CLI and MCP tool: sets an image's 9-slice borders.

### Changed
- A 9-slice or tiled sprite in RGB565 or RGB565A8 without a chroma key has
  its tint baked into the image it keeps of itself, baked again when the tint
  changes, and is drawn untinted: a copy of its opaque runs instead of a tint
  on every pixel, every frame. Tinted panels were most of the time in the
  T-Deck demo's GPS and LoRa screens, which went from 55 to 63 fps.

### Fixed
- A dithered gradient kept its pattern only at whole-number zoom: in the
  editor's scene view its Bayer cells were laid out in screen pixels, rounded
  to whole ones, and drifted against the gradient's own pixels, so each zoom
  showed a different, uneven stipple. The pattern is now laid out on the art
  grid like the colour, and zooming in only magnifies it. Zoomed far in, the
  bake was also capped below the screen's density and scaled twice, which
  made some cells twice as wide as others: drawn at its own size or larger
  it is now baked at art size and magnified once, so every cell is the same
  size and zooming no longer re-bakes it. Drawn smaller than its own size,
  the pattern stays a regular stipple in screen pixels, as in 0.17. On the
  device at 1:1 the picture is unchanged.

## 0.18.0

### Added
- CLI and MCP tools for 2D art: `sprite_sheet_grid` slices an image into a
  grid of frames, and `animation_set_sequence` adds or replaces a named
  sequence in a frame animation.

### Changed
- `minEngine` 0.18.0. Reflection ABI 21: the package must be rebuilt.
- **Names follow the code style** (deki-engine/docs/codestyle): types, functions and enum values are PascalCase, constants kPascalCase, members m_PascalCase, locals and parameters camelCase. The code is formatted with clang-format 22.
- The functions the editor finds by name are PascalCase: Deki2DRegisterComponents, Deki2DGetAutoComponentCount, Deki2DEnsureRegistered and the rest. Built against engine ABI 21; a build of this package from before does not load and is rebuilt.
- Renamed: `AssetTypeName` is `kAssetTypeName` (Sprite, BitmapFont, FrameAnimationData), `GradientComponent::MAX_STOPS` is `kMaxStops`, BitmapFont's public fields lost their `m_` (`firstChar`, `lastChar`, `glyphCount`, `lineHeight`, `capHeight`, `xHeight`, `decorationMode`), `ButtonComponent::on_state_changed` is `onStateChanged`, `AnimationComponent::completion_callback` is `completionCallback`.

### Fixed
- **ScrollComponent bounces.** With Bounce on, a list can be dragged past
  its end (slowed, up to half its viewport) and springs back, at the speed
  Bounce Stiffness sets; a flick into an end carries past it and comes back.
  Both settings were in the Inspector but did nothing.
- Text tooltip: lines wrap between words when a width is set; it said they
  did not.
- Gradient: the Dither Scale tooltip describes what it does, the size of the
  dither pattern in art pixels.

### Removed
- Reading sprite and nine-slice settings from the top level of an image's
  `.data` file. They are read from `settings`.
- Reading a frame animation with one sequence at the top level. A new
  animation is created with an `animations` list; it used to be created in
  the old form.
- The former names from before 0.16.0 (bare class names, and deki-gpio's
  `DekiEsp32::ESP32PinSetup`). A scene that old is upgraded with 0.17 first.

## 0.17.0

### Fixed
- **Animations load on a device.** The animation loader registered itself
  from a static object in a file nothing else referenced, and a firmware links
  the game from an archive, so the linker dropped that file and every `.anim`
  failed with "No loader registered for asset type: Animation". It is now
  registered by `Deki2D_InitSystem()` (`Deki2DInit.h`), which the generated
  firmware and simulator code call, and by `DekiPlugin_Init` in the editor.
- A dithered gradient drawn at a fractional scale (a camera showing 1280x720
  of art on a 480x320 screen, which is not a whole multiple of it) showed
  seams: it was baked on the art grid and then scaled, which
  repeats or drops pixels unevenly. It is now baked at the density the view
  draws it at, 1:1 on the screen, with the dither laid out in whole screen
  pixels. At a whole-number scale the pixels are the same as before.
- A sprite showing a frame kept the frame's old rect after its image was
  reimported (new frames, another Max Size), drawing the wrong part of the new
  texture until the scene reloaded. `SpriteComponent::SetFrame` remembers the
  frame by GUID and looks it up again when assets reload; the animation's
  resolved frames are keyed on the asset epoch as well as the sprite.

### Added
- **Max Size.** Images are stored at their target's Max Size (the texture
  inspector's Targets table): scaled so the larger side is exactly Max Size,
  each sprite frame and nine-slice part resampled on its own so none bleeds
  into another, chroma-keyed images by picking pixels. The file records the
  image's size (SourceSize chunk); `Sprite::ApplySourceSize` brings frames,
  nine-slice borders and `pixelsPerMeter` to the stored pixels at load, so a
  sprite keeps its size in the world. `sourceWidth/Height`, `sourceScale` and
  `SourceToStoredX/Y` are on `Sprite`. Tiled and nine-slice sprites bake in
  the stored pixels.
- The Spritesheet editor works on the original image, not the editor cache,
  so frames are authored in the image's own pixels whatever the Max Size.

### Changed
- `minEngine` 0.17.0. Reflection ABI 20: the package must be rebuilt.
- An image's Format may be Automatic (the default) and set per target
  (`settings.texture.targets`); its cache follows the editor's active
  platform, and an export for another target re-encodes it for that one.
- The button's editor reads the input collider's padding fields directly;
  `InputCollider::GetBounds()` is gone from deki-input.

## 0.16.0

### Changed
- **Moved into the `Deki2D` namespace.** Every component was declared at global
  scope, which made its identity a bare class name — the name a scene file
  stores and the name the registry keys on — so two packages defining one name
  collided there with nothing to tell them apart. Each component carries
  `DEKI_FORMER_NAME` with the name it was saved under before, so existing
  scenes load unchanged and are written back qualified on the next save.
  Code naming these types needs the namespace: `using namespace Deki2D;` or a
  qualified name.
- Enum properties are stored by name rather than by number, so appending to an
  enum or reordering one no longer changes what a saved scene means. Files
  written before this still read.
- `minEngine` 0.16.0. Reflection ABI 17: the package must be rebuilt.

## 0.15.0

### Changed
- Allocations name their region explicitly. Every `Deki::Buffer` and
  `Memory::Allocate` here passes `Deki::Memory::Internal` or
  `Deki::Memory::External`; the old `MemoryUse` enum, its `Auto` placement and
  the `Hot`/`Buffer` labels are gone.
- Every allocation goes through the engine's memory system. `new[]`, `malloc`
  and the hand-unwound cleanup paths are replaced by owning buffers, so a
  sprite, a bitmap font or a baked gradient releases itself rather than
  depending on an error branch remembering to.
- Blit sources are built from a named `PixelLayout` instead of positional
  booleans, and `Texture2D` comes from the engine core rather than this
  package.

### Fixed
- A gradient that will not fit no longer reboots the board. The allocation
  fails and is reported; it used to reach `new[]`, which aborts on ESP-IDF
  because exceptions are off.
- `BuildOpaqueRowSpans` moved to `SpriteRowSpans.h` so the opaque-run rule can
  be tested directly, with eleven tests covering it — longest run rather than
  first-to-last, soft pixels breaking a run, ties, the empty-row span, and
  per-row independence. The renderer's golden blit hashes are unchanged.
