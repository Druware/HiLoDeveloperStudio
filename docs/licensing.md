# HaikuCode licensing

This document says which licence covers which part of the tree and what follows from that for anyone who wants to distribute a build. It describes the situation as of 2026-11-02. Nothing here is legal advice, and it has not been reviewed by a lawyer.

## Summary

HaikuCode's own sources are MIT. Since the Markdown work of 2026-11-02 the tree also contains code that is not: a vendored part of Markedly, the author's Markdown editor, which is available as GPLv3 or under a commercial licence. That code was copied unchanged and keeps Markedly's licence; it was deliberately not relabelled as MIT. A binary built from this tree therefore combines MIT code with GPLv3-or-commercial code, and it cannot be distributed under MIT terms alone until the licensing of the two projects is settled. The source tree can be read, built and run locally under either set of terms; distribution is where the difference starts to matter.

## What is under which licence

| Part of the tree | Licence | Where it is stated |
|---|---|---|
| HaikuCode's own sources: `src/`, `tests/` (except the ported Markedly tests below), `tools/`, `packaging/`, `locales/`, `examples/`, `docs/`, `resources/`, `Makefile`, `Makefile.host`, `HaikuCode.hcproj`, `VERSION`, `CHANGELOG.md` | MIT, Copyright 2026 HaikuCode contributors. Chosen provisionally (see `docs/roadmap.md`, "Open decisions") | `LICENSE`, and the MIT header on every source file; `tests/TestRunner.cpp` has no header because a test requires it to be byte-identical to the runner HaikuCode generates for unit-test targets |
| `third_party/markedly/` except md4c: the portable Markdown kit (`kit/src`, `kit/include`), the Haiku preview (`haiku/src`) and the conformance fixtures (`fixtures/`) | GPLv3 or commercial, at the licensee's choice, Copyright 2026 Druware Software Designs | `third_party/markedly/COPYING` (the choice between the two) and `third_party/markedly/LICENSE` (the full GPLv3 text), both copied unchanged from the Markedly repository; each copied source file also starts with Markedly's own header comment |
| `third_party/markedly/kit/third_party/md4c/`: md4c 0.6.0, the Markdown parser, vendored by Markedly unmodified from upstream | MIT, Copyright 2016-2026 Martin Mitáš | `third_party/markedly/kit/third_party/md4c/LICENSE.md` |
| The ported Markedly tests: `tests/MarkedlyTestSupport.h` and `tests/MarkedlyAdapterTest.{h,cpp}`, `MarkedlyCanonicalTextTest.{h,cpp}`, `MarkedlyFixturesTest.{h,cpp}`, `MarkedlyLinkSafetyTest.{h,cpp}`, `MarkedlyPreviewTextTest.{h,cpp}` | Markedly's licence (derivative of Markedly's tests), not MIT | A provenance comment at the top of each file instead of HaikuCode's MIT header; the mapping to the original test files is in `third_party/markedly/PROVENANCE.md` |
| `src/ui/MarkdownPreviewView.{h,cpp}` | MIT. HaikuCode's own wrapper: it subclasses `markedly::PreviewView` and calls the kit without changing either | `LICENSE`, the MIT header in the files |

Everything else the project uses at run time or build time (the Haiku API, `make`, gcc, cppunit, which HaikuCode's own tests and the unit-test targets of projects opened in HaikuCode link, gdb, ctags, git) is not part of this tree and is not distributed with it.

## What the combination means

Markedly's `COPYING` offers two options and the licensee picks one:

- GPLv3: free of charge for any use. If you distribute the software or a work derived from it, you must make the corresponding source available to the recipients under the GPLv3. `COPYING` says "derived from" includes linking your own code against the Markedly kit and shipping the result, and that running, modifying for your own use and using it inside an organisation are not distribution. `LICENSE` is the text that actually binds; `COPYING` is a summary.
- Commercial: negotiated per agreement with Druware, for distributing without the source disclosure the GPLv3 requires.

HaikuCode links the vendored kit and preview into its executable (`MarkdownPreviewView` calls them directly), so a built HaikuCode binary is a combined work of MIT code and GPLv3-or-commercial code. In practice that means:

- Distributing such a binary under MIT terms alone is not possible: the Markedly parts reach the recipient only under the GPLv3 or a commercial agreement, so the combined binary needs one of those two for the whole.
- The MIT licence of HaikuCode's own files is not changed by this for those files taken by themselves, and the source tree keeps the per-directory licences listed above.
- md4c's MIT licence asks that its copyright and permission notice accompany copies; its `LICENSE.md` is kept in the tree and a distribution that includes md4c should carry it (the package does, see below). Markedly's `COPYING` also points at a `NOTICE` file for third-party notices; that file was not copied (see `PROVENANCE.md`, "Not copied"), so md4c's own `LICENSE.md` is the notice that is present here.

Why it was done this way: both HaikuCode and Markedly are Druware projects whose long-term licensing is undecided, so the copied code keeps Markedly's licence for now instead of being relabelled. The decision that would resolve the combination (settling the licence of one or both projects, an agreement between them, or removing or replacing the vendored code) has not been made and is listed under "Open decisions" in `docs/roadmap.md`.

## What the About box and the package say meanwhile

The decision above is still open, so nothing HaikuCode ships claims that the binary is MIT:

- About HaikuCode says that HaikuCode's own code is distributed under the MIT License and that the Markdown preview includes code from Markedly, which is under its own licence (GPLv3 or commercial), and points at this document.
- The package that `tools/make-package` builds (`packaging/PackageInfo.in`) and the HaikuPorts recipe name both licences, `MIT` and `GNU GPL v3`, and the copyrights of HaikuCode's contributors, Druware Software Designs and Martin Mitáš. The package installs `LICENSE` (HaikuCode's MIT text), `COPYING-markedly` and `LICENSE-markedly` (Markedly's `COPYING` and GPLv3 text) and `LICENSE-md4c.md` (md4c's notice) under `documentation/packages/haikucode`. The names are those of the licences in Haiku's `/boot/system/data/licenses`; `package create` does not check them.
- The repository (`Druware/HaikuCode` on GitHub) is private. The recipe's source archive is the tag's archive on GitHub, so haikuporter cannot fetch it, and the HaikuPorts pull request waits for a public repository and for the licensing decision.
- A package or a GitHub release attached with the `.hpkg` is a distribution of the combined binary. Building and installing a package on your own machine is not distribution (see the summary of Markedly's `COPYING` above); handing it to anyone else is. `docs/releasing.md` lists where the decision falls in a release.

## Provenance and keeping it honest

`third_party/markedly/PROVENANCE.md` lists every copied file with its path in the Markedly repository, the commit it was copied from (`80fb040`), the date (2026-11-02) and the md4c version, and records that no copied file has been edited. Rules for the directory:

- Do not edit a file under `third_party/markedly/`. HaikuCode-specific behaviour goes in HaikuCode's own files (`src/ui/MarkdownPreviewView.{h,cpp}` is the model). If an edit ever becomes unavoidable, list it in `PROVENANCE.md`, "Local edits", in the same change.
- The directory keeps Markedly's namespaces, names and coding style; HaikuCode's coding conventions do not apply to it.
- A new file ported from Markedly (a test, say) keeps Markedly's licence, starts with a provenance comment rather than HaikuCode's MIT header, and is added to the "Derived files outside this directory" table of `PROVENANCE.md`.
- Markedly's `COPYING` has a "Contributions" section: its commercial option depends on Druware holding sufficient rights in every part of the software, and contributions to Markedly are accepted only under an agreement that grants those rights. Read it before proposing any change to the copied files.
