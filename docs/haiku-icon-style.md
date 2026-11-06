# Haiku icon style, rdef embedding, and an HVIF test recipe

*Written 2026-11-02 for the icon work of HaikuCode, as HiLo Developer Studio was then named. This document paraphrases the Haiku icon guidelines page on haiku-os.org and measurements of shipping icons. The code of record for HiLo is `src/core/HvifWriter.cpp` and `src/core/HiLoIcon.cpp`; the Python in `hvif-format.md`'s appendix was run once to check the examples but is not maintained.*

Researched 2026-11-02. Purpose: let someone draw a new application icon that looks native next to Haiku's own icons, embed it in an `.rdef`, and test it on the Haiku box over SSH. Nothing here was run on a Haiku machine; every claim carries a provenance tag.

## Legend and sources

- `[G]` paraphrase of the official Icon Guidelines page, https://www.haiku-os.org/development/icon-guidelines (fetched 2026-11-02, raw HTML read and all 22 image elements (21 distinct files) inspected in the browser pane). The page text is paraphrased, not copied, so read the page for the authoritative wording. The page names no author and links no other article; it links only the colour palette image https://www.haiku-os.org/files/downloads/2007-03-20_haiku-color-palette.png. It does not mention Stephan Assmus or Icon-O-Matic articles (Icon-O-Matic is named once, unlinked), so there was no linked article to follow. Related pages I did read: the Icon-O-Matic user guide (https://www.haiku-os.org/docs/userguide/en/applications/icon-o-matic.html) and the Tracker user guide (https://www.haiku-os.org/docs/userguide/en/tracker.html). A web search also surfaced an OSnews piece on HVIF and archived 2006 and 2009 articles by Stephan Assmus about the format and Icon-O-Matic; I did not retrieve them.
- `[M]` measured by me. Two kinds: (a) pixel reads of the guideline figures and of the user-guide icon PNGs (https://www.haiku-os.org/docs/userguide/images/apps-images/NAME-icon_64.png), done with canvas `getImageData` in the browser pane; (b) full decode of the shipping HVIF icons embedded in Haiku master's `src/apps/{deskcalc/DeskCalc,drivesetup/DriveSetup,diskusage/DiskUsage,stylededit/StyledEdit,terminal/Terminal}.rdef` (https://raw.githubusercontent.com/haiku/haiku/master/src/apps/terminal/Terminal.rdef and siblings), using an ad-hoc decoder written from `src/libs/icon/flat_icon/FlatIconImporter.cpp`. The decoder consumed every byte of all five icons (parsed length equals file length), so the numbers are exact. Coordinates are in the 64x64 HVIF design space, y grows downward.
- `[S]` verified in Haiku source. Local trees: a sparse Haiku master checkout (Feb 2026), a Haiku master checkout that has `src/libs/icon`, and a sparse R1/beta6 checkout (network sources only). `src/bin/rc`, `src/bin/addattr`, `src/apps/icon-o-matic` and `src/kits/tracker` are NOT in any local tree, so those were read from GitHub master (and, where noted, the `r1beta5`/`r1beta6` branches): https://github.com/haiku/haiku.
- `[I]` inferred or recalled, not verified on a device. Treat as a hypothesis to confirm with a screenshot.

Context for the reader: the application's icon on the day this was written (then in `resources/HaikuCode.rdef`, now `resources/HiLo.rdef`; 83 bytes, decoded by me) is a flat dark-blue square (path 4..60) with a lighter inner square (7..57) and two white chevrons; no perspective, no black outline, no shadow, no gradient. It is the opposite of the Haiku look described below.

---

# Part 1. The Haiku look

## 1.0 One-screen rule card

All numbers are HVIF design units (64x64 canvas, y down); halve them for pixels at 32x32.

1. Draw in a 64x64 box. Body artwork fills the canvas almost edge to edge. Outline centre-lines sit at x=2 on the left (so the 4-wide stroke ends exactly on the canvas edge), top about y=3..5, bottom about y=59..61; the shadow may reach x=64 and y=64. `[M]`
2. Every object is a box-like solid seen from the front-left and slightly above. Floor edges meeting at the nearest bottom corner F: the left-front edge runs from F to the upper-left with slope 1:2 (rises 1 for every 2 units to the left, i.e. descends 1 per 2 to the right, 26.6 degrees); the right-side edge runs from F to the upper-right with slope 1:1 (45 degrees; tall objects such as Drive Setup use up to 1.3:1). Verticals stay exactly vertical. `[G]` for the ratios, `[M]` for the variation.
3. Visible faces: top, left-front (the main, widest, best-lit face) and right side (narrow, darkest). `[G]`+`[M]`
4. Edges that do not touch the floor are flatter than the floor edges: top-face front edges about 0.8-0.93 of the floor slope, top-face back edges about 0.65-0.8 of it; the back corner of the top face sits about (+2,+2) toward the viewer compared with a strict parallelogram; the nearest vertical edge is 2-3 units taller than the two far verticals. `[M]`, official text only says "tweak, don't exaggerate" `[G]`
5. Light: bright neutral main light from the top-left, weak warm ambient light from the right that never touches faces the main light hits. Left faces: lighter at the top-left, darker toward the front corner and bottom. Top faces: lighter on the left. Right faces: the darkest, darkest where they touch lit faces, a little lighter toward the bottom/far end. `[G]`, directions confirmed by decoding gradient transforms `[M]`
6. Outline: black (stored as #000000, #010101 or #010000), 1 px at 32x32. Build it as the same path stroked 4 wide (miter join, butt cap) drawn directly under the face fill, so only the outer 2 units show. Use sparingly inside the icon; where an inner line should be weaker, use a darker shade of the surface colour. `[G]` for the 1 px rule, `[M]` for the stroke-4-under-fill construction
7. Shadow: the first (bottom-most) shape, solid black at 40-57 percent alpha (alpha 100..146 of 255), a sliver that extends 4-6 units straight to the right of the object's right/bottom edges, never clipped by the canvas, never widening. `[G]`+`[M]`
8. Colour: gradients on most faces, pastel (desaturated) where the surface fades to light, saturated toward the shade, neutral untinted greys, no single flat pure primary except tiny accents (LEDs). No palette is mandated; the 2007 palette image is inspiration only. `[G]`+`[M]`
9. Optimise for 32x32; check 16x16. Use min/max LOD to thicken outlines (4 to 6 wide) and hide small details at 16 px: scale 1.0 is 64 px, 0.25 is 16 px, 0.5 is 32 px, the observed 16/32 split is 0.329. `[G]`+`[M]`+`[S]`
10. Bold, simple, slightly cartoonish solids; flat label-like symbols for overlays; no photorealism, no text, no cultural stereotypes. `[G]`

## 1.1 Canvas size, grid, margins

- Icons are vector (HVIF). The design space is 64 x 64 units; the renderer scale is `rendered_width / 64`, so a 32 px icon is scale 0.5. `[S]` `src/libs/icon/IconUtils.cpp`: `renderer.SetScale((temp->Bounds().Width() + 1.0) / 64.0)`.
- The guidelines name only 32x32 and 16x16 as display sizes ("optimize for 32x32", detail must be visible at 32x32; 16x16 is also considered). Tracker can show larger sizes: 32, 40, 48, 64, 96, 128 (see Part 3), so the vector must survive 4x enlargement. `[G]`, `[S]` Tracker `ContainerWindow.cpp`
- HVIF can store coordinates from -32 to +95 in one byte each (value = coordinate + 32) and any value from -128 to 192 in two bytes (`value/102 - 128`), but only 0..64 is visible. Whole-unit coordinates cost one byte, anything fractional costs two. `[S]` `src/libs/icon/flat_icon/FlatIconFormat.cpp`
- Icon-O-Matic user guide: snap to the 64x64 grid when editing paths because points on that grid take less storage and look crisper; align the most prominent outlines with the 16x16 grid (that is multiples of 4 units; the 32x32 grid is multiples of 2 units). Icon-O-Matic defaults to 64x64 snapping with 32 and 16 selectable. `[G-ish]` user guide https://www.haiku-os.org/docs/userguide/en/applications/icon-o-matic.html, `[S]` `MainWindow.cpp` (`SetMouseFilterMode(SNAPPING_64)`).
- No margin is specified by the page. Measured extents of the shipping icons (artwork incl. shadow; units): `[M]`

| icon | x range | y range | note |
|---|---|---|---|
| DeskCalc | 2..62 | 10..54 | body outline centre-line from x=2; shadow ends x=62 |
| Drive Setup | 2..64 | 5..61 | shadow reaches x=64 |
| DiskUsage | 2..62 | 3..61 | |
| StyledEdit | 2.6..64 | 4..64 | |
| Terminal | 2..64 | 3..64 | |

  With a stroke of 4 centred on the path, a centre-line at x=2 puts the outer edge of the outline at x=0, so icons are full-bleed on the left; at the top the outer edge lands at y=1..3; at the bottom at about y=61..63. The 32x32 guideline PNGs show the same: artwork touches column 0 and column 31 (opaque bounding box x 0..30, y 3..30; with shadow alpha x 0..31). `[M]`
- Practical safe area for the new icon: keep every outline centre-line inside x in [2,60] and y in [3,60]; leave x from about 58 to 64 for the shadow; do not leave a decorative margin.

## 1.2 Perspective

### What the page says `[G]`

Haiku icons inherit the BeOS perspective and add some of their own. For a cube sitting on the floor: the line where the left front side meets the floor goes one pixel down for every two pixels to the right; the line where the right side meets the floor goes one pixel up for every pixel to the right. Vertical lines are straight, with no angle, for crispness (the page admits that realistically icons would be wider at the top). Haiku's addition: non-vertical edges that do not touch the floor are tweaked for a somewhat more dramatic perspective; only the edges from the corners nearest the viewer on the floor follow the strict isometric angles. Crispness matters most, so there is no strictly defined perspective; do not exaggerate; designing isometric first and tweaking perspective last is suggested; keep it consistent and correct-looking.

### The three axes on screen (derived from the above, confirmed in `[M]`)

Let F be the nearest bottom corner of a box (the corner pointing at the viewer, lower middle of the icon).

- Vertical axis: straight up the screen; verticals never lean.
- "Width" axis, along the left-front face: from F going up-LEFT, slope 1:2, so left-face horizontal edges are lines that descend toward the lower right at 26.57 degrees (they look like a backslash `\`). Moving right along the left face moves down.
- "Depth" axis, along the right side face: from F going up-RIGHT, slope 1:1, 45 degrees, lines that look like a slash `/`. Moving right along the right face moves up.
- The angle between the two floor edges at F is about 108 degrees on screen. The viewer sees the object from front-left and above.
- Visible faces: top, left-front and right-side. The left-front face is the main face: it is the widest (2:1 axis is shallow so it spans the most horizontal distance), carries the label/emblem/screen of the object, and is the brightest vertical face. The right side is the narrow shaded flank.

### Figure on the page (perspective.png, 272x152) `[M]`

The figure shows two cubes. Left: a pink-red cube with a thick black silhouette outline, lit top face (pale pink, lighter on the left), mid-red left-front face (lighter at the top, darker at the bottom), dark maroon right face, grey shadow falling to the right of the cube. Right: the same cube pale, with a thin outlined parallelogram labelled "strict isometric perspective" hovering over the top face, showing how Haiku's actual top face is lower/flatter than the strict isometric one; bold red lines highlight the three edges at the near corner (left-front floor edge, right floor edge, near vertical edge). Below, a caption "line angles" with two boxes: a 2-wide by 1-tall box with a red diagonal falling from top-left to bottom-right (the 2:1 line) and a 1x1 box with a red diagonal rising from bottom-left to top-right (the 1:1 line).

Pixel coordinates of the left cube's outline in the 272x152 figure (outline 2 px wide):

| vertex | x,y |
|---|---|
| left-bottom (L) | 13,82 |
| left-top | 13,41 |
| near-bottom (F) | 54,103 |
| near-top | about 54,57..62 |
| right-bottom | 83,75 |
| right-top | 83,34 |
| back-top | 45,21 |

Slopes (absolute dy/dx): L to F 0.51 (2:1); F to right-bottom 0.97 (1:1); left-top to back-top 0.63 (flatter than the 1.0 it would be); back-top to right-top 0.34 (flatter than 0.5); top-face front-left edge about 0.41; top-face front-right edge about 0.83. The two far verticals are 41 px tall, the near vertical about 46 px.

### Shipping icons confirm and refine it `[M]`

Canonical (DeskCalc, a flat slab, units): floor edges (2,38) to (30,52) is exactly 14/28 = 0.50; (30,52) to (58,24) is exactly 28/28 = 1.00. Top face (2,34), (30,46), (58,20), (32,10): front-left 0.43, front-right 0.93, back-right 0.38 (descending to the right), back-left 0.80 (rising to the right). Verticals: left 4, near 6, right 4 units. A strict parallelogram would put the back corner at (30,8); the icon uses (32,10), i.e. (+2,+2).

Tall variant (Drive Setup silhouette hexagon, units): (2,28), (2,41), (36,59), (58,30), (58,17), (25,5). Floor edges 0.53 and 1.32 (steeper than 1:1); verticals 13, 16, 13; rim polygon (3,28), (36,43), (57,18), (25,6): back-left 1.0 and back-right 0.375; back corner is (+1,+3) from strict.

Rules of thumb that fit all four data sets: floor slopes are 0.5 and 1.0 (up to about 1.3 for tall boxes); top front edges are 7-20 percent flatter; top back edges are 20-35 percent flatter; the near vertical is 1.1-1.5 times as tall as the far ones; the back corner is pulled 1-2 units right and 2-3 units down.

Box construction recipe (inferred from the numbers above, `[I]`): pick the near-bottom corner F=(fx,fy), left extent a (width axis vector (-2a,-a) from F going up-left), right extent b (depth vector (b,-b) from F going up-right), far vertical height h, near vertical height h+2..3. Bottom points: Lb = F+(-2a,-a), Rb = F+(b,-b). Top points: Lt = Lb-(0,h), Rt = Rb-(0,h), Ft = F-(0,h+2). Back-top corner = Lt + (Rt - Ft) + (2,2). Face polygons: left face Lb, F, Ft, Lt; right face F, Rb, Rt, Ft; top face Lt, Ft, Rt, back-top. Round to whole units (and prefer multiples of 2 or 4 for the main outline).

### Flat and round objects `[M]`

Flat things (sheets, keyboards, screens) are laid into the same two axes: their long edges follow the 2:1 `\` axis or the 1:1 `/` axis, and diagonal objects such as pencils run along roughly 45 degrees (the `/` axis). Circles lying flat on the floor plane become horizontal ellipses (the Drive Setup platter is a diamond-like ellipse 38 units wide and 24 tall, centred at (31,26)).

## 1.3 Lighting and shading `[G]` unless marked

- Two sources. Main: bright, neutral light from the top left. Secondary: an ambient light from the opposite side (right), can be tinted (for example warmer); its effect is not visible on surfaces the main light directly hits.
- Gradients are the product of those lights. Not every surface needs one (they cost storage) but enough to look modern and not stiff.
- Surfaces facing the viewer (the left-front face) are lighter at the top; top surfaces are lighter on the left. Right-side surfaces not directly lit get the darkest colours, lit only subtly by ambient light and reflection from the floor, and are darkest where they touch directly lit surfaces. Overall brightness should be high and tweaked for contrast. Gradient directions need not line up with a fixed angle; tune them for contrast.
- Decoded confirmation `[M]` (Drive Setup, gradient start to end, y down): left-front face from (39,68) `#7d7d7d` (dark, near the front corner and bottom) to (2,43) `#d4d4d4` (light, upper left); right face from (33,19) `#474747` to (74,37) `#a5a0a0` (darkest near the top/front, lighter toward the far lower end); inner left wall of the open box `#8e8e8e` to `#474747` pointing right/down. DeskCalc: top face `#a5a5a5` at upper left to `#7e7e7e`; left band `#717171` (upper left) to `#3b3b3b` (lower right); right band `#242424` near the corner to `#4c4c4c` (lighter away from the corner). Brightness: the right face is always the darkest; the top and the left-front face are the two lit faces and which one is lighter varies (top lighter in the cube figure and in DeskCalc, left wall lighter in Drive Setup). Gradient directions used (decoded): on top faces light to dark pointing right and slightly down (13..20 degrees below horizontal); on left faces the dark-to-light vector points up-left (34 and 44 degrees above horizontal); on right faces dark to light pointing right and slightly down (10 and 24 degrees). Angles are deliberately not uniform.
- Gradient types in HVIF: 0 linear, 1 radial, 2 diamond, 3 conic, 4 xy, 5 sqrt xy. Official icons use mostly linear, plus radial for rounded or shaded things (the Terminal keys, the StyledEdit lower sheet) and conic for the Drive Setup platter sectors. `[S]` `src/libs/icon/style/GradientTransformable.h`, `[M]`
- Figure cube colours for reference `[M]`: top `#fdc8c1` (left) to `#f0a390` (right); front-left `#fe7b6a` (top) to `#e03e3e` (bottom); right `#750220` near the front edge to `#950f32` toward the bottom.

## 1.4 Outlines `[G]` plus `[M]`

- A main black outline at least around the silhouette, 1 pixel wide at 32x32 (so 2 px at 64, and 4 units in HVIF terms counting only the visible half).
- Use inner outlines sparingly; every edge outlined looks too busy. Compared with BeOS, Haiku icons have fewer outlines (Magnify is the example). Where a feature should be less emphatic than a black outline gives, use a darker version of the surface colour instead: the page cites the Folder icon (paper sheets must look thin) and the Workspaces icon (the lamp foot is too small for black).
- Shipping construction `[M]`: black style (#000000, #010101 or #010000); a Stroke transformer of width 4 (stored byte 132), miter join, butt cap for polygons; round join for curved outlines (Drive Setup platter uses join 2); the stroked path is a separate shape placed immediately under the face fill that uses the same path, so the fill hides the inner half. DiskUsage has two LOD copies of the outline: stroke 6 at LOD 0..0.329 (16 px) and stroke 4 at LOD 0.329..4. Contour transformer (an offset outline) is used once, for the DiskUsage shadow (width 4).
- Measured in the user-guide PNGs `[M]`: pure black outline 2 px wide at 64 px; the 32 px guideline folder icons have a 1 px outline that is dark brown (about `#3d1500`) on the folder, black on overlays.

## 1.5 Colour `[G]` plus `[M]`

- No official palette. The page links an example palette (2007) which I read in the browser: base orange `#FF7600`, yellow `#FFD300`, green `#43AE39`, blue `#336698`; shadow tones `#B35300`, `#B39400`, `#2F7A28`, `#24476A`; highlight 1 `#FFBB80`, `#FFE980`, `#B1FFA9`, `#AAD5FF`; highlight 2 `#FFDDBF`, `#FFF4BF`, `#D8FFB4`, `#D5EAFF`. `[M]`
- Page text: clean colours are almost entirely avoided, except greys, which are never toned. Dominant colours reach a saturated version somewhere in the icon, but are always mixtures, never pure red, green or blue. Where they fade lighter they are mostly desaturated and pastel-like. In shade they usually stay saturated, with a warmer or colder cast depending on the icon's overall colouring and gut feeling.
- Caveat from the decode `[M]`: shipping icons do contain high-saturation values, such as DiskUsage `#ff0606` to `#cc0000` (red), `#00bf00`, `#fdff75` to `#ffaa00` (yellow), `#ff8000` to `#802b00` (orange), and tiny LED accents `#ff0000` and `#a7ff00`. So "saturated but mixed and graded light to dark" is the working rule, not "dull".
- Examples of value ranges `[M]`: greys are neutral (R=G=B) from `#242424` to `#e0e0e0`; paper is pale yellow `#fffcc0`; white faces run `#ffffff` to `#e9e9e9`; a single face typically spans about 40-95 levels per channel between its gradient stops (`#7d7d7d` to `#d4d4d4`, `#474747` to `#a5a0a0`, `#a5a5a5` to `#7e7e7e`, `#ff0606` to `#cc0000`).
- Transparency: only the shadow is translucent (black, alpha 100..146). All body shapes are opaque. The icon background is transparent.

## 1.6 Shadows `[G]` plus `[M]`

- A shadow is the silhouette projected from the light onto the floor and then distorted by the viewer's perspective. A naturalistic shape is preferred unless it becomes complicated and distracting (the People icon uses a simplified shape). Self-shadowing on the object is encouraged for contrast (gradients work well; Expander is the heavy example, where the ambient-light shadow on the right runs in a different direction and could have been a soft gradient).
- All shadows run in the same direction, straight to the right. They do not widen with distance. Their length need not match across icons. Do not let them be cut off at the right edge of the canvas; leave room.
- Page notes on four examples: Fonts (the A has no straight horizontal shadow edges because its shape has no vertical edges, but the direction is still right), Person (curves simplify it), ShowImage (the shadow is lower than the body because the projector is lifted off the floor), Expander.
- Shipping construction `[M]`: first shape in the icon; solid black, no gradient; alpha 100 (Terminal), 102 (DiskUsage), 126 (DeskCalc), 128 (Drive Setup), 146 (StyledEdit), i.e. about 40-57 percent. Geometry (DeskCalc): (30,54), (34,54), (62,25), (58,24), a thin skewed sliver starting at the near-bottom corner and running up the right floor edge direction, 4 units wider than the body. Drive Setup: (36,61), (41,61), (64,30), (58,27), (59,31), reaching x=64. Measured in the 64 px user-guide PNG of Drive Setup (row y=32, right of the outline): a sliver about 4 px wide at about 50 percent alpha (alpha 206, 129, 129, 124, then 23) with anti-aliased edges. The 32 px folder icons instead use a soft shadow that fades from alpha about 105 to about 0 over roughly 6 px to the right of the folder (a gradient shadow), so both a hard 50 percent polygon and a fading gradient occur in the set.

## 1.7 Highlights `[G]` plus `[M]`

Glossy effects sparingly: only on curved metal or glass (round or spherical), and only when the material helps the meaning (Magnify lens ring, Clock). Otherwise let gradients do the work. Shipping examples use a thin 1-unit round-capped stroke with a white-to-grey gradient along the top-left rim (Drive Setup shape 16, visible only at LOD 0.329 and above) and pink radial-looking sphere shading on the StyledEdit pencil eraser.

## 1.8 Overlays `[G]`

Overlays differentiate objects of the same type (the standard folders). Because they must be clear at 16x16 they are flat symbols like labels; 3D objects are too blurry. They are not identical in size or position across icons; they are arranged so lines of similar angle do not merge. Do not paste in a graphic with unnecessary detail. If an object can be used instead of a text label, prefer the object. In the 32 px figure set I inspected (haiku leaf, apps balls, prefs wrench, home house, development bug, config gear, people figure, download floppy with green arrow, mail envelope, queries magnifier), every overlay sits at the lower left of the folder, is outlined in black and uses the same light-from-top-left shading; the mail envelope is a flat rectangle, the bug and gear are drawn flat.

## 1.9 Detail, LOD, stroke widths

- `[G]` Avoid any detail not needed for meaning; just enough to look interesting. Optimise for 32x32: no detail that is not clearly visible at that size. When reusing vector material, reduce it to what the icon size can show, or the icon wastes storage and rendering time. Details can be made to vanish at small sizes with Min LOD and Max LOD in Icon-O-Matic.
- `[G]` (Icon-O-Matic user guide, paraphrased) LOD 1.0 corresponds to a 64 px icon, so LOD = size/64: so 16 px = 0.25, 32 px = 0.5, 48 px = 0.75, 64 px = 1.0, 128 px = 2.0.
- `[S]` Semantics: a shape is drawn when `scale >= minLOD && (scale <= maxLOD || maxLOD >= 4.0)`; defaults are min 0.0, max 4.0 (no limit); stored as one byte each = value x 63.75 (`FlatIconImporter.cpp`, `PathSourceShape.cpp`).
- `[M]` Convention in shipping icons: the split between the small and large variant is byte 21 = LOD 0.329 (about 21 px): shapes for small use `maxLOD 0.329`, shapes for large use `minLOD 0.329` (maxLOD 4.0). Examples: DiskUsage outlines stroke 6 below 0.329 and stroke 4 above; StyledEdit text lines stroke 2 below and stroke 1 above; Drive Setup rim highlight and fine edge detail only at or above 0.329. Because 16 px is 0.25 and 32 px is 0.5, anything below 0.329 is the 16 px (mini icon) rendering and everything at or above is the 32 px and bigger rendering.
- `[M]` Stroke widths in shipping icons (units; pixels at 32 px = half): main outline 4 (visible 2 = 1 px), 16 px outline 6 (visible 3 = 0.75 px at 16), small details 1 (hairline: key grid lines, glass rim, text lines at large LOD), cable or LED lines 2, joins miter for hard shapes and round for curved ones, caps butt (round for thin highlights). Miter limit stored 4.
- `[M]` Shape counts and size of shipping icons: 8 to 32 shapes, 374 to 1003 bytes (DeskCalc 374, Drive Setup 759, DiskUsage 803, Terminal 768, StyledEdit 1003). Hinting is switched off in all shapes; they rely on whole-unit coordinates (often multiples of 2 or 4) instead.
- Drawing at 16 px: keep the silhouette and the outline; drop highlights, small text and secondary lines; make the remaining details at least 1 px wide at 16 px, which is 4 units. The user-guide `_16.png` images look blurry because they are down-scaled bitmaps, not true 16 px renders, so they are not a good reference for pixel-level 16x16 design. `[M]` observation

## 1.10 The Be and Haiku "look" `[G]` plus `[M]`

Bold, simple, high-contrast cartoon solids with a heavy black silhouette outline (BeOS heritage, but fewer inner outlines than BeOS), faceted objects shown in the front-left isometric-like view, glossy gradients on most faces, soft translucent shadow to the right, saturated friendly colours, no photorealism and no text. The page says nothing about rounded corners; corners in the shipping box icons are sharp (Drive Setup, DeskCalc, Terminal monitor) while organic objects (Folder, Clock, Person) are rounded because they are rounded objects. Cultural neutrality: avoid stereotypes (People icon cited). `[G]` for the neutrality, `[M]` for the corner observation

## 1.11 Four well-known icons and how they apply the perspective `[M]` (visual inspection plus decode)

- Terminal: a flat-panel monitor seen from the front-left whose screen face is a parallelogram with its top and bottom edges on the 2:1 `\` axis and a very thin dark right flank on the 1:1 `/` axis; a keyboard lying on the floor in front uses the same two axes, with rows of tiny keys following the `\` axis; a grey cable loops out to the right; a small yellow title tab at the top left of the screen; shadow to the right. Decoded: 32 shapes, shadow alpha 100, outlines stroke 4 for monitor and keyboard, stroke 2 for the cable.
- Tracker folder (and the Folder icon family in the 32 px figure set): an open manila folder like a V-shaped book whose spine is the near vertical edge; the large left cover is the main face (light orange, lighter at the top-left) with its bottom edge descending to the near corner at 2:1, the darker right cover rises at about 1:1 behind white paper sheets; the paper edges follow the 2:1 axis; the paper outline is a darker brown rather than black (guideline example); shadow to the right.
- HDD and Drives (Drive Setup icon, same box language as the Drives icons): an open-topped metal case; silhouette hexagon (2,28), (2,41), (36,59), (58,30), (58,17), (25,5); left-front wall light grey, right wall dark grey, inner rim darker; the platter inside is a horizontal ellipse about 38 by 24 units, divided into three pastel conic-gradient sectors (teal, cream, pink) with a small grey hub; green and red LEDs sit on the left-front face near the bottom; 2 px black outline; shadow to the right reaching x=64.
- StyledEdit: sheets of pale yellow paper lying flat, each a parallelogram whose long edges run along the 1:1 `/` axis (text lines run parallel to those long edges) and short edges along the 2:1 `\` axis; a pencil lies diagonally on top along the `/` axis with an orange body, pink sphere eraser and dark tip; a soft shaded fold on the paper; shadow to the right; stroke-4 outline, text lines stroke 1 or 2 depending on LOD.
- DeskCalc (extra, canonical): a slab calculator, see the exact coordinates in section 1.2.

## 1.12 What the other guideline figures show `[M]`

trash_full_64: green bin with a grey rim and paper and a red cube poking out, black outline, shadow to the right. shadow.png: a pale red cube on white with the geometry of its shadow drawn in red lines, the shadow is a grey polygon to the right of the cube on the floor. fonts_64: an extruded blue letter A with a thick top face and a shadow whose edges are not horizontal. person_64: an orange standing person with a grey sphere head and a long, curved, simplified shadow to the right. show_image_64 (twice): a grey projector with a blue-black lens at the front-left, vents on the right flank, small black feet, and a shadow lifted off the floor. expander_64: an open cardboard box, tan, with heavy self-shadowing inside and an ambient shadow on the right. magnify_64: a silver lens ring around blue glass with a dark handle going to the upper right, few inner outlines, curved highlights. clock_64: a teal arch-topped clock with cream face and curved-surface highlights. workspaces_32: a tiny wooden desk with a green lamp whose small foot has no black outline. people_64: three standing figures (blue, orange, red-pink) with grey sphere heads, and one simplified shadow. folder_*_32 (10 images): the folder with flat overlays described in 1.8.

## 1.13 Review checklist before declaring an icon native

1. Floor edges at the near corner are 1:2 and 1:1 (within 0.05 slope); verticals exactly vertical.
2. Top face visible, flatter than the floor edges; back corner nudged toward the viewer; near vertical a little taller.
3. Left-front face lighter and the right face darkest; top lighter on the left.
4. Silhouette outline present, 4-wide stroke under every outlined fill, no outline on every inner edge.
5. A translucent black shadow shape first in z-order, to the right, not clipped at x=64.
6. At 32 px: no detail narrower than 1 px; at 16 px: outline 6 wide LOD copy, hairlines thickened or hidden.
7. No wholly flat look: gradients on most large faces; neutral greys untinted.
8. Compare side by side with Terminal, Drive Setup, StyledEdit, DeskCalc at 32 px and 64 px.

## 1.14 HVIF encoding cheat sheet for anyone writing the encoder `[S]`

From `src/libs/icon/flat_icon/FlatIconFormat.{h,cpp}` and `FlatIconImporter.cpp` (all values little endian):
magic `ncif` (bytes 6E 63 69 66, which is why every HVIF hex string starts `6E636966`); styles (count byte; type 1 RGBA, 2 gradient, 3 RGB, 4 grey+alpha, 5 grey; gradient: type byte, flags byte (2 transform matrix of six 24-bit floats follows, 4 no alpha, 16 greys), stop count, then per stop an offset byte 0..255 and colour); paths (count; flags byte 2 closed, 4 uses path commands, 8 no curves; point count; points as coordinates; command mode packs four 2-bit commands per byte: 0 horizontal line, 1 vertical line, 2 line, 3 curve with in/out control points); shapes (count; type 10; style index; path count and indices; flags 2 matrix, 4 hinting, 8 LOD (two bytes), 16 transformers, 32 translation only; transformer type 20 affine, 21 contour (width+128, join, miter), 22 perspective, 23 stroke (width+128, options byte = join | cap<<4, miter limit)). Join and cap enums follow AGG (join 0 miter, 1 miter-revert, 2 round, 3 bevel, 4 miter-round; cap 0 butt, 1 square, 2 round) `[I]`. Gradient geometry: for a linear gradient the stop offset runs along the x axis of gradient space from -64 to 64, mapped to icon space by the six-float matrix `[sx shy shx sy tx ty]`; I decoded start/end points this way and the results matched the lighting rules, so the interpretation is sound. `[M]`

---

# Part 2. Putting a vector icon into an .rdef (compiled by Haiku's `rc`)

## 2.1 Exact syntax

```
resource vector_icon {
	$"6E636966..."
	$"..."
};
```

This is the form Haiku itself uses, for example `src/apps/networkstatus/NetworkStatus.rdef` in the local tree (`resource vector_icon {` followed by several `$"..."` lines of 64 hex digits and `};`) and `resources/HiLo.rdef`. `[S]`

- `vector_icon` is an `rc` built-in type with one raw field. Compiled it produces a resource of type `'VICN'` (`B_VECTOR_ICON_TYPE`, 0x5649434E), default id 101, default name `"BEOS:ICON"`. `[S]` `src/bin/rc/parser.y`, function `add_vector_icon()`: `type.code = 'VICN'; type.name = "vector_icon"; type.def_id = 101; type.def_name = "BEOS:ICON";` and `add_resource()` substitutes `def_id` and `def_name` when the statement gives none. rc docs: "vector_icon | HVIF vector icon (type VICN) | array of bytes" in `docs/develop/build/rc/rc.rst` (local tree). The siblings: `large_icon` is `'ICON'` id 101 name `"BEOS:L:STD_ICON"` (exactly 1024 bytes); `mini_icon` is `'MICN'` id 101 name `"BEOS:M:STD_ICON"` (256 bytes); `png_icon` is `'PNG '` id 101 name `"BEOS:ICON"`. `[S]`
- The hex string may be split over any number of `$"..."` literals, one literal per line at most (a single `$"..."` token may not span lines, but consecutive tokens are concatenated automatically, `docs/develop/build/rc/grammar.rst`); each literal must have an even number of hex digits, digits are case-insensitive, there is no length limit. Write them without commas, as Haiku's own rdefs do. `[S]`
- Explicit equivalent: `resource(101, "BEOS:ICON") #'VICN' array { $"..." $"..." };`. Icon-O-Matic's "HVIF RDef" export writes `resource(<your resource id here>) #'VICN' array {` followed by 32 bytes (64 hex digits) per `$"..."` line, which must be edited before use. `[S]` `src/apps/icon-o-matic/import_export/flat_icon/RDefExporter.cpp`.
- Gotcha `[S]`: Haiku reads the app icon by resource type and NAME (`fResources->GetResourceInfo(type, name, ...)` in `BAppFileInfo::_ReadData`, called with id -1 for icons), not by id. A hand-written `resource(101) #'VICN' ...` without the name `"BEOS:ICON"` is therefore not found. Use `resource vector_icon {...}`, or give both id and name. A duplicate id in one rdef aborts compilation ("duplicate resource").
- `BAppFileInfo::GetIcon` prefers a `BEOS:ICON` attribute on the file and falls back to the resource. `[S]` `src/kits/storage/AppFileInfo.cpp`. A freshly linked binary has no attribute, so the resource is used.

## 2.2 How the build turns it into an icon `[S]`

`data/develop/makefile-engine` (local tree, lines 246-250 and 315-318) does, for every file in `RDEFS`: `cat X.rdef | $(CC) -E $(INCLUDES) $(CFLAGS) - | grep -av '^#' | rc -I dir -o objects.../X.rsrc -`, then `xres -o TARGET objects.../X.rsrc`, then `mimeset -f TARGET`. So the rdef is run through the C preprocessor first (which is why HiLo's Makefile must keep `-std=c++17` out of `CFLAGS`). HiLo already uses `RDEFS = resources/HiLo.rdef` and a generated `resource vector_icon` block (`make -f Makefile.host icon`, `tools/make-icon.cpp`), so only the hex bytes need replacing.

## 2.3 Smoke test of the hex before building `[I]`

On the Mac: `grep -o '\$"[0-9A-Fa-f]*"' resources/HiLo.rdef | tr -d '$"\n' | xxd -r -p > /tmp/x.hvif` (I ran this pipeline against the current rdef: it produces an 83 byte file starting `ncif`). The magic `ncif` and a successful decode are the cheap local checks.

---

# Part 3. Testing an HVIF on the Haiku box over SSH (nothing here was executed on the box)

SSH conventions: host `user@<haiku-box>` (DHCP, re-check), key `<ssh-key>`, `ssh -i <ssh-key> -o IdentitiesOnly=yes -o BatchMode=yes user@HOST ...`, `scp` the same way, desktop 1920x1080, Haiku R1/beta6 dev hrev60299, user home `/boot/home`.

## 3.1 Get a binary .hvif onto the box

An `.hvif` file is exactly the bytes of the hex string. From an rdef: `grep -o '\$"[0-9A-Fa-f]*"' FILE.rdef | tr -d '$"\n' | xxd -r -p > icon.hvif`, then `scp -i <ssh-key> -o IdentitiesOnly=yes icon.hvif user@HOST:/boot/home/icon-test/`. (`xxd` is at /usr/bin/xxd on the Mac.)

## 3.2 Attach the icon to a plain file with `addattr`

```
mkdir -p /boot/home/icon-test
touch /boot/home/icon-test/sample.txt
addattr -t icon -f /boot/home/icon-test/icon.hvif BEOS:ICON /boot/home/icon-test/sample.txt
```

- Usage text from the source (`src/bin/addattr/main.cpp`, identical on master, r1beta5 and r1beta6) `[S]`: `usage: addattr [-t type|-c code] [ -P ] attr value file1 [file2...]` and `or: addattr [-f value-from-file] [-t type|-c code] [ -P ] attr file1 [file2...]`; type is one of `string, mime, int, int32, uint32, llong, int64, uint64, float, double, bool, icon, time, raw`, or a number (0x1234), or an escape-quoted four-char code such as `\'MICN\'`; `-c code` takes four characters (for example `MICN`); `-f` reads the attribute value from a file (non-empty, at most 4 MiB). In the type table `icon` is `B_VECTOR_ICON_TYPE`, so these are equivalent: `-t icon`, `-c VICN`, `-t \'VICN\'`, `-t 0x5649434E` (the numeric spelling goes through `sscanf("%i")`, so it works too). Note: the usage text does not list VICN; the type table does.
- The attribute name is `BEOS:ICON`: `kNIIconAttribute = "BEOS" ":ICON"` in `NodeInfo.cpp`, `kAttrIcon "BEOS:ICON"` in Tracker's `Attributes.h`, and `BNodeInfo::SetIcon` writes it with type `B_VECTOR_ICON_TYPE`. `[S]`
- Tracker prefers the file's own `BEOS:ICON` over the MIME type's icon (`BNodeInfo::GetIcon` uses `BIconUtils::GetIcon(node, "BEOS:ICON", ...)`), and Tracker's `PoseView` handles live attribute changes of that attribute (`IconAttrChanged`, `kAttrIcon` treated as `B_VECTOR_ICON_TYPE`), so an open window should refresh when the attribute changes. `[S]`; if it does not, close and reopen the window `[I]`.
- Verify and clean up: `listattr /boot/home/icon-test/sample.txt` (lists names), `listattr -l FILE` (also shows contents), `catattr -r BEOS:ICON FILE | md5sum` against `md5sum icon.hvif` (usage `catattr [-P] [--raw|-r] attr file...`), `rmattr BEOS:ICON FILE`. `[S]` for the options, `[I]` for the md5 comparison working as hoped.

## 3.3 Show the folder at a large icon size in Tracker

- Open the folder in Tracker from SSH: `open /boot/home/icon-test`. `[S]` `src/bin/open.cpp`: with no application named, `open` sends a `B_REFS_RECEIVED` message with the path to Tracker (`kTrackerSignature`), and Tracker opens a folder window for a directory. Whether the window appears on the desktop while you are only on SSH is expected (same user session) `[I]`.
- Menu path (same in r1beta5 and master source): Tracker window menu bar, `Window` menu, submenu `Icon view` with radio items `32 × 32`, `40 × 40`, `48 × 48`, `64 × 64`, `96 × 96`, `128 × 128`, a separator, then `Decrease size` (shortcut Alt and minus) and `Increase size` (shortcut Alt and plus). The submenu header itself, `Icon view`, switches the window to icon mode (Alt-1); `Mini icon view` is Alt-2 and `List view` is Alt-3. `[S]` `src/kits/tracker/ContainerWindow.cpp` (`AddWindowMenu`, `AddIconSizeMenu`), `PoseView.cpp` (`case kIconMode`, steps 32-40-48-64-96-128). The Haiku Tracker user guide agrees (icon size can be changed from the submenu or with Alt plus and Alt minus, https://www.haiku-os.org/docs/userguide/en/tracker.html). The Alt key is Haiku's Command key.
- 16 px (mini icon) view is `Window > Mini icon view` (Alt-2) and `List view` (Alt-3) also uses 16 px icons. `[S]` (`kMiniIconMode` and `kListMode` set icon size `B_MINI_ICON`).
- The icon size is stored per folder window (in the view state Tracker saves for that folder) and there is no documented command-line switch. I found no scripting property for icon size in Tracker's suites. `[S]` negative result, `[I]` for the per-folder storage.
- Scripting the menu with `hey` is plausible but UNTESTED `[I]`: every BMenu supports the `MenuItem` property with the Execute verb (`src/kits/interface/Menu.cpp` property list), BWindow exposes `MenuBar` (`Window.cpp`: `strcmp(property, "MenuBar")` branch), and `hey` maps `do` to Execute (`hey [-s][-o] <app> [let <specifier> do] <verb> <specifier> [of ...]`, verbs `DO|GET|SET|COUNT|CREATE|DELETE|GETSUITES|QUIT|SAVE|LOAD|'what'`, from `src/bin/hey.cpp`). Candidate command, to be tried on the box: `hey Tracker do MenuItem "Increase size" of Menu "Icon view" of Menu "Window" of MenuBar of Window 0`, after finding the right window index with `hey Tracker count Window` and `hey Tracker get Title of Window 0` (increment the index). If it returns an error, fall back to asking the user to press Alt-plus in the open folder window, or to Icon-O-Matic previews (3.4).
- After enlarging, take a screenshot (3.5). Judge the icon at all of 32, 64 and 128 in Icon view and at 16 in Mini icon view.

## 3.4 Open an .hvif in Icon-O-Matic from the command line

```
/boot/system/apps/Icon-O-Matic /boot/home/icon-test/icon.hvif &
```

The install path `/boot/system/apps/Icon-O-Matic` is from memory `[I]` (it is not in `PATH`); if it is wrong, use the `open application/...` form below.

- `IconEditorApp::ArgvReceived` opens a new window per path argument (`get_ref_for_path` then `MainWindow::Open`), and `RefsReceived` handles dropped or `open`ed refs, so a path argument works whether or not the editor is already running. `[S]` `src/apps/icon-o-matic/IconEditorApp.cpp`. The signature is `application/x-vnd.haiku-icon_o_matic`, so `open application/x-vnd.haiku-icon_o_matic /boot/home/icon-test/icon.hvif` also works: `open` treats an argument starting with `application/` as an application signature, launches it if it is not running, and sends the following paths to it as refs (`src/bin/open.cpp`) `[S]`.
- `MainWindow::Open(ref)` tries, in order, the flat HVIF importer, Icon-O-Matic's own message format, SVG, and finally the file's `BEOS:ICON` attribute; so a plain `.hvif`, an Icon-O-Matic native file, an SVG, or a file or application carrying a `BEOS:ICON` attribute (for example the sample file above) all open. `[S]` `MainWindow.cpp`
- Window contents `[S]` `MainWindow.cpp`, `_CreateGUI`: top left, a preview strip with two 16x16 previews (one on the panel background, one on the menu background), two 32x32 previews (panel background, desktop colour background) and one 64x64 preview on the desktop colour; the large canvas (64x64 design grid, snap mode 64 by default, mouse wheel zoom) beside it; lists for paths, shapes, styles and transformers; a properties view whose shape properties include Min LOD and Max LOD. `[G-ish]` user guide for the properties. Check the 16x16 previews first (the guide's own tip).
- Export from the same window: `File > Export as…` offers HVIF, HVIF RDef, HVIF source code, SVG, PNG, PNG set (16, 32 and 64 px PNGs) and attaching to a file as `BEOS:ICON` or `META:ICON`. `[G-ish]` user guide.
- To judge Icon-O-Matic's own rendering over SSH, screenshot and crop the preview strip (the screenshot is the whole 1920x1080 desktop; crop and magnify on the Mac, for example with ImageMagick `magick in.png -crop WxH+X+Y -filter point -resize 800% out.png` if installed) `[I]`.

## 3.5 Grab the screen

```
screenshot -s -f png /boot/home/icon-test/shot.png
```

Options from `src/apps/screenshot/Screenshot.cpp` `[S]`: `-s, --silent` saves without showing the GUI, `-f, --format=image` (bmp, gif, jpg, png, ppm, tga, tif per the usage text), `-d, --delay=seconds`, `-w, --window` (active window), `-b, --border`, `-m, --mouse-pointer`, `-c, --clipboard`, `-a, --area` (ignored with `-s`), optional output path in silent mode. Project memory says the command exits non-zero even on success, so chain it with `;` not `&&`, then `scp` the file back and view it with Read.

## 3.6 A render without any GUI (optional) `[I]`

Haiku ships an HVIF translator (`src/add-ons/translators/hvif/HVIFTranslator.cpp`: input format `application/x-vnd.Haiku-icon`, renders at a default size of 64, setting `hvif /renderSize`, up to 1024) and a `translate` command (`usage: translate { --list [type] | input output format }`, format as a MIME type or type code, `src/bin/translate.cpp`). So `translate /boot/home/icon-test/icon.hvif /boot/home/icon-test/icon64.png image/png` should write a 64x64 PNG that you can scp back, if the PNG translator is installed (it normally is). This shows the vector rendering only at 64, not the LOD behaviour at 16 or 32; use Tracker or the Icon-O-Matic previews for that. Untested.

## 3.7 Putting the icon on the app instead of a plain file

Replace the hex in `resources/HiLo.rdef` (`resource vector_icon {...}`), rebuild with `make -j4` (the makefile-engine runs rc, xres and `mimeset -f` for you), and look at `~/Sources/HaikuCode/objects.x86_64-cc13-debug/HiLo` in Tracker (the checkout directory keeps the repository's name). If the icon looks stale, check with `listattr` whether the binary carries an old `BEOS:ICON` attribute (attribute beats resource) and `rmattr BEOS:ICON` on it, then `mimeset -f HiLo`. `[I]` for the stale-attribute scenario, the precedence itself is `[S]`.

---

# Appendix A. Decoded shipping icons (Haiku master, `[M]`)

| icon | bytes | styles / paths / shapes | main outline | shadow (shape 0) | LOD use |
|---|---|---|---|---|---|
| DeskCalc | 374 | 8 / 15 / 8 | black, stroke 4 miter/butt | black alpha 126 | none |
| DiskUsage | 803 | 11 / 15 / 18 | black stroke 6 (LOD 0..0.329) and 4 (0.329..4) | black alpha 102 plus contour 4 | outline and one detail |
| Drive Setup | 759 | 15 / 15 / 17 | black stroke 4 (round join on the platter) | black alpha 128 | rim highlight at 0.329+ |
| StyledEdit | 1003 | 13 / 20 / 17 | black stroke 4 | black alpha 146 | text lines stroke 2 below, 1 above 0.329 |
| Terminal | 768 | 13 / 17 / 32 | black stroke 4 (monitor, keyboard), 2 (cable) | black alpha 100 | none |

Shape order in every icon: shadow, then for each object its outline stroke immediately followed by its fill(s), then inner details, then highlights. All shapes have hinting off.

# Appendix B. Source files referenced

Haiku master unless noted: `src/bin/rc/parser.y`, `src/bin/rc/rdef.cpp`, `docs/develop/build/rc/{rc,grammar}.rst` (local), `data/develop/makefile-engine` (local), `src/bin/addattr/{main,addAttr}.cpp` (also r1beta5, r1beta6), `src/kits/storage/{NodeInfo,AppFileInfo}.cpp`, `src/kits/tracker/{ContainerWindow,PoseView,Attributes}.h/cpp`, `src/kits/interface/{Menu,Window}.cpp`, `src/bin/{hey,open,translate,listattr,catattr,rmattr}.cpp`, `src/apps/screenshot/Screenshot.cpp`, `src/apps/icon-o-matic/{IconEditorApp,MainWindow}.cpp` and `import_export/flat_icon/RDefExporter.cpp`, `src/add-ons/translators/hvif/HVIFTranslator.cpp`, `src/libs/icon/**` (local), `src/apps/*/*.rdef` for the five decoded icons. Web: icon guidelines, Icon-O-Matic user guide, Tracker user guide, colour palette image (URLs above). The fetched copies of these sources and web pages, and the rdefs of the five decoded icons, were consulted while researching and are not kept in the repository.
