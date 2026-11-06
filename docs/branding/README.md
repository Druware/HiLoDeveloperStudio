# HiLo Developer Studio brand guide

This guide describes the HiLo brand: what it is for, how it sounds, how the logo and colours are used, and which file to reach for. It is derived from the "C. Creative Heritage" direction of the brand exploration board (the other two directions, "A. Native Classic" and "B. Modern Native", are not used). Transition note: the application is being rebranded from HaikuCode to HiLo Developer Studio. Since the code rename after 1.0.4 alpha it ships as HiLo, with the new name in the binary, the package, the settings folder and the application signature (`docs/migrating-from-haikucode.md`), but the GitHub repository keeps the name HaikuCode until the next release, and release records, screenshots and other material made before the rename show the old name. Docs and assets may therefore show either name for a while.

## 1. Brand overview and positioning

HiLo Developer Studio is a native IDE for Haiku OS, written in C++17 against the public Haiku API and modelled on the one-window workflow of Xcode. The name reads as "high level to low level": one tool from the idea down to the registers, which is also why the wordmark has a lower-case "i" and "o" between two capitals. The headline of the Creative Heritage direction is "A nod to BeOS. Designed for what's next." Both halves matter. The look borrows the yellow, blue and green of the BeOS era on purpose, because that is the visual memory Haiku users already share, and then draws it as a modern, polished, three-dimensional object rather than a pastiche.

The brand is a developer tool with a friendly face. It should look like it belongs on a Haiku desktop next to Tracker and the Deskbar, and it should not look like a cross-platform toolkit app that happens to run there.

Brand pillars, taken from the attribute list on the board:

| Attribute | What it means in practice |
| --- | --- |
| Nostalgic | The yellow window tab, the primary-colour trio, the 3D solid H. A Haiku user should recognise the family. |
| Distinctive | The blocky H with a see-through crossbar is the one shape nothing else uses. Keep it recognisable at 16 px. |
| Friendly | Rounded, solid, slightly cartoonish forms. Plain words in copy. No jargon for its own sake. |
| A little playful | The hand-written script tagline and the bright palette. Used as seasoning, never as the main course. |
| Clearly native | Haiku icon conventions, system fonts and system colours in the app. Marketing may be louder than the app, never the other way round. |

Sign-off line of the direction: "Same spirit. A brighter tomorrow." It is the emotional summary: this is the Haiku/BeOS spirit continued, not replaced.

## 2. Personality and voice

HiLo talks like a careful colleague who is a bit proud of the work and honest about its state. That is the same candid register as `docs/marketing.md`: say what exists, say what has been verified and where, say plainly what is missing. The friendly and playful attributes show up in word choice and rhythm, not in hype.

Rules of thumb:

- Short sentences, concrete nouns, first person where a person is speaking ("I wanted Xcode's single window on Haiku").
- Facts before adjectives. If a feature is unverified, it is not described as working.
- A little warmth is fine. Exclamation marks, "revolutionary", "blazing fast" and similar are not.
- The script tagline is the one place for a playful flourish, and it carries no technical claims.
- Respect `docs/marketing.md` "Do not say": no download links or dates before they exist, no licence promises, no claims beyond the Status table, no implied affiliation with Apple, Genio or Paladin.

| Do | Don't |
| --- | --- |
| "A native IDE for Haiku, built on the public Haiku API." | "The ultimate next-generation IDE that will revolutionise Haiku development!" |
| "Built and verified on one Haiku machine so far." | "Rock solid and ready for production." |
| "Modelled on Xcode's workflow." | "Xcode for Haiku." (implies Apple endorsement) |
| "Ideas to Applications." | "Ideas to Applications, faster than ever, guaranteed!" |
| "Same spirit. A brighter tomorrow." | "BeOS is back!" |
| "No code folding or completion yet." | Staying silent about gaps, or hinting they are coming "soon". |

## 3. Logo system

The logo has three parts that can be used alone or together: the icon (a three-dimensional H), the wordmark ("HiLo", custom letterforms) and the descriptor ("DEVELOPER STUDIO").

### 3.1 Parts

- Icon: a yellow pillar on the left and a blue pillar on the right, joined by a green glass-like crossbar, drawn as solid, slightly obtuse-cornered blocks seen from above, in a deliberately flatter perspective than Haiku's own. Full detail is in section 4.
- Wordmark: "HiLo" in custom geometric letterforms, not set in any font, so it must always be placed from the supplied artwork and never retyped. "Hi" is BeOS Yellow with a round dot on the "i"; "Lo" is BeOS Blue with a round "o". The lower-case "i" and "o" are what make the word friendly, so do not capitalise them.
- Descriptor: "DEVELOPER STUDIO" in Montserrat SemiBold, all caps, tracked about 0.2 em, placed under the wordmark and aligned to its left and right edges (or to the cap line, where the lockup file shows it so). It is outlined in the SVG files, so Montserrat does not need to be installed to use the assets.

### 3.2 Lockups

- Horizontal lockup: icon on the left, wordmark with the descriptor on the right, descriptor below the wordmark. This is the default for headers, the README, the website and the About window. It is shown on the board in the top of the C column, with the script tagline "Ideas to Applications." under the descriptor.
- Wordmark only: for places where the icon already appears nearby (a window title area next to the application icon, a footer).
- Icon only: application icon, favicon, avatar, anywhere the space is square and small.
- Tagline: the script tagline is optional and is part of the artwork only in hero uses (board layout). Do not add it to small lockups.

### 3.3 Which file for which background

| Background | Use |
| --- | --- |
| Light or cream, white, Panel BG (#F8F6F0) | `hilo-lockup-horizontal.svg`, `hilo-wordmark.svg` |
| Dark (UI dark theme, dark photos, #1E1E1E and darker) | `hilo-lockup-horizontal-dark.svg` |
| One-colour print, stamps, engraving, embroidery on a light item | `hilo-wordmark-mono-dark.svg` (dark ink wordmark) |
| One-colour on a dark item | `hilo-wordmark-mono-light.svg` (light ink wordmark) |
| Square or tiny placement (any background) | `hilo-icon.svg` (or a PNG from section 8) |
| Mid-tone or busy photo | Put the logo on a light or dark plate; do not place it on the photo directly. |

The full-colour yellow wordmark has poor contrast on cream (1.52:1, see section 6). It is a large display graphic, not text, and works because of its size and heavy letterforms, but it is the reason the dark-ink mono version exists for anything small or technical.

### 3.4 Clear space

Define x as the height of the icon's green crossbar (the bar between the two pillars, measured at its front face). Keep at least 2x of empty space on every side of the icon, and at least 1.5x around the wordmark and horizontal lockup, measured from the outermost ink including the drop shadow. Nothing (text, edges, other logos) may enter that zone. The dot on the "i" and the descriptor count as part of the lockup, not as clear space.

### 3.5 Minimum sizes

| Item | Minimum |
| --- | --- |
| Icon alone | 16 px (the 16 px version is a distinct simplified render, see section 4) |
| Icon in a lockup | 32 px tall |
| Horizontal lockup | 160 px wide on screen, 40 mm in print. Below that, use the icon or the wordmark alone. |
| Wordmark alone | 56 px wide on screen, 15 mm in print |
| Descriptor "DEVELOPER STUDIO" | Do not show it if its cap height would drop under 5 px or 1.5 mm. Use the wordmark without the descriptor instead. |

### 3.6 Misuse

Do not:

- Retype the wordmark in a font, or substitute Montserrat or any other face for the letterforms.
- Capitalise the "i" or "o" ("HILO", "HiLO").
- Recolour the parts: no blue "Hi", no yellow "Lo", no gradient fills over the letters.
- Stretch, squash, rotate, skew or add outlines, glows or extra shadows. The icon already carries its own shadow.
- Re-render the icon as a flat tile with a rounded-square background. Haiku icons have no tile, and the tile belongs to the rejected direction A/B styles.
- Add the Haiku or BeOS logos next to it in a way that suggests endorsement (see section 10).
- Put the full-colour wordmark on yellow, blue or green backgrounds, or the icon on a background that matches its pillar colours so the silhouette disappears.
- Crop the lockup, rearrange it (descriptor above the wordmark, tagline beside it), or recreate the 16 px icon by shrinking the 128 px one.
- Use the script typeface for the descriptor, the wordmark or anything except the tagline and sign-off.

## 4. Application icon

### 4.1 Construction

The icon is a three-dimensional capital H built from three solids in its own flatter perspective, chosen deliberately instead of Haiku's 1:2 floor perspective. The yellow pillar stands back-left and higher on the canvas, and its wide front face is flat to the horizon: only its front edge is level, while the top's back edge runs parallel to the blue top's back edge (square to the blue) and the top's far-left edge runs parallel to the blue top's left edge, which makes the yellow front face wider, 17 units against the blue's 14. The blue pillar stands front-right at the same height (both pillars are 42 units tall), and its wide front face falls gently, 3 per 14. Both narrow side faces recede up to the right at 5 per 6, and the front/side corners are open obtuse angles (about 140 degrees on yellow, 152 on blue), so neither pillar reads as a square box. The yellow pillar's inner foot, the blue pillar's inner foot and the blue front foot lie on one straight floor line falling about 1 per 5 to the right, and the crossbar's long edges run parallel to it at mid-height. Verticals stay vertical, and the visible faces are top, front (main, best lit) and side (narrow, darkest). The outline, the lighting from the top-left and the translucent shadow sliver still follow Haiku conventions.

- Left pillar: BeOS Yellow, saturated toward the shaded side and lighter at the top-left, as a gradient rather than a flat fill.
- Right pillar: BeOS Blue, same treatment, so the right face is the darkest area of the icon.
- Crossbar: Tracker Green, set between the pillars at about the vertical middle. It looks like glass but is drawn entirely with opaque shapes, because Haiku icon style allows only the shadow to be translucent. Where it crosses the yellow pillar's side face, its faces are a yellow-green mix with a dark line at the back edge, which is what sells the see-through effect. Do not use alpha on the crossbar. The crossbar is the unit x used for clear space (section 3.4).
- Outline: black, 1 px at 32x32, built the Haiku way (the same path stroked 4 units wide under the face fill so that only the outer 2 units show).
- Shadow: the bottom-most shape, a black sliver at roughly 40 to 57 percent alpha extending a few units to the right of the object, never clipped by the canvas.
- Lighting: a bright neutral light from the top-left and a weak warm ambient from the right.
- Swoosh (backdrop disc): the board shows a pale blue-white swoosh behind the H. In the shipped icon it is a disc with a radial gradient, centred behind the H, and appears only from LOD byte 96 (about 96 px and up), so it shows at 128 and 256 px and not at 64 px or below. It is the only decoration, so do not add others.
- No tile background. Haiku has no rounded-tile convention; the object sits directly on the desktop. The board draws the icon on a light rounded square for presentation only, and the shipped HVIF has no such square.

### 4.2 Sizes and LOD

| Size | Treatment |
| --- | --- |
| 128 and 256 px | Full detail plus the backdrop disc. |
| 64 px | Full detail, without the disc. |
| 32 px | Gradients, 4-wide outline, the glass-like crossbar and the inner edge lines (they appear from LOD 21, so they do show at 32 px). No disc. This is the size the icon is optimised for. |
| 16 px | Silhouette with the 6-wide outline, no inner edge lines, no disc. The three colours must stay distinguishable. In the project-file icon at 16 px only the two pillars show (no crossbar), and the project icon never shows the disc. |

In HVIF terms (`docs/haiku-icon-style.md`, section 1.9): the LOD scale is size divided by 64, so 16 px is 0.25, 32 px is 0.5 and 128 px is 2.0. By Haiku convention the small/large split is at LOD 0.329 (byte 21): shapes for 16 px use max LOD 0.329 and shapes for 32 px and up use min LOD 0.329.

### 4.3 Regenerating from code

The shipped HVIF is generated, not hand-drawn. The source is `src/core/HiLoIcon.cpp` and the target is `make -f Makefile.host icon`, which writes the HVIF used by the application resources (an rdef-sync test checks the embedded hex against the generator). The tool `tools/make-branding-kit.py` regenerates the whole kit in `docs/branding/assets/` after `make -f Makefile.host icon`. Its PNG output needs the cairosvg Python module or rsvg-convert. `assets/hilo-icon.hvif` is the same icon as a standalone file, and `assets/hilo-icon.svg` plus the PNG set are the reference renderings for web and docs. When the icon design changes, change the generator, run the make target, and then refresh the SVG and PNG files so all three agree. Haiku-side checking (Icon-O-Matic, Tracker at large icon size) is described in `docs/haiku-icon-style.md`, Part 3; nothing here has been verified on a Haiku machine by the author of this guide.

### 4.4 Icon shades

Source gradient values (start to end, or a single value). The exported SVG may differ from these by 1 level because it reproduces Haiku's 8-bit gamma round trip.

| Part | Face | Colours |
| --- | --- | --- |
| Yellow pillar | Front | `#F9DC72` to `#E0A82A` |
| Yellow pillar | Top | `#FCEFB8` to `#F2D26A` |
| Yellow pillar | Side | `#A67812` to `#C8961E` |
| Yellow pillar | Inner edge | `#7A5608` |
| Blue pillar | Front | `#5A8CE4` to `#2756B4` |
| Blue pillar | Top | `#B0CCF5` to `#7EA4EA` |
| Blue pillar | Side | `#163878` to `#2A4E9C` |
| Blue pillar | Inner edge | `#10285C` |
| Green crossbar | Front | `#74CC74` to `#48A448` |
| Green crossbar | Top | `#C4EDBC` to `#94D68C` |
| Green crossbar, seen over the yellow side | Front | `#98BC46` to `#7A9A30` |
| Green crossbar, seen over the yellow side | Top | `#C8D888` |
| Green crossbar, seen over the yellow side | Edge line | `#4E7A26` |
| Backdrop disc | Radial | `#E4F2FA` to `#9FCDE8` |
| Outline | Stroke | `#000000` |
| Shadow | Fill | `#000000` at alpha 120 of 255 |

## 5. Typography

Three families, all licensed under the SIL Open Font License 1.1 (free to use and embed, including commercially; keep the licence file if you redistribute the font). All three are available from Google Fonts (fonts.google.com): Montserrat, Caveat Brush and Noto Sans.

| Role | Face | Setting | Used for |
| --- | --- | --- | --- |
| Wordmark | Custom letterforms (no font) | Use the artwork | "HiLo" only |
| Descriptor | Montserrat SemiBold | All caps, tracking about 0.2 em | "DEVELOPER STUDIO" in lockups, small section labels in marketing |
| Headings (marketing) | Montserrat SemiBold or Bold | Sentence case, normal tracking | Page and slide headings |
| Script accent | Caveat Brush | Regular, a hand-drawn underline stroke in golden yellow (as in the mock-up) is allowed | The tagline "Ideas to Applications." and the sign-off "Same spirit. A brighter tomorrow." only |
| Body and in-app text | Noto Sans | Regular and Bold, 14 to 16 px for body on screen | Documentation, website body, and the application UI (Noto Sans is Haiku's system font; in the app use the system font via the Haiku API, do not bundle it) |
| Code | System fixed font in the app (Haiku default); Noto Sans Mono or Source Code Pro in docs | Regular | Code samples |

Rules: never use the script face for more than one short line; never set body text in Montserrat; never track lower-case text; do not faux-bold or faux-italicise any of the fonts.

## 6. Colour

### 6.1 Palette

The names below are the board's swatch labels. They are descriptive working names, not official terms (see section 10).

| Name | Hex | RGB | Role |
| --- | --- | --- | --- |
| BeOS Yellow | `#F0C541` | 240, 197, 65 | Brand primary. "Hi" in the wordmark, left pillar, window tab, highlights. Fills and large graphics, not text. |
| BeOS Blue | `#3366CC` | 51, 102, 204 | Brand primary. "Lo" in the wordmark, right pillar, links and primary actions on light backgrounds. |
| Tracker Green | `#5CB85C` | 92, 184, 92 | Crossbar, success and run states, "Run" glyph. Fills, not text. |
| Accent Orange | `#E67E22` | 230, 126, 34 | Sparing accent: warnings, callouts, small highlights. |
| Panel BG | `#F8F6F0` | 248, 246, 240 | Warm off-white panels and page backgrounds. |
| Text | `#8A8A8A` | 138, 138, 138 | The board labels this swatch "Text". It is a mid grey and only suitable for secondary captions on large type; see the contrast notes below. |

On the board the C column also uses a darker near-black for the main text in the UI sample, and a pale cream (about `#F4ECDC` in the page and `#ECDCC4` in the header band) behind the whole column. Those are presentation backgrounds, not brand colours.

For body text use a dark neutral such as `#1E1E1E` (not on the board, recommended here) rather than the grey swatch.

### 6.2 Proportions

A rough guide for marketing layouts: 60 percent Panel BG or white, 25 percent dark neutral (text and dark plates), 10 percent BeOS Blue, 4 percent BeOS Yellow, 1 percent Tracker Green and Accent Orange combined. Yellow and blue are the stars but should appear as distinct blocks (the icon, the wordmark, a button), not as large flat backgrounds. Orange is a spice, and green should almost always mean "go" (run, passed, success).

### 6.3 Accessible pairings

Contrast ratios computed from the WCAG 2.x relative-luminance formula. WCAG AA needs 4.5:1 for normal text, 3:1 for large text (18 pt, or 14 pt bold) and for UI components and graphics.

| Foreground on background | Ratio | Verdict |
| --- | --- | --- |
| `#1E1E1E` on Panel BG `#F8F6F0` | 15.43:1 | Use for body text. |
| `#1E1E1E` on BeOS Yellow | 10.14:1 | Good. Use dark text on yellow, such as the window tab and yellow buttons. |
| `#1E1E1E` on Tracker Green | 6.72:1 | Good. |
| `#1E1E1E` on Accent Orange | 5.85:1 | Good for text on orange. |
| BeOS Blue on Panel BG | 4.97:1 | Passes AA for normal text. Links and "Lo" on cream are fine. |
| BeOS Blue on white | 5.37:1 | Passes AA. |
| Panel BG on BeOS Blue (light text on blue buttons) | 4.97:1 | Passes AA. White on blue is 5.37:1. |
| `#1E1E1E` on BeOS Blue | 3.11:1 | Fails for text. Do not put dark text on blue. |
| BeOS Yellow on Panel BG | 1.52:1 | Fails. Never use yellow as text or as a thin line on cream. It works only as a large fill or as the heavy wordmark. |
| White on BeOS Yellow | 1.64:1 | Fails. |
| BeOS Yellow on BeOS Blue | 3.26:1 | Acceptable only for large text or graphics, not small text. |
| Tracker Green on Panel BG | 2.30:1 | Fails for text, and fails 3:1 for meaningful graphics. Pair a green indicator with a label or a dark outline. |
| White on Tracker Green | 2.48:1 | Fails. |
| Accent Orange on Panel BG | 2.64:1 | Fails for text. |
| White on Accent Orange | 2.85:1 | Fails. |
| Text grey `#8A8A8A` on Panel BG | 3.19:1 | Fails AA for normal text. Large text only, or decorative captions that duplicate other information. |
| `#8A8A8A` on white | 3.45:1 | Same: large text only. |
| Darker grey `#6B6B6B` on Panel BG | 4.93:1 | Passes. Use this when you need a secondary grey for real text. |
| Darker green `#2D7A2D` on Panel BG | 4.94:1 | Passes. Use for green text such as "Build succeeded". |
| Darker orange `#B35A0F` on Panel BG | 4.43:1 | Just under AA. Use only for large text, or darken further. |

Summary: yellow, green and orange are fill colours. Text on the brand colours is dark neutral on yellow, green and orange, and light on blue. Text in brand colours on cream is safe for blue only.

## 7. UI style

The Creative Heritage UI sample shows how the brand reads inside the application. It is a mock-up rendered for the board, not a screenshot, and the real application is the authority.

### 7.1 What the sample shows

- Window tab: a Haiku-style window tab in BeOS Yellow (a warm gradient from about `#FCCC5C` to `#F4C43C`) with the title "HiLo Developer Studio" in bold dark text, a small red-orange house-like application glyph at the left, and Haiku's three-box zoom/minimise/close widgets at the right on a pale blue-grey title bar remainder (about `#A4BCD4`).
- Menu bar: "Project  Edit  Find  Build  Run  Debug  Tools  Window" in dark text on a light grey band (about `#DCDCE4`).
- Toolbar: icon-and-label buttons, in order Build (a hammer), Run (a green triangle), Stop (a red square with a gloss) and Debug (a beetle), with labels beside or below the icons, on the same light grey as the menu bar with a subtle bevel.
- Navigator: a project tree on the left on warm off-white (about `#F4F4EC`), with a root folder "MyApp" and children Sources (selected), Headers, Resources, Tests and Documentation. Folders are yellow folder icons. The selection is a pale blue (about `#A4C4E4`) with dark text.
- Editor: a line-number gutter in a light grey strip (about `#E4E4E4`) with grey numbers (about `#A5A5A5`), then the code on the same warm off-white as the navigator. The sample code is a Haiku application skeleton (`#include <Application.h>`, `class MyApp : public BApplication`, `MyApp() : BApplication("app/...`).
- Syntax colours, read from the image (the text is small and anti-aliased so these are approximations): preprocessor lines, keywords and type names in a deep indigo-blue (reads as roughly `#2B3A9A`; sampled mid-stroke values were around `#434F90` to `#4A58A1`), the string literal in a dark brick red (roughly `#9A2F2F`; sampled `#794042`), punctuation, braces and plain identifiers in near-black (about `#1A1A1A`), braces slightly lighter, and line numbers in grey. In other words the sample uses essentially three ink colours: blue for the language, red for literals, black for the rest.
- Tagline strip: "Same spirit. A brighter tomorrow." in Caveat Brush under the window, with a golden yellow brush underline (not orange). This is marketing furniture, not part of the application window.

### 7.2 Mapping to the Haiku application

| Sample element | In the app |
| --- | --- |
| Yellow window tab | The window tab is drawn by the Haiku app_server and is user-controlled (the default Haiku decorator already uses a yellow active tab). The application does not paint it. In marketing images, use a real Haiku screenshot, or the mock-up for illustration only. |
| Light panel colours | Take them from the system: `ui_color(B_PANEL_BACKGROUND_COLOR)`, `B_DOCUMENT_BACKGROUND_COLOR`, `B_CONTROL_BACKGROUND_COLOR`. Do not hard-code `#F8F6F0`. |
| Selection colour | `B_LIST_SELECTED_BACKGROUND_COLOR` / `B_CONTROL_HIGHLIGHT_COLOR`, not the mock-up's pale blue. |
| Toolbar icons | Vector HVIF icons in the Haiku style (3D, outlined, light from the top-left). Hammer, play triangle, stop square, beetle are the sample's metaphors. Keep the green for Run and red for Stop, which are the only strongly saturated colours in the toolbar. |
| Folder icons | Use Haiku's own folder icon family in the navigator where possible rather than custom yellow folders. |
| Syntax colours | Offer a light default scheme using the three-ink idea above, and a dark scheme derived from the document text colour. Mapping to the app's syntax settings is part of the editor work and is not decided here. |
| Fonts | System plain font (Noto Sans) for chrome, system fixed font for code. |

Important: Haiku's UI colours are user-controlled (Appearance preferences, themes, dark mode). The application should follow the system colours through the Haiku API and adapt when the user changes them, rather than hard-coding the brand palette. The brand palette is for the icon, the wordmark, documentation, the website, and accent graphics such as the About window. Any hard-coded colour in the editor (for example syntax colours) should be chosen so it stays readable on both light and dark document backgrounds, and should be checked against the contrast table in section 6.3.

Suggested syntax contrast on Panel BG `#F8F6F0`: indigo `#2B3A9A` 8.94:1, brick red `#9A2F2F` 6.89:1, near-black `#1A1A1A` 16.10:1, all passing AA. The sample's grey line numbers (about `#A5A5A5` on the `#E4E4E4` gutter) are only about 1.9:1, so the real gutter should use a darker grey such as `#6B6B6B` or the system tint.

## 8. Taglines and copy bank

Primary lines from the board:

| Use | Line |
| --- | --- |
| Heritage headline | A nod to BeOS. Designed for what's next. |
| Tagline (script) | Ideas to Applications. |
| Sign-off (script) | Same spirit. A brighter tomorrow. |
| Name gloss | HiLo Developer Studio. From high level to low level. |
| Product-page headline (marketing) | Native development. From High level to Low. (use exactly as written; the lead line of the druware.com product page, not a script tagline and not for small lockups) |

Writing bank, in the candid tone of `docs/marketing.md`. Check each against the "Do not say" list before use, and keep the status sentence accurate for the current release.

- One-liner: "HiLo Developer Studio: a native, Xcode-style IDE for Haiku, built on the public Haiku API."
- Short: "Build, run, debug and test Haiku apps from one native window. C++17, no Qt, no private headers."
- Status line (keep current): "Pre-alpha. Built and verified on one Haiku machine so far."
- Heritage short: "A nod to BeOS. Designed for what's next. Same spirit, a brighter tomorrow."
- About window: "HiLo Developer Studio. Ideas to Applications."
- Social: "I wanted Xcode's single window on Haiku, so I built one with the Haiku API, nothing private."
- Social, honest gaps: "No code folding or completion yet. Build, run and debug work on my Haiku box."
- Alt text for the icon: "HiLo Developer Studio icon: a three-dimensional H with a yellow left pillar, a blue right pillar and a green glass crossbar."

## 9. Asset index

All files live in `docs/branding/assets/`. They are produced separately from this guide and may not all be present yet.

| File | Use |
| --- | --- |
| `hilo-icon.svg` | The 64 px variant of the icon, without the backdrop disc. For web, docs and small uses. Not for Haiku resources. |
| `hilo-icon-large.svg` | The 256 px rendering (make-icon SVG scale 4.0) with the backdrop disc. The lockups use it. For large display uses. |
| `hilo-icon.hvif` | The icon as a Haiku Vector Icon Format file, generated by `make -f Makefile.host icon` from `src/core/HiLoIcon.cpp`. Use on Haiku (resources, Tracker, Icon-O-Matic). Do not edit by hand. |
| `hilo-icon-16.png` | 16 px raster, the simplified small rendering. Favicons, tiny lists. |
| `hilo-icon-32.png` | 32 px raster. Lists, menus, the size Haiku icons are optimised for. |
| `hilo-icon-64.png` | 64 px raster. Docs, tables, previews. |
| `hilo-icon-128.png` | 128 px raster with full detail. Package listings, social avatars (scaled), README. |
| `hilo-icon-256.png` | 256 px raster. Retina and large-format uses, store listings. |
| `hilo-wordmark.svg` | Full-colour wordmark (yellow "Hi", blue "Lo") for light backgrounds. |
| `hilo-wordmark-mono-dark.svg` | One-colour dark wordmark for light items, small or technical uses, print in black. |
| `hilo-wordmark-mono-light.svg` | One-colour light wordmark for dark items. |
| `hilo-lockup-horizontal.svg` | Icon plus wordmark plus descriptor, for light backgrounds. The default header logo. |
| `hilo-lockup-horizontal-dark.svg` | The same lockup, adapted for dark backgrounds. |
| `hilo-palette.svg` | The six palette swatches with names and hex values, for reference and for pasting into slides and design tools. |

## 10. Trademark caution

"BeOS" is a trademark of its respective owner and is not affiliated with this project. The palette swatch names "BeOS Yellow" and "BeOS Blue" are descriptive, internal working names that say where the colour came from. Do not use them in public copy, product pages or the application UI; call the colours "brand yellow" and "brand blue" there. In public copy, "a nod to BeOS" is a statement of heritage and inspiration, not a claim of endorsement or compatibility. Do not use BeOS or Be Inc. logos, do not call the product a BeOS product, and do not imply affiliation with Haiku, Inc. either (the product is "for Haiku"). The same applies to Apple and Xcode: say "Xcode-style" or "modelled on Xcode's workflow". Get a proper trademark check on the name "HiLo" before any commercial push; none has been done.
