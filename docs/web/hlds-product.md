# HiLo Developer Studio product record

This file holds the content for the HiLo Developer Studio record on www.druware.com (`/products/hlds`), which replaces the HaikuCode page at `/products/hcode`. Enter it in the Druware-Admin product editor: create a new product, paste the Summary and Description blocks below into their fields (without the fence lines), then set the other fields from the Fields section and upload the assets. `hlds-product.json` holds the same record as a JSON payload; its summary and description strings equal the Markdown here. Nothing has been posted to the API. The copy states version 1.0.5-alpha; update it when a newer release goes out.

## Summary

````markdown
## Native development. From High level to Low.

**HiLo Developer Studio** is an IDE for Haiku OS, built natively on the public Haiku API and modelled on Xcode's workflow. It keeps everything you need, from the first idea to the last register, in one window: edit, build, run, debug, search, commit and test.

HiLo is an alpha (1.0.5-alpha), and it is free to use during Alpha and Beta. It was called HaikuCode until 1.0.4-alpha.
````

## Description

````markdown
## Ideas to Applications.

HiLo Developer Studio (HiLo for short) is a native IDE for Haiku OS. The name is the idea: high level to low level, one tool that takes you from the thing you want to make down to the code that makes it. It is written in C++17 against the public Haiku API, with no Qt and no private headers, so it looks and behaves like it belongs on your desktop. It is modelled on Xcode's workflow, and it has its own take on it.

HiLo is an alpha, version 1.0.5-alpha: early, small, and honest about it. It has been built and tried on one Haiku machine so far, so expect rough edges, and tell us where they are.

---

## What it is like to use

### One window, everything in reach

A navigator on the left, tabbed editors in the middle, an inspector on the right and a debug area underneath, with a toolbar of Build, Run, Stop and Debug and a scheme pop-up. Your project is organised as targets, configurations and schemes, so switching between a debug build and a release build, or between running your app and running its tests, is one choice in one place. Syntax highlighting for C, C++ and `.rdef`, line numbers, inline error badges, a jump bar and a Find bar are all there.

### Build, run, debug

Press Run and HiLo builds your project, streams the output to a console and shows compiler errors in an Issues navigator that opens the file at the right line. Start a project from a template (application, command-line tool, shared library or static library), or bring in an existing Makefile or Jamfile. When something needs a closer look, the debugger drives gdb from HaikuPorts, with breakpoints in the gutter, stack frames, variables and the usual step buttons.

### Find, track and test

Search across the whole project and replace, browse symbols as an outline, see what has changed in git and commit the files you choose, all without leaving the window. Write unit tests in CppUnit and watch them pass or fail in a Tests navigator, with failures that take you straight to the line.

### See it as you write it

Markdown files open beside a live preview, and JSON files open as a tree with parse errors shown where they are. Writing the README in the same window as the code it describes is a small pleasure.

### A second pair of eyes

A Claude chat sits in the navigator. Bring your own Anthropic API key, kept in Haiku's key store, or point it at an OpenAI-compatible service. It can read your project, search, build, run tests and suggest changes as diffs that you apply or reject, and it asks before it goes outside the project. The chat is the youngest part of HiLo, so treat it as one to try rather than one to lean on.

---

## Formerly HaikuCode

HiLo Developer Studio was called HaikuCode up to 1.0.4-alpha. If you used that, your settings, saved conversations and API keys move across on first start, your `.hcproj` projects still open, and the new package replaces the old one. A short migration note covers what is left for you to tidy up.

---

## Price

Free to use during Alpha and Beta.

Purchase options will not be available until HiLo reaches usable maturity, and the dates are to be determined. These are the planned terms for after that: HiLo will be free for non-commercial use, and commercial use will be $9.99 a month or $99.99 a year, by subscription, which you can cancel at any time. You will buy in the app itself, not on this website, so there is nothing to buy here today.

---

## Licence

HiLo is released now under a Commercial support licence. Once the project is stable, the source itself will be published under the MIT licence.

---

## Platforms

HiLo runs on Haiku, and only on Haiku. It ships as an x86_64 package, and you will want `gdb` from HaikuPorts for debugging (`pkgman install gdb`); `ctags` is optional and gives a richer symbol outline (`pkgman install ctags`). Alpha builds are available on request.

---

## Who it is for

Haiku developers who like a single-window workflow and would like build, debug, find, git and tests in one native app. People who are happy to try an alpha and say what breaks. It is not yet for anyone who needs a mature, widely tested tool today, and it does not have code completion or code folding.

*Same spirit. A brighter tomorrow.*

HiLo Developer Studio is an independent project. It is not affiliated with or endorsed by Apple, Haiku, Inc. or any owner of the BeOS name; Xcode is a trademark of Apple Inc.
````

## Fields

- name: `HiLo Developer Studio`
- short: `hlds`
- license: `Commercial support licence (source to be published under MIT once stable)`. It names the licence the binaries are released under today and says, in a few words, what is planned for the source, without claiming that the source is MIT already. Shorten it to `Commercial support licence` if the field is displayed as a badge.
- downloadUrl: `null`
- documentationUrl: `null`
- iconUrl: `/api/asset/hlds-icon-512.png` (the user must export and upload this asset)
- appStoreApple, appStoreMs, appStoreGoogle, appStoreAmazon: `null`
- directOsx, directWinArm, directWinX64, directGnome, directKde: `null`
- directHaiku: `null` (no hosted file exists yet, see Open decisions)
- repoGithub: `null` (the repository is private)
- tags: `[]`
- meta: `{}`
- collections: `[]`

## Assets to upload

- Icon (`hlds-icon-512.png`): render `docs/branding/assets/hilo-icon-large.svg` to a 512 px PNG, for example `rsvg-convert -w 512 -h 512 hilo-icon-large.svg -o hlds-icon-512.png` or with cairosvg. The kit's largest PNG is `hilo-icon-256.png`; use it only if 512 px is not needed, since scaling it up softens the edges. Keep the transparent background (Haiku icons have no tile).
- Header logo, light page background: `docs/branding/assets/hilo-lockup-horizontal.svg`. Dark page background: `docs/branding/assets/hilo-lockup-horizontal-dark.svg`. Both are at least 160 px wide on screen. Do not retype the wordmark or put the full-colour version on yellow, blue or green.
- Screenshots, from `docs/screenshots/marketing/`. All were taken from the installed 1.0.5-alpha package on Haiku, at 1411x935, and show no old name. Use `hilo-main-window.png` as the hero image.
  - `hilo-main-window.png`. Caption: HiLo Developer Studio: one native Haiku window for navigating, editing, building and debugging. Alt: HiLo main window with the project navigator on the left, a C++ source file in the editor and the debug area with a successful build below.
  - `hilo-build-issues.png`. Caption: Compiler errors appear in the Issues navigator and inline, right on the line. Alt: HiLo after a failed build: the Issues navigator lists one error and the editor shows a red inline message on line 27.
  - `hilo-debugger.png`. Caption: Set a breakpoint, run, and inspect the stack and variables, backed by gdb. Alt: HiLo paused at a breakpoint: the current line highlighted, the call stack in the navigator and local variables in the debug area.
  - `hilo-tests.png`. Caption: Run CppUnit tests and jump straight to the failing assertion. Alt: HiLo Tests navigator showing two passing tests and one failing test, with the failing assertion selected in the editor.
  - `hilo-markdown-preview.png`. Caption: Write Markdown with a live side-by-side preview. Alt: HiLo editing a README with the Markdown source on the left and the rendered preview on the right.
  - `hilo-source-control.png`. Caption: Review your changes as a diff and commit without leaving the IDE. Alt: HiLo Source Control navigator listing a modified file, with the editor showing its diff in green and red.
  - Not for the page: `hilo-about.png`, because its licence text (own code MIT, binaries commercial) predates the 2026-11-06 wording.
  - There is no screenshot of the Claude chat navigator yet; taking one needs someone at the Haiku machine for the key store dialog.
- Icon alt text for the page header: "HiLo Developer Studio icon: a three-dimensional H with a yellow left pillar, a blue right pillar and a green glass crossbar."

## Open decisions

- Redirect: `/products/hcode` should redirect (301) to `/products/hlds` once the new record is live, and the old record should then be unpublished or deleted. The earlier HaikuCode record may also have used the slug `haikucode`; check for any other inbound links.
- Download hosting: `directHaiku` is `null` because no hosted file exists. The package is built by `tools/make-package` as `hilo-<version>-1-x86_64.hpkg` and the previous page expected a `.hpkg.zip` under `https://www.druware.com/downloads/`. Decide whether to host it there (and then set `directHaiku` to the real URL), serve it from the private GitHub pre-release (not publicly reachable), or keep handing builds out by request. The copy currently says "Alpha builds are available on request"; confirm that is still how it works, and who people should ask (no contact path is stated in the copy).
- Licence terms: the Commercial support licence is not written yet. Before the page goes live, decide what its text says and where it is published, so that "released under a Commercial support licence" points at something a reader can read. The MIT publication of the source is a later step with no date, and the page says so without one.
- Trademark: `docs/branding/README.md` says no trademark check on "HiLo" has been done, and recommends one before a commercial push. The planned subscription is that push. The closing disclaimer on the page covers non-affiliation only.
- Claims to re-check before publishing: the Claude chat and OpenAI-compatible endpoints are described as young; the 1.0.5-alpha changelog says its changes were not tried by hand in the running IDE, and the rename was not verified on Haiku when written. The copy makes no claim about the rename working beyond what the migration note says is intended, but "your settings, saved conversations and API keys move across on first start" describes what the code is written to do, not something seen on a Haiku machine. Soften it or verify it before launch.
- Collections and tags: whether to add HiLo to a Developer Tools collection, and any tags, are left empty.
- Typography: the page uses the script tagline "Ideas to Applications." and the sign-off "Same spirit. A brighter tomorrow." as plain italic Markdown text. The brand guide sets them in Caveat Brush; that needs site styling, not copy.
