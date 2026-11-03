# Provenance of third_party/markedly

This directory holds a vendored copy of part of **Markedly**, the user's own Markdown editor by Druware Software Designs: the portable C++17 core `markedlykit` (Markdown to a platform-neutral render tree through md4c, the tree's canonical text form, the link-safety rule, the text arithmetic of a text-based preview and the margin rule), the Haiku preview of Markedly's Haiku app (the render tree drawn as styled text in a read-only `BTextView`, with link hit-testing and opening, quote bars and width-following margins; public Haiku API, namespace `markedly`) and Markedly's shared conformance fixtures. It is kept as close to the original as possible so that it can be synced with Markedly later: namespaces, file names, API names and coding style are Markedly's, not HaikuCode's, and HaikuCode's coding guidelines do not apply here.

## Origin

| | |
|---|---|
| Repository | `/Users/arsatori/Sources/local/MarkedlyApp` (local checkout) |
| Commit | `80fb040` ("Fix the Split panes to the two sides of a Duo's hinge"); the copied files had no uncommitted changes. The Haiku preview and the kit's `Margins` were copied later the same day from the same commit, again without uncommitted changes |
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
| `kit/include/markedlykit/Margins.h` | `libs/markedlykit/include/markedlykit/Margins.h` |
| `kit/include/markedlykit/MarkdownParser.h` | `libs/markedlykit/include/markedlykit/MarkdownParser.h` |
| `kit/include/markedlykit/PreviewText.h` | `libs/markedlykit/include/markedlykit/PreviewText.h` |
| `kit/include/markedlykit/RenderTree.h` | `libs/markedlykit/include/markedlykit/RenderTree.h` |
| `kit/src/CanonicalText.cpp` | `libs/markedlykit/src/CanonicalText.cpp` |
| `kit/src/LinkSafety.cpp` | `libs/markedlykit/src/LinkSafety.cpp` |
| `kit/src/Margins.cpp` | `libs/markedlykit/src/Margins.cpp` |
| `kit/src/MarkdownParser.cpp` | `libs/markedlykit/src/MarkdownParser.cpp` |
| `kit/src/PreviewText.cpp` | `libs/markedlykit/src/PreviewText.cpp` |
| `kit/src/RenderTree.cpp` | `libs/markedlykit/src/RenderTree.cpp` |
| `kit/third_party/md4c/LICENSE.md` | `libs/markedlykit/third_party/md4c/LICENSE.md` |
| `kit/third_party/md4c/VERSION` | `libs/markedlykit/third_party/md4c/VERSION` |
| `kit/third_party/md4c/entity.c` | `libs/markedlykit/third_party/md4c/entity.c` |
| `kit/third_party/md4c/entity.h` | `libs/markedlykit/third_party/md4c/entity.h` |
| `kit/third_party/md4c/md4c.c` | `libs/markedlykit/third_party/md4c/md4c.c` |
| `kit/third_party/md4c/md4c.h` | `libs/markedlykit/third_party/md4c/md4c.h` |
| `haiku/src/LinkOpener.cpp` | `apps/Haiku/src/LinkOpener.cpp` |
| `haiku/src/LinkOpener.h` | `apps/Haiku/src/LinkOpener.h` |
| `haiku/src/PreviewRenderer.cpp` | `apps/Haiku/src/PreviewRenderer.cpp` |
| `haiku/src/PreviewRenderer.h` | `apps/Haiku/src/PreviewRenderer.h` |
| `haiku/src/PreviewView.cpp` | `apps/Haiku/src/PreviewView.cpp` |
| `haiku/src/PreviewView.h` | `apps/Haiku/src/PreviewView.h` |
| `haiku/src/TextMargins.cpp` | `apps/Haiku/src/TextMargins.cpp` |
| `haiku/src/TextMargins.h` | `apps/Haiku/src/TextMargins.h` |
| `fixtures/render/NN-name.md`, `fixtures/render/NN-name.tree` (16 pairs, 01-headings-and-rules to 16-unicode) | `fixtures/render/` (the same 32 files) |

`kit/` stands for Markedly's `libs/markedlykit/` and `haiku/` for its `apps/Haiku/`; below them, and below `fixtures/`, the layout is Markedly's. Not copied: `BackgroundParser`, `TextCodec`, `Feedback`, `DocumentRules`, the kit's `README.md`, `check-portable.sh` and test build (so the kit's `Margins` tests are not ported), the fixtures' `README.md` files, `NOTICE`, the specification `Docs/MarkedlySpec.md`, the Apple and Windows applications, and of the Haiku application everything but the four preview modules above: its window, application object, editor, About/Help/Feedback windows, embedded resources, `AppInfo`, `AppMessages.h`, `Makefile`, `Markedly.rdef`, `README.md` and `tools/`. The four preview modules include nothing from the application beyond each other and the kit.

The copied sources all start with Markedly's own header comment, so no provenance line was added to them.

## Derived files outside this directory

The tests of the copied modules were ported to CppUnit, in the style of HaikuCode's other tests (a `CppUnit::TestCase` class per file, `CPPUNIT_ASSERT_MESSAGE` and `CPPUNIT_ASSERT_EQUAL_MESSAGE` for Markedly's `CHECK` and `CHECK_EQUAL`). They are derivative of Markedly's tests, under the same licence, and each starts with a provenance comment instead of HaikuCode's MIT header.

| HaikuCode | Ported from (Markedly, `libs/markedlykit/tests/`) |
|---|---|
| `tests/MarkedlyTestSupport.h` | `TestSupport.h` and `TestMain.cpp` (`Printable`) |
| `tests/MarkedlyAdapterTest.cpp` and `.h` | `AdapterTests.cpp` |
| `tests/MarkedlyCanonicalTextTest.cpp` and `.h` | `CanonicalTextTests.cpp` |
| `tests/MarkedlyFixturesTest.cpp` and `.h` | `FixtureTests.cpp` (reads the fixtures as bytes instead of through `TextCodec`, which is not copied, and lists them with `opendir` instead of `std::filesystem`) |
| `tests/MarkedlyLinkSafetyTest.cpp` and `.h` | `LinkSafetyTests.cpp` |
| `tests/MarkedlyPreviewTextTest.cpp` and `.h` | `PreviewTextTests.cpp` |

## Local edits

None. No copied file has been changed; the kit and the Haiku preview build inside HaikuCode through include paths alone (`kit/include` on the include path, and `kit/src` next to `kit/third_party/md4c` so that `MarkdownParser.cpp`'s relative `#include "../third_party/md4c/md4c.h"` resolves; `haiku/src` on the include path for HaikuCode's own `#include "PreviewView.h"`, the preview files finding each other as siblings). HaikuCode uses the preview through its own MIT-licensed wrapper `src/ui/MarkdownPreviewView.{h,cpp}`, which subclasses `markedly::PreviewView` without changing it. Any future edit to a file in this directory must be listed here.
