# Provenance of third_party/markedly

This directory holds a vendored copy of part of **Markedly**, the user's own Markdown editor by Druware Software Designs: the portable C++17 core `markedlykit` (Markdown to a platform-neutral render tree through md4c, the tree's canonical text form, the link-safety rule and the text arithmetic of a text-based preview) and Markedly's shared conformance fixtures. It is kept as close to the original as possible so that it can be synced with Markedly later: namespaces, file names, API names and coding style are Markedly's, not HaikuCode's, and HaikuCode's coding guidelines do not apply here.

## Origin

| | |
|---|---|
| Repository | `/Users/arsatori/Sources/local/MarkedlyApp` (local checkout) |
| Commit | `80fb040` ("Fix the Split panes to the two sides of a Duo's hinge"); the copied files had no uncommitted changes |
| Date copied | 2026-11-02 |
| md4c | 0.6.0, vendored by Markedly unmodified from tag `v0.6.0` (commit `7fc1815a5eeba2af7d6120a76202bf59f3b6e6e4`); see `kit/third_party/md4c/VERSION`. The SHA-256 of the five upstream files still match the ones Markedly's `libs/markedlykit/check-portable.sh` pins |

## Licence

GPLv3 or commercial, Copyright 2026 Druware Software Designs; not HaikuCode's MIT licence. `COPYING` is Markedly's licensing statement (the choice between the two licences), `LICENSE` the full GPLv3 text, both copied unchanged from the root of the Markedly repository. md4c is MIT (Copyright Martin Mitáš), see its `kit/third_party/md4c/LICENSE.md`.

## Copied files

Paths on the left are relative to this directory, on the right relative to the Markedly repository. Every file is a byte-for-byte copy.

| Here | In Markedly |
|---|---|
| `COPYING` | `COPYING` |
| `LICENSE` | `LICENSE` |
| `kit/include/markedlykit/CanonicalText.h` | `libs/markedlykit/include/markedlykit/CanonicalText.h` |
| `kit/include/markedlykit/LinkSafety.h` | `libs/markedlykit/include/markedlykit/LinkSafety.h` |
| `kit/include/markedlykit/MarkdownParser.h` | `libs/markedlykit/include/markedlykit/MarkdownParser.h` |
| `kit/include/markedlykit/PreviewText.h` | `libs/markedlykit/include/markedlykit/PreviewText.h` |
| `kit/include/markedlykit/RenderTree.h` | `libs/markedlykit/include/markedlykit/RenderTree.h` |
| `kit/src/CanonicalText.cpp` | `libs/markedlykit/src/CanonicalText.cpp` |
| `kit/src/LinkSafety.cpp` | `libs/markedlykit/src/LinkSafety.cpp` |
| `kit/src/MarkdownParser.cpp` | `libs/markedlykit/src/MarkdownParser.cpp` |
| `kit/src/PreviewText.cpp` | `libs/markedlykit/src/PreviewText.cpp` |
| `kit/src/RenderTree.cpp` | `libs/markedlykit/src/RenderTree.cpp` |
| `kit/third_party/md4c/LICENSE.md` | `libs/markedlykit/third_party/md4c/LICENSE.md` |
| `kit/third_party/md4c/VERSION` | `libs/markedlykit/third_party/md4c/VERSION` |
| `kit/third_party/md4c/entity.c` | `libs/markedlykit/third_party/md4c/entity.c` |
| `kit/third_party/md4c/entity.h` | `libs/markedlykit/third_party/md4c/entity.h` |
| `kit/third_party/md4c/md4c.c` | `libs/markedlykit/third_party/md4c/md4c.c` |
| `kit/third_party/md4c/md4c.h` | `libs/markedlykit/third_party/md4c/md4c.h` |
| `fixtures/render/NN-name.md`, `fixtures/render/NN-name.tree` (16 pairs, 01-headings-and-rules to 16-unicode) | `fixtures/render/` (the same 32 files) |

`kit/` stands for Markedly's `libs/markedlykit/`; below it, and below `fixtures/`, the layout is Markedly's. Not copied: `BackgroundParser`, `TextCodec`, `Feedback`, `DocumentRules`, `Margins`, the kit's `README.md`, `check-portable.sh` and test build, the fixtures' `README.md` files, `NOTICE`, the specification `Docs/MarkedlySpec.md` and the Markedly applications.

The copied sources all start with Markedly's own header comment, so no provenance line was added to them.

## Derived files outside this directory

The tests of the copied modules were ported to HaikuCode's test harness (`TEST(Name)`, `EXPECT_*`). They are derivative of Markedly's tests, under the same licence, and each starts with a provenance comment instead of HaikuCode's MIT header.

| HaikuCode | Ported from (Markedly, `libs/markedlykit/tests/`) |
|---|---|
| `tests/MarkedlyTestSupport.h` | `TestSupport.h` and `TestMain.cpp` (`Printable`, the check macros) |
| `tests/test_MarkedlyAdapter.cpp` | `AdapterTests.cpp` |
| `tests/test_MarkedlyCanonicalText.cpp` | `CanonicalTextTests.cpp` |
| `tests/test_MarkedlyFixtures.cpp` | `FixtureTests.cpp` (reads the fixtures as bytes instead of through `TextCodec`, which is not copied, and lists them with `opendir` instead of `std::filesystem`) |
| `tests/test_MarkedlyLinkSafety.cpp` | `LinkSafetyTests.cpp` |
| `tests/test_MarkedlyPreviewText.cpp` | `PreviewTextTests.cpp` |

## Local edits

None. No copied file has been changed; the kit builds inside HaikuCode through include paths alone (`kit/include` on the include path, and `kit/src` next to `kit/third_party/md4c` so that `MarkdownParser.cpp`'s relative `#include "../third_party/md4c/md4c.h"` resolves). Any future edit to a file in this directory must be listed here.
