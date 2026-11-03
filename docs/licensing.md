# HaikuCode licensing

This document says which licence covers which part of the tree and what follows from that for anyone who wants to distribute a build. It describes the situation as of 2026-11-03. Nothing here is legal advice, and it has not been reviewed by a lawyer.

## Summary

HaikuCode's own sources are MIT. Since the Markdown work of 2026-11-02 the tree also contains code that is not: a vendored part of Markedly, the author's Markdown editor, which is available as GPLv3 or under a commercial licence. That code was copied unchanged and keeps Markedly's licence; it was deliberately not relabelled as MIT. A binary built from this tree therefore combines MIT code with GPLv3-or-commercial code, and it cannot be distributed under MIT terms alone. On 2026-11-03 Druware Software Designs, the owner of both projects, decided that the binaries it distributes include the Markedly code under Markedly's commercial option, for now (see "The decision of 2026-11-03: commercial for now" below). The terms of that commercial licence are not written yet, so binaries are provided only to people who have been given access to the private repository. The source tree can be read, built and run locally under either set of terms; distribution is where the difference starts to matter.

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

Why it was done this way: both HaikuCode and Markedly are Druware projects whose long-term licensing is undecided, so the copied code keeps Markedly's licence for now instead of being relabelled. How the combined binary is to be licensed was decided on 2026-11-03 (next section) and is recorded under "Open decisions" in `docs/roadmap.md`.

## The decision of 2026-11-03: commercial for now

On 2026-11-03 Druware Software Designs, the owner of HaikuCode and of Markedly, decided that the licence of a distributed binary is "commercial for now". This settles M6 decision D1 (`docs/m6-plan.md`), which had been open since 2026-11-02. Precisely:

- What it means: the HaikuCode binaries Druware distributes include the Markedly code under Markedly's commercial option (option 2 of `third_party/markedly/COPYING`), not under the GPLv3. A distributed binary is therefore not a GPLv3 work, and the GPLv3's permissions (passing the binary on, obtaining its source under the GPLv3) do not come with it.
- What it does not change: HaikuCode's own sources stay MIT, nothing in the source tree is relicensed, and the per-directory licences in the table above are unchanged. Someone who builds from the tree without a commercial agreement with Druware is bound by the tree's licences (MIT and, for the Markedly parts, the GPLv3), as before.
- The terms are not written yet: what a recipient of the binary may do with it has not been put into words. Until it has been, binaries are provided only to people who have been given access to the private repository `Druware/HaikuCode`, and the 1.0.1-alpha release stays inside it.
- "For now": the GPLv3 route stays possible later, and the decision can be revisited.
- The package metadata: `packaging/PackageInfo.in` names the licences `MIT` and `Markedly Commercial Licence`, no longer `GNU GPL v3`. The second name is a statement file, `packaging/Markedly-Commercial-Licence.txt`, which `tools/make-package` installs in the package at `data/licenses/Markedly Commercial Licence`. It states which of Markedly's options applies to the package and that it is not the terms themselves.
- The About box: its sentence becomes "HaikuCode's own code is distributed under the terms of the MIT License. The Markdown preview includes code from Markedly, which is under its own licence (GPLv3 or commercial); the binaries Druware Software Designs distributes include it under the commercial licence. See docs/licensing.md." The German catalog follows it.
- The HaikuPorts recipe (`packaging/haikucode-1.0.1~alpha.recipe`) is kept but parked. A HaikuPorts build is a third party's build from source, bound by the tree's licences (MIT and GPLv3), which is the route set aside for now; its `LICENSE` field keeps `MIT` and `GNU GPL v3` for that reason. The pull request is not opened while the decision stands, and the private repository blocks it anyway.
- The 1.0.1-alpha package attached to the GitHub pre-release predates the decision: its metadata names `MIT` and `GNU GPL v3` and its About box shows the older sentence. The next release carries the new metadata and text.
- Verified on Haiku on 2026-11-03 (the same R1/beta6 machine as before): in a scratch copy of the new tree, with the existing debug build of HaikuCode copied in as the product, `tools/make-package --no-build` ran to completion and `package create` accepted the names. `package list` of the result shows the attributes `license: MIT` and `license: Markedly Commercial Licence` and the file `data/licenses/Markedly Commercial Licence` (1550 bytes) next to the documentation files (`LICENSE`, `COPYING-markedly`, `LICENSE-markedly`, `LICENSE-md4c.md`, the guide, the changelog and the screenshots). Not done: the package held the debug binary and was discarded, it was not installed, the release build was not rerun, and the new About sentence has not been seen on Haiku (the catalogs are checked by the host tests only). The next release is the first full package with the new metadata.

## What the About box and the package say

Since the decision, nothing HaikuCode ships claims that the binary is MIT alone or that it is a GPLv3 work:

- About HaikuCode says that HaikuCode's own code is distributed under the terms of the MIT License, that the Markdown preview includes code from Markedly, which is under its own licence (GPLv3 or commercial), that the binaries Druware Software Designs distributes include it under the commercial licence, and points at this document.
- The package that `tools/make-package` builds (`packaging/PackageInfo.in`) names the licences `MIT` and `Markedly Commercial Licence` and the copyrights of HaikuCode's contributors, Druware Software Designs and Martin Mitáš. It installs the statement file at `data/licenses/Markedly Commercial Licence`, and `LICENSE` (HaikuCode's MIT text), `COPYING-markedly` and `LICENSE-markedly` (Markedly's `COPYING` and GPLv3 text) and `LICENSE-md4c.md` (md4c's notice) under `documentation/packages/haikucode`. `package create` checks the licence names: on Haiku on 2026-11-03 a probe package (not one built by `tools/make-package`) was refused with "License 'X' isn't contained in package!" for a name that was neither a licence in `/boot/system/data/licenses` nor a file at `data/licenses/<name>` inside the package, and was accepted once that file was there. That is why the statement file is part of the package. On the same day `tools/make-package --no-build` then produced a package with the statement file in place (see the previous section).
- The HaikuPorts recipe names `MIT` and `GNU GPL v3`, because it describes a build from source by someone else, who is bound by the tree's licences. It has not been run in haikuporter and is not submitted.
- The repository (`Druware/HaikuCode` on GitHub) is private. The recipe's source archive is the tag's archive on GitHub, so haikuporter cannot fetch it.
- A package or a GitHub release with the `.hpkg` attached is a distribution of the combined binary. Building and installing a package on your own machine is not distribution (see the summary of Markedly's `COPYING` above); handing it to anyone else is. Such a release stays inside the private repository until the terms of the commercial licence are published. `docs/releasing.md` lists where this falls in a release.

## Provenance and keeping it honest

`third_party/markedly/PROVENANCE.md` lists every copied file with its path in the Markedly repository, the commit it was copied from (`80fb040`), the date (2026-11-02) and the md4c version, and records that no copied file has been edited. Rules for the directory:

- Do not edit a file under `third_party/markedly/`. HaikuCode-specific behaviour goes in HaikuCode's own files (`src/ui/MarkdownPreviewView.{h,cpp}` is the model). If an edit ever becomes unavoidable, list it in `PROVENANCE.md`, "Local edits", in the same change.
- The directory keeps Markedly's namespaces, names and coding style; HaikuCode's coding conventions do not apply to it.
- A new file ported from Markedly (a test, say) keeps Markedly's licence, starts with a provenance comment rather than HaikuCode's MIT header, and is added to the "Derived files outside this directory" table of `PROVENANCE.md`.
- Markedly's `COPYING` has a "Contributions" section: its commercial option depends on Druware holding sufficient rights in every part of the software, and contributions to Markedly are accepted only under an agreement that grants those rights. Read it before proposing any change to the copied files.
