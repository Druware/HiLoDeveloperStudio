# HVIF (Haiku Vector Icon Format, "flat icon") - implementation-ready specification

*Written 2026-11-02 for the icon work of HaikuCode, as HiLo Developer Studio was then named. This document was derived from Haiku's importer sources in `src/libs/icon/` of a Haiku master checkout (AGG headers from `headers/libs/agg/`) and checked by decoding several hundred shipping icons. The code of record for HiLo is `src/core/HvifWriter.cpp` and `src/core/HiLoIcon.cpp`; the Python in this document's appendix was run once to check the examples but is not maintained.*

This document specifies the binary format read by Haiku's `FlatIconImporter`, precisely enough to write an encoder from it alone. Everything is derived from the importer source in `src/libs/icon/` of a Haiku source checkout (called `ICON/` below). Citations are `file:line` relative to `ICON/`. Where a statement is an inference rather than something the code states, it says "inferred". Appendix A contains a Python reference (primitives, helpers, strict decoder) that was executed against 261 real icons and against the examples in section 8.

## 0. Provenance and verification status

**Verified against real data.** I extracted every named `#'VICN'` resource and every `resource vector_icon` from the `.rdef` files and `#'VICN'` resources of several Haiku source checkouts (build directories excluded; de-duplicated by content across the checkouts: 261 unique icons from 17 `.rdef` files, mainly `src/kits/CountryFlags.rdef`, `LanguageFlags.rdef`, `Icons.rdef`, the network preferences/`InterfaceIcons.rdef`, mediaplayer, app_server and kernel-add-on rdefs) and decoded them with the strict decoder of Appendix A, which follows this document. All 261 decode with exactly zero trailing bytes, which pins down the byte layout. Features seen in that corpus: style types 1, 3, 4, 5 and gradient (types 0, 1, 2, 3 only; flag combinations 0, 2, 6, 18, 22); all three path layouts and all four path commands; closed and open paths; shape flags 0, 2, 8, 16, 18, 24, 32, 40, 48; shape matrix, shape translation; LOD (44 shapes, byte pairs `32 FF` x34, `15 FF` x8, `1F FF` x1, `00 15` x1); contour (9) and stroke (439; option bytes 0x00, 0x02, 0x22) transformers.

**Verified from source only (no sample in the corpus):** affine transformer (type 20), perspective transformer (type 22), the hinting flag, gradient types 4 (XY) and 5 (SQRT_XY), the ignored 16-bit-colors gradient flag, unknown-tag skipping. Treat these as riskier; the affine transformer in particular has a surprising encoding (section 5.5). Nothing here was compiled or run on Haiku; rendering semantics come from reading the code, not from looking at pixels.

**Missing from this tree / how I covered it:**
- `headers/os/support/TypeConstants.h` (definition of `B_VECTOR_ICON_TYPE`) is not in the tree. The value is `'VICN'` (inferred from the `#'VICN'` type in every icon `.rdef` in the tree, whose data all start with `6E 63 69 66`; `IconUtils.cpp:402` uses `B_VECTOR_ICON_TYPE`).
- The storage kit (`BNodeInfo`, which supplies the attribute name to `GetVectorIcon`) and the Icon-O-Matic exporter (`FlatIconExporter`) are not in the tree. The only writer-side code present is `write_coord`, `write_float_24` and `PathCommandQueue::Write`.
- AGG headers are not under `headers/` of the checkout that holds `src/libs/icon/` (only `os/` and `private/` exist there). AGG `.cpp` files are in `src/libs/agg/src/`. For AGG headers I read `headers/libs/agg/` of a second, read-only Haiku source checkout (cited as `AGG/`), assuming it matches the AGG used here (inferred; the `.cpp` files that exist in both places are consistent with it, e.g. `trans_affine::multiply`).
- `ICON/Jamfile` defines no `ICON_O_MATIC`, so the `#ifndef ICON_O_MATIC` branches are the shipping ones (inferred to be the libbe configuration). This matters for the perspective transformer (section 5.6).

## 1. File header and top-level layout

All multi-byte integers are little-endian (`LittleEndianBuffer`, `flat_icon/LittleEndianBuffer.cpp:190-214`). Two things are NOT plain little-endian integers: the 3-byte `float24` (big-endian bit layout, section 2.2) and the 1-or-2-byte `coord` (section 2.1).

```
offset  size   field
0       4      magic = 6E 63 69 66   (ASCII "ncif")
4       1      styleCount   (u8)
5       ...    styleCount x style record     (section 3)
...     1      pathCount    (u8)
...     ...    pathCount  x path record      (section 4)
...     1      shapeCount   (u8)
...     ...    shapeCount x shape record     (section 5)
(end)          no trailer, no checksum, no version byte, no section lengths
```

- Magic: `FLAT_ICON_MAGIC = 'ficn'` is the multi-character constant 0x6669636E (`flat_icon/FlatIconFormat.cpp:18`). The importer reads it with `Read(uint32&)` (little-endian) and compares (`flat_icon/FlatIconImporter.cpp:112-114`), so the bytes in the file are 0x6E 0x63 0x69 0x66, i.e. the ASCII text `ncif`. Confirmed by real icons, e.g. `$"6E6369660305FF057E03009900020A0A..."` in `src/kits/LanguageFlags.rdef:3` (magic, 3 styles, first style type 05 gray = FF, ...).
- The three sections come in this fixed order: styles, paths, shapes (`FlatIconImporter.cpp:116-140`). Each section is a u8 count followed by that many records, back to back, with no padding or alignment.
- Bytes after the end of the shapes section are never examined (no check in `_ParseSections`, `FlatIconImporter.cpp:109-143`).
- The smallest accepted icon is `6E 63 69 66 00 00 00` (inferred from the loops; it renders nothing).
- Storage: node attribute name `BEOS:ICON` (`flat_icon/FlatIconFormat.cpp:20`, `kVectorAttrNodeName`; `META:ICON` for the MIME database, `:21`), attribute/resource type code `B_VECTOR_ICON_TYPE` = `'VICN'` (see section 0). `BIconUtils::GetVectorIcon` rejects an attribute whose type is not that code with `B_BAD_TYPE` (`IconUtils.cpp:402-405`) and one larger than 512 KiB with `B_BAD_VALUE` (`IconUtils.cpp:407-409`). In an `.rdef` the app icon is `resource vector_icon { $"HEX..." };` (e.g. `src/apps/glteapot/GLTeapot.rdef:23`) and any other named icon is `resource("name") #'VICN' array { ... };`. A standalone `.hvif` file is conventionally the same byte blob (inferred; no `.hvif` is in the tree).

## 2. Primitive encodings

### 2.1 coord (1 or 2 bytes) - `flat_icon/FlatIconFormat.cpp:25-71`

Reader (`read_coord`, `:25-45`):

```
b0 = next byte
if (b0 & 0x80):                       # high bit set: 2-byte form
    b1 = next byte
    raw = ((b0 & 0x7F) << 8) | b1     # 15-bit value, big-endian pair
    value = raw / 102.0 - 128.0       # :39   (float division)
else:                                 # 1-byte form
    value = b0 - 32.0                 # :42
```

- 1-byte form: byte 0..127 gives the integers -32 .. 95 (no fractions).
- 2-byte form: raw 0..32767 gives -128.0 .. 193.2451 (32767/102 - 128) in steps of 1/102 = 0.0098039. The two bytes are big-endian (high byte first, high bit of the first byte is the flag), unlike the little-endian integers elsewhere.
- Coordinates are in "icon units" of the 64 x 64 design grid (section 7.1). The cheap 1-byte range -32..95 deliberately extends past the 0..64 canvas on both sides.

Writer (`write_coord`, `:48-71`), which defines the canonical encoder:

```
clamp coord to [-128.0, 192.0]                                   # :52-55
if int(coord*100.0) == (int)coord*100 and -32.0 <= coord <= 95.0:   # :57-58  (i.e. coord is an integer in -32..95)
    write u8 (coord + 32)                                        # :60-61
else:
    value = (uint16)((coord + 128.0) * 102.0)                    # :64  (truncates toward zero)
    value |= 0x8000                                              # :66
    write high byte (value >> 8), then low byte (value & 255)    # :67-69
```

Notes for an encoder: (a) use the 1-byte form iff the value is an integer in -32..95, otherwise the 2-byte form (the C++ test `int(coord*100.0) == (int)coord*100` is slightly looser: it is also true for values just above an integer such as 3.004, which then lose their fraction; a Python encoder should not copy that quirk); any value that is integral but outside that range (e.g. 100.0) takes the 2-byte form; (b) the C++ writer truncates; I recommend `round()` instead (halves the error, and makes decode-then-encode stable; verified exhaustively for every 2-byte value up to 192.0, raw 0..32640, in Appendix A). The decoder accepts either; (c) values beyond [-128, 192] are clamped by the reference writer; (d) there is no way to store a fractional value in one byte.

Worked examples (value -> bytes, decoded back):

| value | bytes | decoded | note |
|---|---|---|---|
| -32 | 00 | -32.0 | smallest 1-byte |
| 0 | 20 | 0.0 | |
| 1 | 21 | 1.0 | |
| 8 | 28 | 8.0 | |
| 32 | 40 | 32.0 | |
| 56 | 58 | 56.0 | |
| 64 | 60 | 64.0 | |
| 95 | 7F | 95.0 | largest 1-byte |
| 96 | D9 40 | 96.0 | (96+128)*102 = 22848 = 0x5940, OR 0x8000 |
| 0.5 | B3 33 | 0.5 | (0.5+128)*102 = 13107 = 0x3333 |
| 2.5 | B3 FF | 2.5 | |
| -33 | A5 DA | -33.0 | |
| -128 | 80 00 | -128.0 | smallest |
| 192 | FF 80 | 192.0 | largest the writer emits |
| 100.25 | DA F1 (trunc) / DA F2 (round) | 100.2451 / 100.2549 | 1/102 resolution |

### 2.2 float24 (3 bytes) - `flat_icon/FlatIconFormat.cpp:74-134`

A truncated IEEE-754 binary32: 1 sign bit, 6 exponent bits, 17 mantissa bits, stored in 3 bytes MOST significant byte first.

```
24-bit value  sv = (b0 << 16) | (b1 << 8) | b2          # :82-83
bit 23        sign
bits 22..17   exponent field E (6 bits); true exponent = E - 32      # :86  (bias 32)
bits 16..0    mantissa M17 (top 17 of the 23 IEEE mantissa bits)      # :87 : (sv & 0x1FFFF) << 6
decode: if sv == 0 -> 0.0                                              # :89
        else IEEE bits = (sign << 31) | ((exp + 127) << 23) | (M17 << 6)   # :96
encode (write_float_24, :105-134):
        take the float32 bits; sign = bit31; exp = ((bits >> 23) & 0xFF) - 127; man = bits & 0x7FFFFF   # :117-119
        if exp >= 32 or exp < -32: write 00 00 00        # :121-125  (NOT saturated: becomes ZERO)
        sv = (sign << 23) | ((exp + 32) << 17) | (man >> 6)   # :127-129  (mantissa truncated, not rounded)
        write (sv >> 16), ((sv >> 8) & 0xFF), (sv & 0xFF)     # :131-133
```

- Range: |v| in [2^-32, 2^32). Zero is `00 00 00`. Anything with |v| < 2^-32 (including 0.0 and -0.0) or >= 2^32, and inf/nan, encodes as `00 00 00`. Positive exactly 2^-32 also encodes as `00 00 00` (decodes as 0.0).
- Precision: 17 explicit mantissa bits (18 significant bits), relative error up to 2^-17 = 7.6e-6 with the writer's truncation. Fine for 64-unit geometry; for example 0.1 round-trips to 0.0999999.
- Used for: gradient matrix, shape matrix, perspective matrix (not for the affine transformer, section 5.5).

Worked examples:

| value | float24 bytes | decoded |
|---|---|---|
| 0.0 | 00 00 00 | 0.0 |
| 1.0 | 40 00 00 | 1.0 |
| -1.0 | C0 00 00 | -1.0 |
| 0.5 | 3E 00 00 | 0.5 |
| 0.25 | 3C 00 00 | 0.25 |
| 1.5 | 41 00 00 | 1.5 |
| 2.5 | 42 80 00 | 2.5 |
| -2.5 | C2 80 00 | -2.5 |
| 64.0 | 4C 00 00 | 64.0 |
| 100.0 | 4D 20 00 | 100.0 |
| 0.375 | 3D 00 00 | 0.375 |
| 32.0 | 4A 00 00 | 32.0 |
| 0.0078125 (1/128) | 32 00 00 | 0.0078125 |
| 0.1 | 39 33 33 | 0.09999990 |
| 1e10 | 00 00 00 | 0.0 (out of range) |

Derivation of 2.5: 2.5 = 1.25 x 2^1, so E = 1 + 32 = 33 = 0b100001; the IEEE mantissa of 1.25 is 0x200000, shifted right 6 gives 0x8000; sv = (33 << 17) | 0x8000 = 0x428000, bytes 42 80 00.

### 2.3 Matrices (6 float24 values) - `FlatIconImporter.cpp:146-159`, `Transformable.cpp:91-102`, `AGG/agg_trans_affine.h:186-196,293-298`

`_ReadTransformable` reads 6 consecutive float24 values into `matrix[0..5]` and calls `LoadFrom`, which is AGG `trans_affine::load_from`: `sx = m[0]; shy = m[1]; shx = m[2]; sy = m[3]; tx = m[4]; ty = m[5]`. The point transform is (`agg_trans_affine.h:293-298`):

```
x' = m0 * x + m2 * y + m4
y' = m1 * x + m3 * y + m5
```

Equivalently, file order is (a, b, c, d, e, f) exactly as in SVG `matrix(a b c d e f)`. In row-vector matrix notation with `[x y 1]`, `a11=m0, a12=m1, a21=m2, a22=m3`, and the translation is `(m4, m5)` (third row). The identity is `[1 0 0 1 0 0]` = `40 00 00  00 00 00  00 00 00  40 00 00  00 00 00  00 00 00`.

Multiplication order (AGG `src/libs/agg/src/agg_trans_affine.cpp:70-82`): `A.multiply(B)` means "apply A first, then B". The renderer builds the final shape matrix as `shape.multiply(globalScale)` (`IconRenderer.cpp:569-570`), i.e. shape matrix first, then the uniform scale to the bitmap.

### 2.4 Colors

Colors are straight (non-premultiplied) 8-bit, in the order red, green, blue, alpha. The 4-byte case is read as one little-endian `uint32` straight into `rgb_color` (`FlatIconImporter.cpp:186`, `:252`), and `rgb_color` is `{red, green, blue, alpha}` in memory (`headers/os/interface/GraphicsDefs.h:42-46`), so the file order is R, G, B, A. Gray variants store one gray byte that is copied to R, G and B (`:181-183`).

## 3. Styles (`_ParseStyles`, `FlatIconImporter.cpp:280-334`)

A style record is a u8 type tag followed by a type-specific payload:

| type byte | name (`FlatIconFormat.h:26-30`) | payload | importer |
|---|---|---|---|
| 1 | `STYLE_TYPE_SOLID_COLOR` | R G B A (4 bytes) | `:293-297`, `_ReadColorStyle(alpha=true, gray=false)` `:186` |
| 2 | `STYLE_TYPE_GRADIENT` | gradient record, below | `:313-317`, `_ReadGradientStyle` `:206-277` |
| 3 | `STYLE_TYPE_SOLID_COLOR_NO_ALPHA` | R G B (3 bytes), alpha = 255 | `:298-302`, `:196-199` |
| 4 | `STYLE_TYPE_SOLID_GRAY` | gray, A (2 bytes); R=G=B=gray | `:303-307`, `:181-183` |
| 5 | `STYLE_TYPE_SOLID_GRAY_NO_ALPHA` | gray (1 byte); R=G=B=gray, A=255 | `:308-312`, `:192-194` |
| anything else | unknown | u16 little-endian length N, then N bytes (skipped) | `:318-325` |

Unknown style types are skipped but the style is NOT added to the container, so every later style's index shifts down by one. Do not emit unknown types.

### 3.1 Gradient record

```
u8   gradientType        (0..5, table below)
u8   gradientFlags
u8   stopCount           (use >= 1; see below)
[6 x float24]            gradient matrix, present iff flags & 0x02      (:230-233)
stopCount x stop:
    u8 offset            position = offset / 255.0                      (:270)
    color bytes          depends on flags (below)
```

(`:215-271`.) There is no interpolation-mode byte and no "inherit transformation" byte in the file; the importer leaves the defaults: interpolation `INTERPOLATION_SMOOTH` (`style/GradientTransformable.cpp:36`) and inherit-transformation `true` (`:37`).

Gradient type byte (`style/GradientTransformable.h:28-35`, cast directly at `FlatIconImporter.cpp:227`): 0 = LINEAR, 1 = CIRCULAR, 2 = DIAMOND, 3 = CONIC, 4 = XY, 5 = SQRT_XY. Values > 5 are not validated and fall through the renderer's `switch` without generating colors (`IconRenderer.cpp:210-247`), leaving the span uninitialized: never emit them.

Gradient flags (`FlatIconFormat.h:40-45`; note bit 0 is unused in every flag enum):

| bit | value | name | effect |
|---|---|---|---|
| 1 | 0x02 | `GRADIENT_FLAG_TRANSFORM` | 6 x float24 matrix follows the stop count |
| 2 | 0x04 | `GRADIENT_FLAG_NO_ALPHA` | stops have no alpha byte (alpha = 255) |
| 3 | 0x08 | `GRADIENT_FLAG_16_BIT_COLORS` | "not yet used" (`FlatIconFormat.h:43`); the importer ignores it and still reads 8-bit colors. Never set it |
| 4 | 0x10 | `GRADIENT_FLAG_GRAYS` | stops store one gray byte instead of R G B |

Stop color bytes (`:238-268`), after the 1-byte offset:

| alpha present (NO_ALPHA clear) | gray (GRAYS set) | bytes | order |
|---|---|---|---|
| yes | no | 4 | R G B A (`:252`) |
| yes | yes | 2 | gray A (`:247-250`) |
| no | no | 3 | R G B (`:262-264`) |
| no | yes | 1 | gray (`:257-260`) |

Stop semantics:
- Stops are inserted sorted by offset (`GradientTransformable.cpp:242-259`, stable for equal offsets), so the file order need not be sorted.
- Use at least one stop. With zero stops `MakeGradient` returns without filling the 256-entry color table (`GradientTransformable.cpp:408-411`), so the gradient renders uninitialized memory.
- The renderer builds a 256-entry table (built in `style/Style.cpp:160,251` via `Gradient::MakeGradient`, `style/GradientTransformable.cpp:406-518`). Before the first stop and after the last stop the table is filled with the end stop's color (pad). Table index for the first stop's end is `floor(256*offset + 0.5)` (`:420`), interpolated segment ends use `floor(255*offset + 0.5)` (`:464`).
- Interpolation between stops is NOT linear. With the default `INTERPOLATION_SMOOTH`, the weight of the next stop is an ease-in/ease-out quadratic of the linear progress `u`: `w = 2u^2` for `u < 0.5`, else `w = 1 - 2(1-u)^2` (`gauss()` at `:390-402`, applied at `:492-494`). Blending is per 8-bit channel in the stored color space (the `GAMMA_BLEND` alternative at `:470-488` is guarded by a macro that is not defined anywhere in this tree, so it is compiled out; inferred). Colors are then converted with the renderer's gamma table (`Style.cpp:304-323`).
- A style with any stop alpha < 255 (or a solid alpha < 255) counts as transparent, which affects pass batching only (section 7.3).

### 3.2 Gradient geometry: the untransformed gradient space

The gradient function evaluates in a "gradient space". A device pixel centre `(x+0.5, y+0.5)` is mapped into that space by the INVERSE of this forward chain (`IconRenderer.cpp:251-290` merges, `:133-134` inverts; `CompoundStyleTransformer.cpp:36-60`):

```
gradient space  --(gradient matrix, if flag 0x02 else identity)-->
                --(each PERSPECTIVE transformer of the shape, in list order; affine/stroke/contour do not apply)-->
                --(shape matrix or translation, else identity)-->
                --(uniform scale  bitmapWidth / 64)-->  device pixels
```

So with an identity gradient matrix the gradient lives in the SAME coordinate system as the shape's path points (the shape-local space, before the shape matrix), and it moves/scales with the shape's matrix or translation (the importer never sets "do not inherit", so `IconRenderer.cpp:579-587` always takes the inheriting `else` branch). The affine path transformer does NOT move the gradient (`AffineTransformer` is not a `StyleTransformer`); the perspective transformer does (`PerspectiveTransformer.h:40-42`).

Offset (table position t in [0,1], 256 entries, clamped) as a function of gradient-space point `(gx, gy)`. These follow from `IconRenderer.cpp:210-247` (the `start`/`end` arguments) and the AGG functions at `AGG/agg_span_gradient.h:313-372` and the generator at `:89-106` (index = `(d - d1) * 256 / (d2 - d1)`, d in 1/16 units):

| type | AGG function, `[start,end]` | offset 0 at | offset 1 at | formula |
|---|---|---|---|---|
| 0 LINEAR | `gradient_x`, `[-64, 64]` | gx = -64 | gx = +64 | `t = (gx + 64) / 128` (independent of gy) |
| 1 CIRCULAR | `gradient_radial`, `[0, 64]` | the origin | radius 64 | `t = hypot(gx, gy) / 64` |
| 2 DIAMOND | `gradient_diamond`, `[0, 64]` | the origin | max-norm 64 (square) | `t = max(abs(gx), abs(gy)) / 64` |
| 3 CONIC | `gradient_conic`, `[0, 64]` | +gx axis | -gx axis | `t = abs(atan2(gy, gx)) / pi` (symmetric about the gx axis) |
| 4 XY | `gradient_xy`, `[0, 64]` | on the axes | abs(gx*gy) = 4096 | `t = abs(gx * gy) / 4096` |
| 5 SQRT_XY | `gradient_sqrt_xy`, `[0, 64]` | on the axes | abs(gx*gy) = 4096 | `t = sqrt(abs(gx * gy)) / 64` |

Consequences: with the identity matrix a LINEAR gradient spans x = -64..+64, so the 0..64 canvas only sees t = 0.5..1.0, and a CIRCULAR gradient is centred at the icon's top-left corner. You almost always need the matrix flag. Recipes (both checked numerically in Appendix A):
- LINEAR from point P0 to point P1 (t = 0 at P0, t = 1 at P1, perpendicular to P0-P1 is constant): `L = |P1-P0|`, `s = L/128`, `(c, n) = (dx/L, dy/L)`, matrix `= [s*c, s*n, -s*n, s*c, (x0+x1)/2, (y0+y1)/2]`.
- CIRCULAR with centre C and radius R (t = 1 at distance R): `[R/64, 0, 0, R/64, Cx, Cy]` (use different x/y scales for an ellipse).
- DIAMOND with half-size R: same as circular. XY and SQRT_XY: the +-64 square scaled by `R/64`, same matrix.
- The 256-entry table means a gradient has at most 256 distinct colors; samples are taken at pixel centres.

## 4. Paths (`_ParsePaths`, `FlatIconImporter.cpp:391-438`)

A path record:

```
u8   flags            (FlatIconFormat.h:47-51)
u8   pointCount       (0..255)
...  point data, layout chosen by flags
```

Path flags: bit 0 (0x01) unused; `PATH_FLAG_CLOSED` = 0x02; `PATH_FLAG_USES_COMMANDS` = 0x04; `PATH_FLAG_NO_CURVES` = 0x08. Layout selection (`:411-420`) is: if NO_CURVES is set -> layout B; else if USES_COMMANDS is set -> layout C; else layout A. NO_CURVES wins over USES_COMMANDS if both are set. Unknown bits are ignored.

All coordinates are absolute `coord` values (section 2.1) in the shape-local space; none are relative offsets.

### 4.1 Layout A - plain points with control points (flags & 0x0C == 0) (`read_path_curves`, `:355-378`)

Per point, six coords in this exact order: `x y   inX inY   outX outY`, i.e. point, then incoming ("in") handle, then outgoing ("out") handle. Size = pointCount x 6 coords. For a corner point set both handles equal to the point.

### 4.2 Layout B - no curves (flags & 0x08) (`read_path_no_curves`, `:338-351`)

Per point two coords: `x y`. Handles are set equal to the point (`VectorPath::AddPoint(point)` -> `_SetPoint`, `shape/VectorPath.cpp:1036-1045`), so every segment is a straight line. Smallest encoding for polygons.

### 4.3 Layout C - command based (flags & 0x04, NO_CURVES clear) (`PathCommandQueue::Read`, `flat_icon/PathCommandQueue.cpp:94-164`)

```
ceil(pointCount / 4) command bytes   (:109   commandBufferSize = (pointCount + 3) / 4)
then, for each point in order, its payload (all coords)
```

All command bytes come FIRST, then all point payloads (`PathCommandQueue::Write` emits the command buffer and then the point buffer, `:89`). Each command is 2 bits, packed four per byte with the FIRST point's command in the LOW bits: command k lives in byte `k / 4`, at bit offset `2 * (k % 4)`: `cmd = (byte >> (2*(k%4))) & 3` (`_ReadCommand`, `:257`; writer `fCommandByte |= command << fCommandPos`, `:226`, `fCommandPos += 2`). The last byte is zero-padded in its upper bits.

Commands (`FlatIconFormat.h:53-58`) and payloads (`:125-154`); `last` is the previous point's POINT (not its handle) and starts as (0, 0) (`:113`):

| value | name | payload | resulting point / in / out |
|---|---|---|---|
| 0 | `PATH_COMMAND_H_LINE` | 1 coord: x | point = (x, last.y); in = out = point |
| 1 | `PATH_COMMAND_V_LINE` | 1 coord: y | point = (last.x, y); in = out = point |
| 2 | `PATH_COMMAND_LINE` | 2 coords: x y | point = (x, y); in = out = point |
| 3 | `PATH_COMMAND_CURVE` | 6 coords: x y inX inY outX outY | as given (same order as layout A) |

Canonical writer rule (`PathCommandQueue::Write`, `:59-78`): if `in == point == out` then (`point.x == last.x` -> V_LINE, else `point.y == last.y` -> H_LINE, else LINE), otherwise CURVE; `last = point`. Because `last` starts at (0,0), a first point with x = 0 may be written as V_LINE and with y = 0 as H_LINE. An encoder should compare quantized values (the decoder only sees quantized coordinates). Both reader and writer abort at 255 commands (`PathCommandQueue.cpp:220-224,245-249`), which cannot be reached because pointCount is a u8 (max 255).

### 4.4 Geometry, "closed", and open paths

- A path is ONE contiguous subpath. Draw multiple contours by using multiple paths in one shape.
- After reading, the importer calls `path->CleanUp()` and only THEN `SetClosed(true)` if the flag is set (`:427-429`). Consequently the "drop the last point if it equals the first" rule inside `CleanUp` (`shape/VectorPath.cpp:899-906`, which requires `fClosed`) never fires on import: do not repeat the first point at the end of a closed path. `CleanUp` still merges consecutive identical points that have no handles (`:908-922`) and recomputes the (unused here) `connected` flag.
- Segments (`get_path_storage`, `shape/VectorPath.cpp:50-72`): a path with fewer than 2 points draws nothing (the function returns false and adds nothing). Otherwise `move_to(p0)`, then for i = 1..n-1 a CUBIC Bezier `curve4(p[i-1].out, p[i].in, p[i])`; so a segment from point A to point B uses A's out handle as first control point and B's in handle as second control point. Straight segments are cubics whose controls coincide with their endpoints. For an SVG cubic `P0 C1 C2 P1`: set `P0.out = C1`, `P1.in = C2`.
- If CLOSED is set: one more cubic `curve4(p[n-1].out, p[0].in, p[0])` is appended (so the closing edge may be curved) and the polygon is closed (`:62-66`).
- If CLOSED is not set the path stays open in the path data, but when the shape is FILLED the renderer closes it anyway with a straight edge from the last point back to the first: `PathSource::Update` calls `close_polygon()` after every path unless `leavePathsOpen` (`transformer/PathSource.cpp:68-77`), and `leavePathsOpen` is `WantsOpenPaths()` of the end of the transformer chain, which is false for a plain path (`PathSource.cpp:49-53`). So for fills, CLOSED only changes the closing edge from a straight line to a (possibly curved) cubic using last.out / first.in.
- If the shape has a STROKE transformer anywhere in its list, `WantsOpenPaths()` is true all the way down the chain (`StrokeTransformer.cpp:115-119`; other `PathTransformer`s forward it, `PathTransformer.h:39-40`), so open paths stay open and get line caps at both ends; closed paths get joins at the seam and no caps. A CONTOUR transformer closes its input itself (inferred from `agg_vcgen_contour.cpp:80`, `m_src_vertices.close(true)`).
- Fill rule is non-zero winding (section 7.2): a hole requires opposite winding direction to its outer contour.

## 5. Shapes (`_ParseShapes`, `_ReadPathSourceShape`, `FlatIconImporter.cpp:535-667`)

A shape record (`:643-649`, `:541-624`):

```
u8   type = 10                      SHAPE_TYPE_PATH_SOURCE (FlatIconFormat.h:32); other values: u16 length N + N bytes skipped, shape dropped (:651-658)
u8   styleIndex                     index into the PARSED styles (:549)
u8   pathCount                      number of path references
u8   pathIndex[pathCount]           indices into the paths section, drawn in this order (:566-582)
u8   flags                          (:586)
-- optional blocks, in exactly this order, each only if its flag is set --
[flags & 0x02]  6 x float24         shape matrix (section 2.3)                          (:591-594)
[else flags & 0x20]  2 x coord      shape translation: tx, ty                           (:595-599)
[flags & 0x08]  u8 minScale, u8 maxScale                                              (:601-609)
[flags & 0x10]  u8 transformerCount, then that many transformer records               (:612-624)
```

Shape flags (`FlatIconFormat.h:60-66`; bit 0 unused):

| value | name | payload |
|---|---|---|
| 0x02 | `SHAPE_FLAG_TRANSFORM` | 6 x float24 matrix |
| 0x04 | `SHAPE_FLAG_HINTING` | none (flag only, `:589`) |
| 0x08 | `SHAPE_FLAG_LOD_SCALE` | 2 bytes: min, max |
| 0x10 | `SHAPE_FLAG_HAS_TRANSFORMERS` | count byte + transformers |
| 0x20 | `SHAPE_FLAG_TRANSLATION` | 2 coords |

Order notes: the payload order is fixed (matrix-or-translation, then LOD, then transformers) regardless of flag bit order. TRANSFORM and TRANSLATION are mutually exclusive: it is `if (TRANSFORM) ... else if (TRANSLATION)` (`:591-599`), so if both are set the translation payload is not consumed and the stream desynchronizes. Set at most one. HINTING has no payload and is read before the blocks (`:589`). Defaults when absent: identity transform, hinting off, min 0.0, max 4.0 (`shape/PathSourceShape.cpp:32-33`), no transformers.

References and semantics:
- `styleIndex` must be < the number of styles actually parsed, otherwise the whole import fails (`:552-556` returns NULL, `_ParseShapes` returns `B_NO_MEMORY`, `:648-650`).
- A `pathIndex` that does not exist is only skipped with a printf (`:576-580`). The same path index twice in one shape is silently dropped for the duplicate (`generic/Container.h:129`, `AddItem` refuses an item already present).
- All of a shape's paths are appended into one AGG path (`transformer/PathSource.cpp:65-79`) and filled/stroked together with the shape's single style; shapes may share paths and styles.
- Matrix/translation: a translation is `TranslateBy`, i.e. the matrix `[1 0 0 1 tx ty]` (`transformable/Transformable.cpp:252-259`). A matrix is stored/applied as in section 2.3.

### 5.1 LOD min/max scale bytes (`:601-609`)

`shape->SetMinVisibilityScale(minScale / 63.75); shape->SetMaxVisibilityScale(maxScale / 63.75);` (63.75 = 255/4). Byte 0 -> 0.0, byte 255 -> 4.0 exactly; resolution 1/63.75 = 0.0157 scale units (about 1 px at the 64-px size). The comparison against the render scale is section 7.4.

### 5.2 Transformers: framing (`_ReadTransformer`, `:441-532`)

Each transformer record is `u8 type` + payload: `TRANSFORMER_TYPE_AFFINE` = 20, `CONTOUR` = 21, `PERSPECTIVE` = 22, `STROKE` = 23 (`FlatIconFormat.h:34-37`). An unknown type reads a u16 little-endian length and skips that many bytes; the transformer is dropped but parsing continues (`:523-531`). A transformer whose payload is truncated also returns NULL without failing the shape (`:472-478`, `:508-514`), leaving the stream misaligned, so subsequent parsing will fail or produce garbage. The count byte is not validated against anything.

Order of application: the list is chained in file order, first transformer closest to the path: `source = pathSource; for each transformer t: t.SetSource(source); source = t` (`shape/Shape.cpp:454-461`). The shape matrix is applied AFTER the whole chain (section 7.2).

### 5.3 Stroke transformer (type 23) (`:501-522`)

```
u8 width        stroke width  = width - 128.0        (:515)   integer units only, range -128..127; 128 = width 0
u8 lineOptions  lineJoin = lineOptions & 15 (:516), lineCap = lineOptions >> 4 (:518)
u8 miterLimit   stroke->miter_limit(miterLimit)  raw unsigned byte as a ratio (:520); real icons use 4
```

- Corpus: widths 129..136 (1..8 units) dominate (129 = 1 unit is the most common), options 0x00 (most), 0x02, 0x22, miter limit always 4.
- Width is the FULL line width (AGG `math_stroke::width(w)` stores `w * 0.5`, `AGG/agg_math_stroke.h:136-139`) in the path's local units, before the shape matrix and the bitmap scale. Fractional widths are not representable. Use positive widths; negative/zero widths are unexercised (inferred: avoid).
- A stroked shape draws only the stroke outline in the shape's style; to fill and stroke, use two shapes (they may share the path).
- Enums come from AGG (`AGG/agg_math_stroke.h:28-44`):

| `agg::line_join_e` | value | | `agg::line_cap_e` | value |
|---|---|---|---|---|
| `miter_join` | 0 | | `butt_cap` | 0 |
| `miter_join_revert` | 1 | | `square_cap` | 1 |
| `round_join` | 2 | | `round_cap` | 2 |
| `bevel_join` | 3 | | | |
| `miter_join_round` | 4 | | | |

  Icon-O-Matic's UI only offers joins 0, 2, 3 and caps 0, 1, 2 (`transformer/StrokeTransformer.cpp:180-196`). `lineOptions` examples: 0x00 = miter join + butt cap; 0x02 = round join + butt cap; 0x22 = round join + round cap; 0x13 = bevel join (3) + square cap (1). The inner-join mode and inner miter limit are not in the file; defaults are `inner_miter` and 1.01 (`AGG/agg_math_stroke.h:122-133`). The importer never sets `shorten`.

### 5.4 Contour transformer (type 21) (`:466-483`)

```
u8 width        contour width = width - 128.0     (:479)  integer units
u8 lineJoin     whole byte cast to agg::line_join_e (:480)  (NO cap nibble here)
u8 miterLimit   raw byte (:481)
```

The constructor enables `auto_detect_orientation(true)` (`transformer/ContourTransformer.cpp:34`). The result is an offset outline of the (closed) path at distance `width`. The sign convention (positive = grow vs shrink) depends on AGG's orientation detection (`agg_vcgen_contour.cpp:83-93`); I did not verify it by rendering. Inferred from the corpus (9 uses, byte triples `81 00 04` x5, `82 00 04`, `84 00 04`, `85 00 04`, `86 00 04`, i.e. widths +1..+6 with miter join and limit 4; first one is `flag-aw` in `src/kits/CountryFlags.rdef`) that positive grows the shape outward by roughly that many units; test empirically before relying on it.

### 5.5 Affine transformer (type 20) (`:449-465`) - SURPRISING ENCODING, not in corpus

Payload is SIX raw little-endian IEEE-754 float32 values (24 bytes), read with `buffer.Read(float&)` (`:454-462`; `LittleEndianBuffer.cpp:217-227`), NOT float24. Order is the matrix order of section 2.3 (`affine->load_from(matrix)` at `:463`; `AffineTransformer` derives from `trans_affine`). It transforms the path vertices at its position in the chain but does not affect the gradient. Because this is the only place raw float32 is used and no real icon exercises it, prefer the shape matrix (flag 0x02) over an affine transformer. If you do emit one: `struct.pack('<6f', a, b, c, d, e, f)`.

### 5.6 Perspective transformer (type 22) (`:484-500`) - supported, not in corpus

Payload is NINE float24 values (27 bytes). The importer supports it. `trans_perspective::load_from` order is `[sx, shy, w0, shx, sy, w1, tx, ty, w2]` (`AGG/agg_trans_perspective.h:612-619`) and the transform is `x' = (x*sx + y*shx + tx) / (x*w0 + y*w1 + w2)`, `y' = (x*shy + y*sy + ty) / (x*w0 + y*w1 + w2)` (`:571-578`). In this build (no `ICON_O_MATIC`) it is a plain matrix applied to path vertices in chain position, with no validity check (`transformer/PerspectiveTransformer.cpp:27-44,136-146`); a zero denominator gives inf/NaN geometry. Unlike affine it is also a `StyleTransformer` (`PerspectiveTransformer.h:40-42`), so it is applied to the gradient too (section 3.2). Identity: `40 00 00 | 00 00 00 | 00 00 00 | 00 00 00 | 40 00 00 | 00 00 00 | 00 00 00 | 00 00 00 | 40 00 00`.

## 6. Importer limits and failure behavior

| item | limit / behavior | source |
|---|---|---|
| styles, paths, shapes per icon | 255 each (u8 count) | `FlatIconImporter.cpp:284,395,637` |
| points per path | 255 (u8) | `:401` |
| path references per shape | 255 (u8) | `:542` |
| gradient stops | 255 (u8) | `:217` |
| transformers per shape | 255 (u8) | `:614` |
| stream import size | `size <= 0` or `size > 256 * 1024` -> `B_BAD_VALUE` | `:69-71` (only the `BPositionIO` overload) |
| buffer import (what `GetVectorIcon` and resources use) | no size check inside the importer | `:88-103` |
| attribute size (node attribute path) | `> 512 * 1024` -> `B_BAD_VALUE` | `IconUtils.cpp:407-409` |
| attribute type | must equal `B_VECTOR_ICON_TYPE` else `B_BAD_TYPE` | `IconUtils.cpp:402-405` |
| `GetVectorIcon(buffer,size,...)` | `size == 0` -> `B_BAD_VALUE` | `IconUtils.cpp:443-444` |

What makes an icon be rejected (whole icon fails; nothing is rendered; for a non-`ncif` blob the code then tries the Icon-O-Matic message format and fails, `IconUtils.cpp:466-475`):
1. First four bytes are not `6E 63 69 66` (`B_BAD_TYPE`, `FlatIconImporter.cpp:112-114`).
2. Any read past the end of the buffer in the styles, paths or shapes sections (`B_ERROR` / `B_NO_MEMORY`). Count bytes are trusted; a count that promises more records than the data holds fails.
3. A shape whose `styleIndex` is >= the number of styles parsed (`:552-556`).
4. A shape of unknown type with a bad length, or other mis-framing.
5. Not rejected: bad path index (ignored), unknown style/shape/transformer types (skipped via u16 length), trailing garbage, duplicate/unused styles or paths, zero shapes.

Unused styles or paths are parsed into the icon and then simply never referenced; they cost bytes only. Because unknown styles are skipped without being added, style indices are positions among the successfully parsed styles. Path indices are positions in the paths section (every path record, even one with fewer than 2 points, occupies an index).

## 7. Rendering semantics

### 7.1 Canvas and bitmap mapping

- The design grid is 64 x 64 icon units, origin at the TOP-LEFT, +x right, +y DOWN. `BIconUtils::GetVectorIcon` renders with `renderer.SetScale((bounds.Width() + 1.0) / 64.0)` (`IconUtils.cpp:479`): a uniform scale by bitmapPixelWidth/64 with no translation or centering (`IconRenderer.cpp:475-480`); the bitmap height is not used (non-square bitmaps just show more or less of the grid). 16 x 16 -> scale 0.25 (1 pixel = 4 units); 32 x 32 -> 0.5 (1 px = 2 units); 48 -> 0.75; 64 -> 1.0; 128 -> 2.0; 256 -> 4.0.
- Pixel i covers device range [i, i+1) (AGG convention, inferred); gradients are sampled at pixel centres (`AGG/agg_span_gradient.h:93`, `begin(x+0.5, y+0.5, ...)`). Geometry outside 0..64 is allowed and is clipped by the bitmap (`IconRenderer.cpp:424-425`); that is why 1-byte coordinates reach -32..95.
- The result is a B_RGBA32 bitmap (BGRA byte order, `pixfmt_bgra32`, `IconRenderer.h:40-41`), cleared to transparent (0,0,0,0) first (`IconRenderer.cpp:400,544-547`). `Demultiply()` is deliberately not called (`IconUtils.cpp:490-496`), so semi-transparent pixels are effectively premultiplied (inferred from that comment). For B_CMAP8 targets the RGBA result is converted afterwards and only with no downscaling (`IconUtils.cpp:482-488, 896-903`).

### 7.2 Per-shape pipeline (`IconRenderer.cpp:562-617`, `shape/Shape.cpp:449-470`, `transformer/PathSource.cpp:65-79`)

1. The shape's paths (in `pathIndex` order) are concatenated into one path; each path with >= 2 points becomes `move_to` + one cubic per consecutive pair (+ closing cubic if CLOSED), then close_polygon unless a stroke is in the chain (section 4.4). Cubics are flattened to line segments (AGG `conv_curve`, `PathSource.h:25-26`) with an approximation scale that follows the transformers and the global scale.
2. The transformers run in file order on that path (section 5.2).
3. The shape matrix (or translation) is applied, combined with the global scale: `Transformable transform(*shape); transform.multiply(fGlobalTransform)` (`:569-570`), i.e. shape matrix FIRST, then the uniform scale. The vertex source is wrapped as `conv_transform<VertexSource, Transformable>` (`:526,609`): transformers first, then this transform. Consequently stroke/contour widths are in path-local units and are scaled by the shape matrix and by the bitmap scale.
4. If the HINTING flag is set, every resulting vertex is snapped: `x = floor(x + 0.5); y = floor(y + 0.5)` (`HintingTransformer`, `:383-391`; `:610-615`). Because curves are already flattened at this point, every flattened vertex is snapped, so use hinting only on straight-edged shapes (rectangles etc.) and expect distortion on curves.
5. The result is rasterized with AGG's compound rasterizer with its default fill rule, NON-ZERO winding (`AGG/agg_rasterizer_compound_aa.h:106`: `m_filling_rule(fill_non_zero)`; `IconRenderer.cpp` never calls `filling_rule()`). Holes therefore need opposite winding to the outer contour. Coverage is anti-aliased with 256 levels (`aa_shift = 8`).
6. Compositing happens in a gamma-2.2 space: colors are converted through `GammaTable(2.2)` before blending (`IconRenderer.cpp:403,176-179`; gradient table `Style.cpp:304-323`) and the framebuffer is converted back with `apply_gamma_inv` at the end (`:622-623`). Semi-transparent colors therefore look lighter/different than naive sRGB-space blending would give (inferred from the gamma code, not rendered).

### 7.3 Draw order and transparency

- Shapes are processed in file order (index 0 first) and later shapes are drawn on TOP of earlier ones (`IconRenderer.cpp:562-618`; in the compound rasterizer the active styles are sorted descending, `AGG/agg_rasterizer_compound_aa.h:580-581`, and the renderer lets the highest style index claim coverage first, `AGG/agg_renderer_scanline.h:567-599`; each shape gets an increasing style index, `IconRenderer.cpp:604-605`).
- If a shape (other than the first, `i > 0`) has a style with any transparency (solid alpha < 255, or any gradient stop alpha < 255; `Style.cpp:210-218`), all previously queued shapes are flushed first (`:594-602`), so a semi-transparent shape blends over everything below it exactly like a painter's algorithm. Visually: file order is painter's order, back to front.
- A shape that is not `Visible` at the current scale is skipped entirely (`:565-567`).
- Each shape has exactly one style (a solid color or a gradient); there is no separate stroke paint.

### 7.4 LOD min/max visibility - exactly how it is compared

```
// shape/PathSourceShape.cpp:173-178
bool PathSourceShape::Visible(float scale) const {
    return scale >= MinVisibilityScale()
        && (scale <= MaxVisibilityScale() || MaxVisibilityScale() >= 4.0f);
}
// IconRenderer.cpp:565
if (!shape->Visible(fGlobalTransform.scale())) continue;
```

`fGlobalTransform.scale()` is the uniform scale factor `bitmapWidth / 64` (AGG `trans_affine::scale()` of a uniform scaling s is s, `AGG/agg_trans_affine.h:319-324`). Thresholds are `byte / 63.75`. So a shape is visible iff `W/64 >= minByte/63.75` and (`W/64 <= maxByte/63.75` or `maxByte/63.75 >= 4.0`, i.e. maxByte == 255), where W is the bitmap width in pixels.

Cookbook (verified by brute force in Appendix A.3: every P in 1..255 for `lod_min_byte`, 1..253 for `lod_max_byte`, against every bitmap width 1..399, emulating the float32 storage and the exact `Visible()` expression):
- Visible only at widths >= P pixels (hidden below P): `minByte = floor(P * 63.75 / 64)`. For P = 32: `minByte = 31` (31/63.75 = 0.4863 <= 0.5 shows at W = 32; W = 31 gives 0.4844 < 0.4863 -> hidden). Note `minByte = 32` would be WRONG: 32/63.75 = 0.5020 > 0.5 hides the shape at exactly 32 px. For P = 16: minByte 15. For P = 64: 63. Write `maxByte = 255`.
- Visible only at widths <= P pixels (hidden above P): `maxByte = ceil(P * 63.75 / 64)` (and `minByte = 0`), but NOT 255 (255 means unbounded). For P = 32: maxByte 32 (0.5020 >= 0.5 visible at 32; W = 33 -> 0.5156 > 0.5020 hidden). For P = 16: 16.
- Both: set both bytes. Flag 0x08 is required; without it min = 0 and max = 4.0 (always visible at every size).
- Real use in the corpus (44 shapes): min/max pairs `20 FF` (decimal 32, 255) x34, `15 FF` (21, 255) x8, `1F FF` (31, 255) x1 and `00 15` (0, 21) x1. By the code above, min byte 32 means "hidden at 32 px and below, shown from 33 px" (32/63.75 = 0.5020 > 0.5), min 21 means hidden at 21 px and below (shown from 22 px), and max 21 means shown up to 21 px (21/64 = 0.328 <= 0.3294) and hidden from 22 px. So the 34 shapes with min byte 32 are hidden at exactly 32 px, whereas byte 31 would show them there; whether the exporter's rounding of 0.5 * 63.75 = 31.875 up to 32 was intended is unknown. Example of a `15 FF` user: `PlaylistIcon` in `src/apps/mediaplayer/MediaPlayer.rdef`.

## 8. Complete examples

### 8.1 One solid-color triangle (25 bytes), annotated byte by byte

Icon: one red (255,0,0,255) style, one closed triangle path without curves with vertices (32,8), (56,56), (8,56), one shape.

```
6E 63 69 66 01 01 FF 00 00 FF 01 0A 03 40 28 58 58 28 58 01 0A 00 01 00 00
```

| offset | bytes | meaning |
|---|---|---|
| 0x00 | 6E 63 69 66 | magic "ncif" |
| 0x04 | 01 | styleCount = 1 |
| 0x05 | 01 | style 0 type 1 = SOLID_COLOR |
| 0x06 | FF | R = 255 |
| 0x07 | 00 | G = 0 |
| 0x08 | 00 | B = 0 |
| 0x09 | FF | A = 255 |
| 0x0A | 01 | pathCount = 1 |
| 0x0B | 0A | path 0 flags = 0x0A = CLOSED (0x02) + NO_CURVES (0x08) |
| 0x0C | 03 | pointCount = 3 |
| 0x0D | 40 | x = 32 (1-byte coord: 32 + 32 = 64 = 0x40) |
| 0x0E | 28 | y = 8 (8 + 32 = 40 = 0x28) |
| 0x0F | 58 | x = 56 (56 + 32 = 88 = 0x58) |
| 0x10 | 58 | y = 56 |
| 0x11 | 28 | x = 8 |
| 0x12 | 58 | y = 56 |
| 0x13 | 01 | shapeCount = 1 |
| 0x14 | 0A | shape type 10 = PATH_SOURCE |
| 0x15 | 00 | styleIndex = 0 |
| 0x16 | 01 | pathCount (in the shape) = 1 |
| 0x17 | 00 | pathIndex 0 |
| 0x18 | 00 | shape flags = 0 (no matrix, no hinting, no LOD, no transformers) |

As an rdef (the hex string is the same 25 bytes, no spaces): `resource vector_icon { $"6E6369660101FF0000FF010A03402858582858" $"010A00010000" };`

### 8.2 Gradient, command path with a curve, open stroked path, translation, LOD (88 bytes)

A rounded-corner "D" shape (path 0) filled with a vertical orange gradient, plus a white open polyline (path 1) drawn as a 3-unit round-joined round-capped stroke, translated by (0, 4), visible only at widths >= 32 px.

```
6E 63 69 66 02 02 00 06 02 00 00 00 3D 00 00 BD 00 00 00 00 00 4A 00 00 4A 00 00 00 FF C8 00 FF FF 50 00 03 FF FF FF 02 06 05 7E 00 30 28 48 28 48 28 51 28 58 38 58 2F 58 38 58 30 08 03 34 48 40 3C 4C 48 02 0A 00 01 00 00 0A 01 01 01 38 20 24 1F FF 01 17 83 22 04
```

| offset | bytes | meaning |
|---|---|---|
| 0x00 | 6E 63 69 66 | magic |
| 0x04 | 02 | styleCount = 2 |
| 0x05 | 02 | style 0: type 2 = GRADIENT |
| 0x06 | 00 | gradient type 0 = LINEAR |
| 0x07 | 06 | gradient flags 0x06 = TRANSFORM (2) + NO_ALPHA (4) |
| 0x08 | 02 | stop count = 2 |
| 0x09 | 00 00 00 | matrix m0 sx = 0.0 (float24) |
| 0x0C | 3D 00 00 | m1 shy = 0.375 |
| 0x0F | BD 00 00 | m2 shx = -0.375 |
| 0x12 | 00 00 00 | m3 sy = 0.0 |
| 0x15 | 4A 00 00 | m4 tx = 32.0 |
| 0x18 | 4A 00 00 | m5 ty = 32.0 |
| 0x1B | 00 FF C8 00 | stop 0: offset 0x00 (t=0), R=255 G=200 B=0 (no alpha byte) |
| 0x1F | FF FF 50 00 | stop 1: offset 0xFF (t=1), R=255 G=80 B=0 |
| 0x23 | 03 FF FF FF | style 1: type 3 = SOLID_COLOR_NO_ALPHA, white |
| 0x27 | 02 | pathCount = 2 |
| 0x28 | 06 05 | path 0: flags 0x06 = CLOSED + USES_COMMANDS; pointCount = 5 |
| 0x2A | 7E 00 | command bytes: 0x7E = 0b01_11_11_10 = point0 LINE(2), point1 CURVE(3), point2 CURVE(3), point3 V_LINE(1) (low bits first); 0x00 = point4 H_LINE(0) |
| 0x2C | 30 28 | point 0 LINE: x=16, y=8 |
| 0x2E | 48 28 48 28 51 28 | point 1 CURVE: point (40,8), in (40,8), out (49,8) |
| 0x34 | 58 38 58 2F 58 38 | point 2 CURVE: point (56,24), in (56,15), out (56,24) |
| 0x3A | 58 | point 3 V_LINE: y=56 (x stays 56) |
| 0x3B | 30 | point 4 H_LINE: x=16 (y stays 56) |
| 0x3C | 08 03 | path 1: flags 0x08 = NO_CURVES, open; pointCount = 3 |
| 0x3E | 34 48 40 3C 4C 48 | points (20,40), (32,28), (44,40) |
| 0x44 | 02 | shapeCount = 2 |
| 0x45 | 0A 00 01 00 00 | shape 0: type 10, style 0, 1 path (index 0), flags 0 |
| 0x4A | 0A 01 01 01 | shape 1: type 10, style 1, 1 path (index 1) |
| 0x4E | 38 | flags 0x38 = LOD_SCALE (8) + HAS_TRANSFORMERS (16) + TRANSLATION (32) |
| 0x4F | 20 24 | translation (0, 4) as two coords |
| 0x51 | 1F FF | LOD min byte 31 (hidden below 32 px), max byte 255 (unbounded) |
| 0x53 | 01 | transformerCount = 1 |
| 0x54 | 17 83 22 04 | type 23 STROKE; width byte 0x83 = 131 -> 3.0; options 0x22 = join 2 (round) + cap 2 (round) << 4; miter limit 4 |

The gradient matrix was produced with the LINEAR recipe of section 3.2 for P0 = (32, 8) and P1 = (32, 56): `L = 48`, `s = 0.375`, `(c, n) = (0, 1)`, matrix `[0, 0.375, -0.375, 0, 32, 32]`, so t = 0 at y = 8 and t = 1 at y = 56. The path-0 shape is "D": line (16,8)-(40,8), a cubic to (56,24) with handles (49,8) and (56,15), then vertical to (56,56), horizontal to (16,56), and the closing edge back to (16,8) is straight because point 4's out handle and point 0's in handle equal their points.

## 9. Encoder checklist and the traps that bite

1. Magic is `6E 63 69 66` ("ncif"), not "ficn". There is no version, length, or trailer.
2. Flag bit 0 is unused everywhere: path CLOSED = 0x02, USES_COMMANDS = 0x04, NO_CURVES = 0x08; gradient TRANSFORM = 0x02, NO_ALPHA = 0x04, GRAYS = 0x10; shape TRANSFORM = 0x02, HINTING = 0x04, LOD = 0x08, TRANSFORMERS = 0x10, TRANSLATION = 0x20.
3. Coordinates: integer in -32..95 -> 1 byte `v + 32`; otherwise 2 bytes big-endian `0x8000 | round((v + 128) * 102)`. Never an unscaled 16-bit LE integer.
4. float24 is big-endian-first and flushes anything outside [2^-32, 2^32) (including exact 0.0 -> `00 00 00`, which is correct) to zero. Matrix order is `[a b c d e f]` (x' = a x + c y + e, y' = b x + d y + f), translation LAST.
5. Plain point layout order is point, IN handle, OUT handle (six coords). Command layout puts ALL 2-bit commands first (first point in the LOW bits of each byte), then all coordinates. H/V/LINE commands imply handles equal to the point and use the previous point (starting at (0,0)) for the missing coordinate. NO_CURVES overrides USES_COMMANDS.
6. A path needs >= 2 points to draw anything. Do not repeat the first point as the last point of a closed path. Open paths are still filled as if closed (straight closing edge). Fill rule is non-zero, so holes need opposite winding.
7. Gradients: a default (matrix-less) LINEAR gradient runs from x = -64 to +64 in shape-local space and a CIRCULAR one is centred at the origin: you nearly always need the matrix flag. The gradient moves with the shape matrix/translation but not with an affine path transformer. Interpolation between stops is eased (not linear). Never emit zero stops.
8. Stroke and contour widths are `byte - 128` whole units (not fractional), the stroke options byte packs join (low nibble) and cap (high nibble), and the contour join byte has no cap nibble. A stroked shape draws only the stroke.
9. The affine transformer (type 20) takes six raw float32 values, not float24; avoid it and use the shape matrix.
10. LOD: `byte / 63.75` is compared with `bitmapWidth / 64`. To hide a shape below 32 px use min byte 31 (not 32); max byte 255 means unbounded. The flag 0x08 must be set.
11. Do not set both TRANSFORM and TRANSLATION. Do not emit unknown style/shape/transformer types (skipped types shift style indices). A shape pointing at a missing style fails the whole icon. Limits: 255 of anything; unused styles/paths are harmless dead weight.
12. Later shapes are drawn on top. Use hinting only for straight-edged axis-aligned shapes (it snaps every flattened vertex to whole pixels).

## Appendix A. Python reference (executed and checked)

The code below was extracted from this file and executed: `selftest()` passes (it reproduces the byte strings of sections 2, 8.1 and 8.2 exactly, checks the gradient recipes and the LOD cookbook); in a separate check `decode_hvif` decoded all 261 corpus icons with zero trailing bytes, and re-encoding all 1098 corpus paths with `enc_path` (both `commands` and `curves` layouts, plus `nocurves` where applicable) decoded back to identical points; all 972 gradient-matrix float24 values in the corpus round-trip through `enc_f24` unchanged. It is a reference for the byte layouts (`enc_*` = builders, `dec_*` / `decode_hvif` = strict parsers), not a drop-in library.

### A.1 Builders

```python
import math
import struct

# ---- primitives (section 2) ----
def enc_coord(c):
    c = max(-128.0, min(192.0, float(c)))
    if c == int(c) and -32 <= c <= 95:                 # integer in -32..95 -> 1 byte
        return bytes([int(c) + 32])
    v = int(round((c + 128.0) * 102.0)) | 0x8000       # reference C++ truncates; round() is stabler
    return bytes([v >> 8, v & 0xFF])                    # big-endian pair, high bit set

def dec_coord(buf, pos):
    b0 = buf[pos]
    if b0 & 0x80:
        return (((b0 & 0x7F) << 8) | buf[pos + 1]) / 102.0 - 128.0, pos + 2
    return b0 - 32.0, pos + 1

def enc_f24(v):
    if not math.isfinite(v) or abs(v) > 3.0e38:
        return b'\x00\x00\x00'
    iv = struct.unpack('<I', struct.pack('<f', v))[0]
    sign = iv >> 31
    exp = ((iv >> 23) & 0xFF) - 127
    man = iv & 0x7FFFFF
    if exp >= 32 or exp < -32:                          # includes 0.0: becomes 00 00 00
        return b'\x00\x00\x00'
    sv = (sign << 23) | ((exp + 32) << 17) | (man >> 6)  # mantissa truncated, as the C++ does
    return bytes([(sv >> 16) & 0xFF, (sv >> 8) & 0xFF, sv & 0xFF])

def dec_f24(buf, pos):
    sv = (buf[pos] << 16) | (buf[pos + 1] << 8) | buf[pos + 2]
    if sv == 0:
        return 0.0, pos + 3
    sign = (sv & 0x800000) >> 23
    exp = ((sv & 0x7E0000) >> 17) - 32
    man = (sv & 0x1FFFF) << 6
    iv = (sign << 31) | ((exp + 127) << 23) | man
    return struct.unpack('<f', struct.pack('<I', iv))[0], pos + 3

def enc_matrix(m):
    """m = [a, b, c, d, e, f]: x' = a*x + c*y + e ; y' = b*x + d*y + f  (file order = AGG sx, shy, shx, sy, tx, ty)."""
    assert len(m) == 6
    return b''.join(enc_f24(v) for v in m)

# ---- styles (section 3) ----
def enc_style_solid(r, g, b, a=255, with_alpha=False):
    # type 1 (RGBA) if alpha is needed or requested, else the shorter type 3 (RGB)
    return bytes([1, r, g, b, a]) if (a != 255 or with_alpha) else bytes([3, r, g, b])

def enc_style_gradient(gtype, stops, matrix=None):
    """gtype 0 linear, 1 circular, 2 diamond, 3 conic, 4 xy, 5 sqrt_xy.
    stops: list of (offset 0.0..1.0, (r, g, b) or (r, g, b, a)). Alpha bytes are emitted only if some stop has alpha != 255."""
    assert 0 <= gtype <= 5 and 1 <= len(stops) <= 255
    use_alpha = any(len(c) == 4 and c[3] != 255 for _, c in stops)
    flags = (0x02 if matrix is not None else 0) | (0 if use_alpha else 0x04)
    out = bytes([2, gtype, flags, len(stops)])
    if matrix is not None:
        out += enc_matrix(matrix)
    for off, c in stops:
        out += bytes([max(0, min(255, int(round(off * 255))))]) + bytes(c[:3])
        if use_alpha:
            out += bytes([c[3] if len(c) == 4 else 255])
    return out

def gradient_matrix_linear(x0, y0, x1, y1):
    """t = 0 at (x0, y0), t = 1 at (x1, y1) in shape-local coordinates (section 3.2)."""
    dx, dy = x1 - x0, y1 - y0
    length = math.hypot(dx, dy)
    s, c, n = length / 128.0, dx / length, dy / length
    return [s * c, s * n, -s * n, s * c, (x0 + x1) / 2.0, (y0 + y1) / 2.0]

def gradient_matrix_radial(cx, cy, rx, ry=None):
    """Circular (also diamond / xy / sqrt_xy half-size): t = 1 at distance rx (ry for the y axis)."""
    return [rx / 64.0, 0.0, 0.0, (ry if ry is not None else rx) / 64.0, cx, cy]

# ---- paths (section 4) ----
H_LINE, V_LINE, LINE, CURVE = 0, 1, 2, 3

def _q(c):
    return dec_coord(enc_coord(c), 0)[0]

def enc_path(points, closed=False, layout='commands'):
    """points: list of (p, pin, pout), each an (x, y) tuple; corner points have pin == pout == p.
    layout: 'curves' (6 coords per point), 'nocurves' (2 coords per point; all handles must equal the point), 'commands'."""
    n = len(points)
    assert 0 <= n <= 255
    flags = 0x02 if closed else 0
    if layout == 'nocurves':
        assert all(pin == p == pout for p, pin, pout in points)
        flags |= 0x08
        body = b''.join(enc_coord(p[0]) + enc_coord(p[1]) for p, _, _ in points)
    elif layout == 'curves':
        body = b''.join(b''.join(enc_coord(v) for v in (*p, *pin, *pout)) for p, pin, pout in points)
    else:
        flags |= 0x04
        cmd_bytes = bytearray((n + 3) // 4)
        payload = bytearray()
        last = (0.0, 0.0)                               # the decoder starts from (0, 0)
        for i, (p, pin, pout) in enumerate(points):
            if pin == p and pout == p:
                if _q(p[0]) == _q(last[0]):
                    cmd = V_LINE; payload += enc_coord(p[1])
                elif _q(p[1]) == _q(last[1]):
                    cmd = H_LINE; payload += enc_coord(p[0])
                else:
                    cmd = LINE; payload += enc_coord(p[0]) + enc_coord(p[1])
            else:
                cmd = CURVE
                for v in (*p, *pin, *pout):
                    payload += enc_coord(v)
            cmd_bytes[i // 4] |= cmd << (2 * (i % 4))   # first point in the LOW bits
            last = p
        body = bytes(cmd_bytes) + bytes(payload)
    return bytes([flags, n]) + body

# ---- shapes and transformers (section 5) ----
def enc_stroke(width, join=0, cap=0, miter=4):
    return bytes([23, int(round(width)) + 128, (cap << 4) | join, miter])

def enc_contour(width, join=0, miter=4):
    return bytes([21, int(round(width)) + 128, join, miter])

def lod_min_byte(px):   # shape visible only when bitmap width >= px   (valid px 1..255)
    return int(math.floor(px * 63.75 / 64.0))

def lod_max_byte(px):   # shape visible only when bitmap width <= px   (valid px 1..253; never returns the unbounded value 255 there)
    return int(math.ceil(px * 63.75 / 64.0))

def enc_shape(style, paths, matrix=None, translate=None, hinting=False, lod=None, transformers=()):
    """lod = (min_byte, max_byte); transformers = list of encoded transformer records (enc_stroke / enc_contour)."""
    assert matrix is None or translate is None            # mutually exclusive (section 5)
    flags = ((0x02 if matrix is not None else 0) | (0x04 if hinting else 0) | (0x08 if lod else 0)
             | (0x10 if transformers else 0) | (0x20 if translate is not None else 0))
    out = bytes([10, style, len(paths)]) + bytes(paths) + bytes([flags])
    if matrix is not None:
        out += enc_matrix(matrix)
    elif translate is not None:
        out += enc_coord(translate[0]) + enc_coord(translate[1])
    if lod:
        out += bytes(lod)
    if transformers:
        out += bytes([len(transformers)]) + b''.join(transformers)
    return out

def enc_icon(styles, paths, shapes):
    return (b'ncif' + bytes([len(styles)]) + b''.join(styles) + bytes([len(paths)]) + b''.join(paths)
            + bytes([len(shapes)]) + b''.join(shapes))
```

### A.2 Strict decoder and gradient sampler

```python
class _Reader:
    def __init__(self, data):
        self.b, self.p = data, 0
    def u8(self):
        v = self.b[self.p]; self.p += 1; return v
    def u32(self):
        v = struct.unpack_from('<I', self.b, self.p)[0]; self.p += 4; return v
    def f32(self):
        v = struct.unpack_from('<f', self.b, self.p)[0]; self.p += 4; return v
    def coord(self):
        v, self.p = dec_coord(self.b, self.p); return v
    def f24(self):
        v, self.p = dec_f24(self.b, self.p); return v

def decode_hvif(data):
    """Strict (it raises on unknown types, where Haiku would skip them). Returns a dict; 'trailing' = bytes left after the last shape."""
    r = _Reader(data)
    if r.u32() != 0x6669636E:                            # 'ficn' read little-endian = bytes 6E 63 69 66
        raise ValueError('bad magic')
    styles = []
    for _ in range(r.u8()):
        t = r.u8()
        if t == 1:   styles.append(('rgba', tuple(r.u8() for _ in range(4))))
        elif t == 3: styles.append(('rgb', tuple(r.u8() for _ in range(3))))
        elif t == 4: styles.append(('gray_alpha', tuple(r.u8() for _ in range(2))))
        elif t == 5: styles.append(('gray', (r.u8(),)))
        elif t == 2:
            gtype, flags, nstops = r.u8(), r.u8(), r.u8()
            matrix = [r.f24() for _ in range(6)] if flags & 0x02 else None
            alpha, gray = not (flags & 0x04), bool(flags & 0x10)
            nbytes = (1 if gray else 3) + (1 if alpha else 0)
            stops = [(r.u8() / 255.0, tuple(r.u8() for _ in range(nbytes))) for _ in range(nstops)]
            styles.append(('gradient', gtype, flags, matrix, stops))
        else:
            raise ValueError('unknown style type %d' % t)
    paths = []
    for _ in range(r.u8()):
        flags, n = r.u8(), r.u8()
        pts = []
        if flags & 0x08:
            for _ in range(n):
                p = (r.coord(), r.coord()); pts.append((p, p, p))
        elif flags & 0x04:
            cmds = [r.u8() for _ in range((n + 3) // 4)]
            last = (0.0, 0.0)
            for k in range(n):
                cmd = (cmds[k // 4] >> (2 * (k % 4))) & 3
                if cmd == H_LINE:   p = (r.coord(), last[1]); pts.append((p, p, p))
                elif cmd == V_LINE: p = (last[0], r.coord()); pts.append((p, p, p))
                elif cmd == LINE:   p = (r.coord(), r.coord()); pts.append((p, p, p))
                else:
                    p = (r.coord(), r.coord()); pi = (r.coord(), r.coord()); po = (r.coord(), r.coord())
                    pts.append((p, pi, po))
                last = p
        else:
            for _ in range(n):
                p = (r.coord(), r.coord()); pi = (r.coord(), r.coord()); po = (r.coord(), r.coord())
                pts.append((p, pi, po))
        paths.append({'closed': bool(flags & 0x02), 'layout': 'nocurves' if flags & 0x08 else ('commands' if flags & 0x04 else 'curves'), 'points': pts})
    shapes = []
    for _ in range(r.u8()):
        t = r.u8()
        if t != 10:
            raise ValueError('unknown shape type %d' % t)
        style, npaths = r.u8(), r.u8()
        sh = {'style': style, 'paths': [r.u8() for _ in range(npaths)]}
        flags = r.u8()
        sh['hinting'] = bool(flags & 0x04)
        if flags & 0x02:   sh['matrix'] = [r.f24() for _ in range(6)]
        elif flags & 0x20: sh['translate'] = (r.coord(), r.coord())
        if flags & 0x08:   sh['lod'] = (r.u8(), r.u8())
        sh['transformers'] = []
        if flags & 0x10:
            for _ in range(r.u8()):
                tt = r.u8()
                if tt == 20:   sh['transformers'].append(('affine', [r.f32() for _ in range(6)]))   # raw float32 !
                elif tt == 21: sh['transformers'].append(('contour', r.u8() - 128, r.u8(), r.u8()))
                elif tt == 22: sh['transformers'].append(('perspective', [r.f24() for _ in range(9)]))
                elif tt == 23:
                    w, opts, ml = r.u8(), r.u8(), r.u8()
                    sh['transformers'].append(('stroke', w - 128, opts & 15, opts >> 4, ml))
                else:
                    raise ValueError('unknown transformer type %d' % tt)
        shapes.append(sh)
    return {'styles': styles, 'paths': paths, 'shapes': shapes, 'trailing': len(data) - r.p}

def gradient_t(gtype, m, x, y):
    """Gradient parameter t (0..1, clamped) at shape-local point (x, y); m = 6-element matrix or None. Mirrors section 3.2."""
    a, b, c, d, e, f = m if m is not None else [1, 0, 0, 1, 0, 0]
    det = a * d - b * c
    dx, dy = x - e, y - f
    gx, gy = (dx * d - dy * c) / det, (dy * a - dx * b) / det      # inverse of x' = a*gx + c*gy + e ; y' = b*gx + d*gy + f
    if gtype == 0:   t = (gx + 64) / 128
    elif gtype == 1: t = math.hypot(gx, gy) / 64
    elif gtype == 2: t = max(abs(gx), abs(gy)) / 64
    elif gtype == 3: t = abs(math.atan2(gy, gx)) / math.pi
    elif gtype == 4: t = abs(gx * gy) / 4096
    else:            t = math.sqrt(abs(gx * gy)) / 64
    return max(0.0, min(1.0, t))
```

### A.3 Self-test (examples and cookbook values from this document)

```python
def selftest():
    # section 2.2 float24 table
    for v, h in [(0.0, '000000'), (1.0, '400000'), (-1.0, 'C00000'), (0.5, '3E0000'), (0.25, '3C0000'), (1.5, '410000'),
                 (2.5, '428000'), (-2.5, 'C28000'), (64.0, '4C0000'), (100.0, '4D2000'), (0.375, '3D0000'), (32.0, '4A0000'),
                 (0.0078125, '320000'), (0.1, '393333'), (1e10, '000000')]:
        assert enc_f24(v).hex().upper() == h, (v, enc_f24(v).hex())
    assert dec_f24(bytes.fromhex('428000'), 0)[0] == 2.5
    # section 2.1 coord table
    for v, h in [(-32, '00'), (0, '20'), (1, '21'), (8, '28'), (32, '40'), (56, '58'), (64, '60'), (95, '7F'), (96, 'D940'),
                 (0.5, 'B333'), (2.5, 'B3FF'), (-33, 'A5DA'), (-128, '8000'), (192, 'FF80')]:
        assert enc_coord(v).hex().upper() == h, (v, enc_coord(v).hex())
    for raw in range(32641):                              # decode -> encode is stable for every 2-byte value up to 192.0
        b = bytes([0x80 | (raw >> 8), raw & 0xFF])
        v = dec_coord(b, 0)[0]
        assert enc_coord(v) == b or v in range(-32, 96), (raw, v)   # integral values legitimately re-encode as 1 byte
    # section 8.1
    tri = enc_icon([enc_style_solid(255, 0, 0, with_alpha=True)],
                   [enc_path([((32, 8),) * 3, ((56, 56),) * 3, ((8, 56),) * 3], closed=True, layout='nocurves')],
                   [enc_shape(0, [0])])
    assert tri.hex().upper() == '6E6369660101FF0000FF010A03402858582858010A00010000' and len(tri) == 25
    d = decode_hvif(tri)
    assert d['trailing'] == 0 and d['paths'][0]['closed'] and d['shapes'][0]['paths'] == [0]
    # section 8.2
    P = lambda x, y: ((x, y),) * 3
    ex = enc_icon(
        [enc_style_gradient(0, [(0.0, (255, 200, 0)), (1.0, (255, 80, 0))], gradient_matrix_linear(32, 8, 32, 56)),
         enc_style_solid(255, 255, 255)],
        [enc_path([P(16, 8), ((40, 8), (40, 8), (49, 8)), ((56, 24), (56, 15), (56, 24)), P(56, 56), P(16, 56)], closed=True),
         enc_path([P(20, 40), P(32, 28), P(44, 40)], layout='nocurves')],
        [enc_shape(0, [0]),
         enc_shape(1, [1], translate=(0, 4), lod=(lod_min_byte(32), 255), transformers=[enc_stroke(3, join=2, cap=2, miter=4)])])
    want = ('6E 63 69 66 02 02 00 06 02 00 00 00 3D 00 00 BD 00 00 00 00 00 4A 00 00 4A 00 00 00 FF C8 00 FF FF 50 00 03 FF FF FF '
            '02 06 05 7E 00 30 28 48 28 48 28 51 28 58 38 58 2F 58 38 58 30 08 03 34 48 40 3C 4C 48 '
            '02 0A 00 01 00 00 0A 01 01 01 38 20 24 1F FF 01 17 83 22 04').replace(' ', '')
    assert ex.hex().upper() == want, ex.hex().upper()
    d = decode_hvif(ex)
    assert d['trailing'] == 0 and len(ex) == 88 and d['shapes'][1]['lod'] == (31, 255)
    assert d['shapes'][1]['transformers'] == [('stroke', 3, 2, 2, 4)]
    # section 3.2 gradient recipes
    m = gradient_matrix_linear(10, 20, 50, 40)
    assert abs(gradient_t(0, m, 10, 20)) < 1e-9 and abs(gradient_t(0, m, 50, 40) - 1) < 1e-9 and abs(gradient_t(0, m, 30, 30) - 0.5) < 1e-9
    m = gradient_matrix_radial(32, 32, 20)
    assert gradient_t(1, m, 32, 32) == 0 and abs(gradient_t(1, m, 52, 32) - 1) < 1e-9 and abs(gradient_t(1, m, 32, 22) - 0.5) < 1e-9
    assert abs(gradient_t(0, None, 0, 0) - 0.5) < 1e-9          # identity matrix: x = 0 is the middle of -64..64
    # section 7.4 LOD cookbook, emulating float32 storage and the exact Visible() expression
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    def visible(width, mn, mx):
        scale, lo, hi = f32(width / 64.0), f32(mn / 63.75), f32(mx / 63.75)
        return scale >= lo and (scale <= hi or hi >= 4.0)
    for px in range(1, 256):
        b = lod_min_byte(px)
        assert all(visible(w, b, 255) == (w >= px) for w in range(1, 400)), ('min', px, b)
    for px in range(1, 254):
        b = lod_max_byte(px)
        assert b < 255 and all(visible(w, 0, b) == (w <= px) for w in range(1, 400)), ('max', px, b)
    assert lod_min_byte(32) == 31 and lod_min_byte(16) == 15 and lod_max_byte(32) == 32 and not visible(32, 32, 255)
    return 'ok'

if __name__ == '__main__':
    print(selftest())
```
