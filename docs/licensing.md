# HiLo Developer Studio licensing

This document says which licence covers which part of the tree and what follows from that for anyone who wants to distribute a build. It describes the situation as of 2026-11-03. Nothing here is legal advice, and it has not been reviewed by a lawyer. The product was named HaikuCode up to and including 1.0.4 alpha; the rename to HiLo Developer Studio changed the wording of the copyright holder in `LICENSE`, the file headers and the package metadata from "HaikuCode contributors" to "HiLo Developer Studio contributors", and nothing else about the licences. The dated decisions below keep the name of their time where it matters.

## Summary

HiLo is fully MIT. Since 2026-12-03 every part of the tree is under the MIT License: HiLo's own sources (Copyright 2026 HiLo Developer Studio contributors), the vendored Markedly, I Have Issues and PatchWork code (Copyright 2026 Druware Software Designs, in each case with the MIT text in the directory's `LICENSE`) and md4c. Anyone may build, use, change and distribute HiLo, source or binary, under MIT terms. Druware Software Designs, which owns Markedly, I Have Issues and PatchWork and holds the rights to its own contributions, keeps the right to license that code commercially as well (`COPYING` in `third_party/markedly` and `third_party/ihaveissues` names the commercial option, negotiated with dru@druware.com); MIT, once granted for a version, stays granted for that version. The decisions of 2026-11-03 ("commercial for now") and 2026-11-06 (a Commercial support licence, source under MIT once stable) are superseded by the decision of 2026-12-03 below and are kept as the record. Releases up to and including 1.0.8-alpha carry the earlier wording in the About box and the package.

## What is under which licence

| Part of the tree | Licence | Where it is stated |
|---|---|---|
| HiLo's own sources: `src/`, `tests/` (except the ported Markedly tests below), `tools/`, `packaging/`, `locales/`, `examples/`, `docs/`, `resources/`, `Makefile`, `Makefile.host`, `HiLo.hiloproj`, `VERSION`, `CHANGELOG.md` | MIT, Copyright 2026 HiLo Developer Studio contributors ("HaikuCode contributors" up to and including 1.0.4 alpha, before the rename). Chosen provisionally (see `docs/roadmap.md`, "Open decisions") | `LICENSE`, and the MIT header on every source file; `tests/TestRunner.cpp` has no header because a test requires it to be byte-identical to the runner HiLo generates for unit-test targets |
| `third_party/markedly/` except md4c: the portable Markdown kit (`kit/src`, `kit/include`), the Haiku preview (`haiku/src`) and the conformance fixtures (`fixtures/`) | MIT or commercial, at the licensee's choice, Copyright 2026 Druware Software Designs (since 2026-11-03; before that GPLv3 or commercial) | `third_party/markedly/COPYING` (the choice between the two) and `third_party/markedly/LICENSE` (the MIT text), both rewritten here by the owner on 2026-11-03 and recorded in `PROVENANCE.md`, "Local edits"; the other copied files are unchanged, and each copied source file also starts with Markedly's own header comment |
| `third_party/markedly/kit/third_party/md4c/`: md4c 0.6.0, the Markdown parser, vendored by Markedly unmodified from upstream | MIT, Copyright 2016-2026 Martin Mitáš | `third_party/markedly/kit/third_party/md4c/LICENSE.md` |
| The ported Markedly tests: `tests/MarkedlyTestSupport.h` and `tests/MarkedlyAdapterTest.{h,cpp}`, `MarkedlyCanonicalTextTest.{h,cpp}`, `MarkedlyFixturesTest.{h,cpp}`, `MarkedlyLinkSafetyTest.{h,cpp}`, `MarkedlyPreviewTextTest.{h,cpp}` | Markedly's licence (derivative of Markedly's tests): MIT or commercial, at the licensee's choice, like the code they test | A provenance comment at the top of each file instead of HiLo's MIT header; the mapping to the original test files is in `third_party/markedly/PROVENANCE.md` |
| `src/ui/MarkdownPreviewView.{h,cpp}` | MIT. HiLo's own wrapper: it subclasses `markedly::PreviewView` and calls the kit without changing either | `LICENSE`, the MIT header in the files |
| `third_party/ihaveissues/` (the I Have Issues kit and issue views) and `third_party/patchwork/` (PatchWork's diff model and process runner) | MIT, Copyright 2026 Druware Software Designs (the kit was GPLv3 or commercial until 2026-12-03; its `COPYING` now offers MIT or commercial) | `third_party/ihaveissues/COPYING`, `LICENSE` and `haiku/LICENSE`, `third_party/patchwork/LICENSE`, and each directory's `PROVENANCE.md` |

Everything else the project uses at run time or build time (the Haiku API, `make`, gcc, cppunit, which HiLo's own tests and the unit-test targets of projects opened in HiLo link, gdb, ctags, git) is not part of this tree and is not distributed with it.

## What the combination means

Markedly's `COPYING` (as rewritten on 2026-11-03) offers two options and the licensee picks one:

- MIT: free of any charge and for any use, including commercial use and redistribution in source or binary form, as long as the copyright and permission notice are kept with copies; the software comes with no warranty. `LICENSE` is the text that actually binds; `COPYING` is a summary.
- Commercial: a licence negotiated with Druware (dru@druware.com) for terms MIT does not give, such as no notice requirement, a warranty, an indemnity or support.

HiLo links the vendored kit and preview into its executable (`MarkdownPreviewView` calls them directly), so a built HiLo binary is a combined work of HiLo's MIT code, md4c's MIT code and Markedly's MIT-or-commercial code. In practice that means:

- Anyone who builds from the tree can distribute the binary under MIT alone, by taking Markedly's MIT option: every part is then MIT, with the notices of HiLo (`LICENSE`), Markedly (`third_party/markedly/LICENSE`) and md4c (`LICENSE.md`) kept with the copies. The MIT terms do not require disclosing source. The other choice a licensee has is to negotiate Markedly's commercial option.
- Druware's own binaries are MIT as well since 2026-12-03 (next section); before that they took the Markedly code under the commercial option.
- The MIT licence of HiLo's own files is not changed by any of this, and the source tree keeps the per-directory licences listed above.
- md4c's MIT licence asks that its copyright and permission notice accompany copies; its `LICENSE.md` is kept in the tree and a distribution that includes md4c should carry it (the package does, see below). Markedly's `COPYING` also points at a `NOTICE` file for third-party notices; that file was not copied (see `PROVENANCE.md`, "Not copied"), so md4c's own `LICENSE.md` is the notice that is present here.

History: until 2026-11-03 the vendored Markedly code was GPLv3 or commercial, and a combined binary could not be distributed under MIT terms alone (the GPLv3 would have applied to the whole, with its duty to provide the source). That no longer applies to the tree, but it describes the releases up to 1.0.2-alpha, whose About box and statement file were written for it.

Why the Markedly code was not relabelled as MIT when it was copied on 2026-11-02: both HaikuCode (as HiLo was then named) and Markedly are Druware projects whose long-term licensing was undecided, so the copied code kept Markedly's licence. The change of 2026-11-03 below is the owner's decision for the Markedly code in this tree; how Druware's own binaries are licensed was decided separately, earlier the same day, and is recorded under "Open decisions" in `docs/roadmap.md`.

## The decision of 2026-12-03: fully MIT, Druware keeps the commercial rights

On 2026-12-03 Druware Software Designs decided, ahead of making the repository public, that HiLo goes fully MIT. It replaces the two decisions below.

- Everything in the tree is MIT. For the vendored code of Druware's own projects this is a recorded local edit, as for Markedly on 2026-11-03: `third_party/ihaveissues/LICENSE` is the MIT text and its `COPYING` offers MIT or a commercial licence (it offered the GPLv3 or a commercial licence); see its `PROVENANCE.md`, "Local edits". `third_party/markedly` already was MIT or commercial. `third_party/patchwork` and the `haiku/` views of I Have Issues were MIT already. The I Have Issues and PatchWork repositories have to carry the same licence files; until they do, this tree is ahead of them on purpose.
- Druware's binaries are MIT too. There is no "Commercial support licence" and no "Markedly Commercial Licence" statement any more: the package names the licence `MIT` only, `packaging/Markedly-Commercial-Licence.txt` is gone, and About HiLo says that HiLo and the Markedly and I Have Issues code it includes are MIT.
- Druware retains its commercial rights: as the copyright holder it may still sell commercial licences, support, warranty or indemnity terms for HiLo and for its other projects, and the Markedly and I Have Issues `COPYING` files say so. Contributions to HiLo itself are MIT like the rest; contributions to the vendored directories are subject to the "Contributions" rule of their `COPYING`.
- The repository (`Druware/HiLoDeveloperStudio` on GitHub) is to be made public. That unblocks the HaikuPorts recipe, which is still unverified in haikuporter and needs the checksum of the tag's archive (`docs/releasing.md`, step 12).
- Not changed: the licences of other people's code stay theirs (md4c, MIT, Martin Mitáš), and the names "HiLo", "I Have Issues" and "Druware" and the icons are not licensed by the MIT text.

## Superseded: the decision of 2026-11-03 and 2026-11-06

The two sections that follow are the record of the earlier decisions, written when they were made; the decision above replaces them.

### The decision of 2026-11-03: commercial for now

On 2026-11-03 Druware Software Designs, the owner of HiLo (then named HaikuCode) and of Markedly, decided that the licence of a distributed binary is "commercial for now". This settles M6 decision D1 (`docs/m6-plan.md`), which had been open since 2026-11-02. Precisely:

- What it means: the HiLo binaries Druware distributes include the Markedly code under Markedly's commercial option (option 2 of `third_party/markedly/COPYING`), not under the other option. At the time of the decision the other option was the GPLv3; since the change below it is MIT, but the decision stands: it is a choice of Druware for its own binaries, not something the licences force. A recipient of such a binary gets the terms Druware states for it, not the permissions of the MIT option to pass it on.
- What it does not change: HiLo's own sources stay MIT, and nobody is stopped from building the tree and distributing the result under MIT alone (previous section).
- The terms are not written yet: what a recipient of the binary may do with it has not been put into words. Until it has been, binaries are provided only to people who have been given access to the private repository `Druware/HaikuCode`, and the pre-releases stay inside it.
- "For now": the decision can be revisited. With the Markedly code now under MIT as well, distributing Druware's binaries under MIT would need no new Markedly licence; that is not decided.
- The package metadata: `packaging/PackageInfo.in` names the licences `MIT` and `Markedly Commercial Licence`, no longer `GNU GPL v3`. The second name is a statement file, `packaging/Markedly-Commercial-Licence.txt`, which `tools/make-package` installs in the package at `data/licenses/Markedly Commercial Licence`. It states which of Markedly's options applies to the package and that it is not the terms themselves.
- The About box states the decision (the exact sentence is in the next section).
- The HaikuPorts recipe is kept but parked (its `LICENSE` field is covered in the next section but one). The pull request is not opened while Druware's binaries are commercial for now, and the private repository blocks it anyway.
- The 1.0.1-alpha package attached to the GitHub pre-release predates the decision: its metadata names `MIT` and `GNU GPL v3` and its About box shows the older sentence.
- Verified on Haiku on 2026-11-03 (the same R1/beta6 machine as before), before the 1.0.2-alpha release: in a scratch copy of the tree, with the existing debug build of HaikuCode (the name then) copied in as the product, `tools/make-package --no-build` ran to completion and `package create` accepted the names. `package list` of the result showed the attributes `license: MIT` and `license: Markedly Commercial Licence` and the file `data/licenses/Markedly Commercial Licence` (1550 bytes) next to the documentation files. The 1.0.2-alpha package was then built from the tag on the same machine with the release build, with those two licence attributes and the statement file (`docs/releasing.md` and the Status table of `README.md` have the details). All of that carries the wording of the time, "GPLv3 or commercial".

## The change of 2026-11-03: MIT or commercial

Later on 2026-11-03 the owner of Markedly, Druware Software Designs, changed the licence of the vendored Markedly code in this tree from "GPLv3 or commercial" to "MIT or commercial". The owner's words: change the MarkedlyApp licensing from GPL/Commercial to MIT/Commercial for this project, and change it in the main line too, as that is the owner's code as well. The change is a recorded local edit made here ahead of the Markedly mainline; the mainline is the owner's to change and has not been touched from this tree. Precisely:

- The vendored Markedly code (the kit, the Haiku preview and the fixtures under `third_party/markedly/`) and the ported Markedly tests (`tests/MarkedlyTestSupport.h` and `tests/Markedly*Test.{h,cpp}`) are MIT or commercial, at the licensee's choice, instead of GPLv3 or commercial.
- `third_party/markedly/LICENSE` holds the MIT text (Copyright (c) 2026 Druware Software Designs), and `third_party/markedly/COPYING` was rewritten: option 1 is the MIT License (free for any use, keep the notices, no warranty); option 2 is a commercial licence for terms MIT does not give, such as no notice requirement, a warranty, an indemnity or support, negotiated with dru@druware.com. Both files are local edits and no longer copies of the Markedly files (`PROVENANCE.md`, "Local edits"); the other files of the directory are still byte-for-byte copies.
- Druware's binaries keep taking the Markedly code under the commercial option ("commercial for now" stays). The package keeps naming `MIT` and `Markedly Commercial Licence`, and the statement file `packaging/Markedly-Commercial-Licence.txt` is reworded for the MIT-or-commercial choice.
- The About box changes in one place only: "(GPLv3 or commercial)" becomes "(MIT or commercial)". The sentence still says that the binaries Druware Software Designs distributes include the code under the commercial licence. The German catalog follows.
- The HaikuPorts recipe's `LICENSE` becomes `MIT` only, since a build from source by someone else is now bound by MIT throughout: HiLo, md4c and Markedly's MIT option. The recipe stays parked, because Druware's binaries are commercial for now and the repository is private (decision D4 is open).
- History is not rewritten. Releases up to and including 1.0.2-alpha (2026-11-03) carry the old wording, "GPLv3 or commercial", in the About box and in the statement file; the new wording applies from 1.0.3-alpha on. Earlier commits keep the GPLv3 text of `LICENSE` and the old `COPYING` in their history.
- Run on Haiku (2026-11-04, with 1.0.3-alpha): the tree with this change was built (`make -j4`, 0 warnings) and tested (`make test` 501 of 501), `locales/en.catkeys` regenerated with `make catkeys` was identical to the merged one, and the About text of a scratch build was read by script: "HaikuCode 1.0.3 alpha" and "(MIT or commercial)" (as text, no screenshot). Then the 1.0.3-alpha package was built from the tag (2026-11-04, 08:54 to 08:56 EST) and extracted, and `cmp` showed that its `data/licenses/Markedly Commercial Licence` equals `packaging/Markedly-Commercial-Licence.txt` (the reworded statement) and that its `COPYING-markedly` and `LICENSE-markedly` equal `third_party/markedly/COPYING` and `LICENSE`; `package list` shows the licences `MIT` and `Markedly Commercial Licence`. Not done: that package was not installed (its installation waits for a reboot of the Haiku machine), so the statement file was not seen at its installed place, and the German About text was not looked at (see `docs/releasing.md`, "Where 1.0.3-alpha stands").
- When the Markedly mainline makes the same change, `third_party/markedly/` can be synced with it and the two entries in "Local edits" of `PROVENANCE.md` removed.

### The decision of 2026-11-06: Commercial support licence now, MIT source once stable

On 2026-11-06 Druware Software Designs decided how HiLo is licensed and sold, which refines "commercial for now" above. This is the wording the druware.com product page uses (`docs/web/hlds-product.md`). Precisely:

- The code and binaries are released now under a Commercial support licence. Once the project is stable, the source itself will be published under the MIT licence. Until then the repository stays private; the MIT text in `LICENSE` and the file headers describes what the source is to be published under, and nobody receives it under MIT by any public act yet.
- Price, as planned: free to use during Alpha and Beta; afterwards free for non-commercial use, and commercial use is $9.99 a month or $99.99 a year by subscription, cancel at any time. Purchase options will not be available until HiLo reaches usable maturity, and the dates are to be determined. Purchasing will happen in the app, not on the website. None of this is on sale today.
- Not done yet: the text of the Commercial support licence is not written, so the statement file `packaging/Markedly-Commercial-Licence.txt`, the package's licence names and the About box still carry the wording of 2026-11-03 until it is. The page's `license` field names the Commercial support licence, and that name should have a document to point at before the page goes live.
- Unchanged: the vendored Markedly code is MIT or commercial at the licensee's choice, and Druware's binaries take it under the commercial option.

## What the About box and the package say

- About HiLo says that HiLo is distributed under the terms of the MIT License, as is the Markedly and I Have Issues code it includes, and points at this document. (Up to and including 1.0.8-alpha it also said that Druware's binaries include Markedly under a commercial licence; up to 1.0.2-alpha it said "GPLv3 or commercial".)
- The package that `tools/make-package` builds (`packaging/PackageInfo.in`) names the licence `MIT` and the copyrights of HiLo's contributors, Druware Software Designs and Martin Mitáš. It installs `LICENSE` (HiLo's MIT text), `COPYING-markedly` and `LICENSE-markedly`, `LICENSE-md4c.md`, `LICENSE-ihaveissues` and `LICENSE-patchwork` in the documentation directory, so that the notices travel with the binary.
- The HaikuPorts recipe names `MIT`. It has not been run in haikuporter; its source is the tag's archive on the public repository.
- A package or a GitHub release with the `.hpkg` attached may be distributed by anyone under the MIT terms, with the notices kept. `docs/releasing.md` lists where this falls in a release.

## Provenance and keeping it honest

`third_party/markedly/PROVENANCE.md` lists every copied file with its path in the Markedly repository, the commit it was copied from (`80fb040`), the date (2026-11-02) and the md4c version, and records the local edits: `COPYING` and `LICENSE` were rewritten on 2026-11-03 (the relicensing above); every other copied file is unchanged. Rules for the directory:

- Do not edit a file under `third_party/markedly/` except as a recorded local edit. HiLo-specific behaviour goes in HiLo's own files (`src/ui/MarkdownPreviewView.{h,cpp}` is the model). `LICENSE` and `COPYING` are such recorded edits now. If another edit ever becomes unavoidable, list it in `PROVENANCE.md`, "Local edits", in the same change.
- The directory keeps Markedly's namespaces, names and coding style; HiLo's coding conventions do not apply to it.
- A new file ported from Markedly (a test, say) is MIT or commercial like the rest of Markedly, starts with a provenance comment rather than HiLo's MIT header, and is added to the "Derived files outside this directory" table of `PROVENANCE.md`.
- Markedly's `COPYING` has a "Contributions" section: its commercial option depends on Druware holding sufficient rights in every part of the software, and contributions to Markedly are accepted only under an agreement that grants those rights. Read it before proposing any change to the copied files.
