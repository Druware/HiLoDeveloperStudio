# HiLo Developer Studio product record

This file holds the content for the HiLo Developer Studio record on www.druware.com (`/products/hlds`), which replaces the HaikuCode page at `/products/hcode`. Enter it in the Druware-Admin product editor: create a new product, paste the Summary and Description blocks below into their fields (without the fence lines), then set the other fields from the Fields section and upload the assets. `hlds-product.json` holds the same record as a JSON payload; its summary and description strings equal the Markdown here. Nothing has been posted to the API. The copy states version 1.0.5-alpha; update it when a newer release goes out.

## Summary

````markdown
## From high level to low level, in one native window.

**HiLo Developer Studio** is an IDE for Haiku OS, built natively on the public Haiku API and modelled on Xcode's workflow. It keeps everything you need, from the first idea to the last register, in one window: edit, build, run, debug, search, commit and test. *Ideas to Applications.*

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

After that, HiLo is free for non-commercial use. Commercial use is $9.99 a month or $99.99 a year, by subscription, and you can cancel at any time.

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
- license: `null` (the page body states the pricing; the terms of the commercial licence are not written yet, so no licence name is claimed)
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
- Screenshots, from `docs/screenshots/`. All of them were taken before the rename, so check each before use. The toolbar's scheme pop-up reads "HaikuCode" in `main-window.png`, `tests-navigator.png` and `markdown-preview.png`, and the project tree and the visible document text in those three say HaikuCode as well, so they are not suitable until retaken. `debugger-paused.png` and `changes-view.png` do not show the product name in the window chrome (the scheme is the example project, HelloHaiku), but each shows an old name in content: a HaikuCode file path in the gdb console, and `application/x-vnd.HaikuCode-HelloHaiku` in the sample code. They are usable as they are only if that is acceptable. The older images also show test counts (285) that are far below the current figure, so captions below do not quote numbers. Recommended: retake all of them in HiLo 1.0.5-alpha, and add one of the Chat navigator, which has no screenshot at all.
  - `debugger-paused.png`. Caption: A paused debug session, with the stack, the variables and the step buttons. Alt: HiLo paused at a breakpoint in a small Haiku program: the current line is marked in green, the variables pane lists the locals, and a row of icon buttons for Continue, Pause and the step commands sits above the console.
  - `changes-view.png`. Caption: The Source Control navigator and a diff against the last commit. Alt: HiLo showing a list of changed files on the left and, in the editor, a diff against the committed version with removed lines in red and added lines in green.
  - `tests-navigator.png` (retake first). Caption: The Tests navigator, with every suite and test listed. Alt: HiLo's Tests navigator listing test suites and their tests with green passed markers, and the source of a test open in the editor.
  - `markdown-preview.png` (retake first). Caption: Markdown editing with the editor on the left and a live preview on the right. Alt: HiLo with a Markdown file open: the colour-highlighted source on the left and the rendered headings, text and code on the right.
  - `main-window.png` (retake first; it has a stray tooltip noted in `docs/marketing.md`, which is not visible in the current file but check). Caption: The HiLo main window: navigator, editor and debug area. Alt: HiLo on Haiku OS showing a project tree with Tracker file icons on the left, a C++ source file in the editor, and the debug area with a console below.
  - Not used: `project-find.png` (its content is outdated).
- Icon alt text for the page header: "HiLo Developer Studio icon: a three-dimensional H with a yellow left pillar, a blue right pillar and a green glass crossbar."

## Open decisions

- Redirect: `/products/hcode` should redirect (301) to `/products/hlds` once the new record is live, and the old record should then be unpublished or deleted. The earlier HaikuCode record may also have used the slug `haikucode`; check for any other inbound links.
- Download hosting: `directHaiku` is `null` because no hosted file exists. The package is built by `tools/make-package` as `hilo-<version>-1-x86_64.hpkg` and the previous page expected a `.hpkg.zip` under `https://www.druware.com/downloads/`. Decide whether to host it there (and then set `directHaiku` to the real URL), serve it from the private GitHub pre-release (not publicly reachable), or keep handing builds out by request. The copy currently says "Alpha builds are available on request"; confirm that is still how it works, and who people should ask (no contact path is stated in the copy).
- How subscriptions are sold: the copy states the prices ($9.99 a month, $99.99 a year, cancel at any time) but has no buy link and says nothing about payment, invoicing, taxes, how a commercial user is told apart from a non-commercial one, or what a subscription unlocks if the binaries are free for non-commercial use. Those need a decision, a seller (own checkout, Paddle, Stripe and so on) and written licence terms. Until then the page should not link to a purchase.
- Licence field: left `null`. The only accurate short string would be a pricing summary, which is not a licence name, and the commercial terms and the Alpha and Beta end dates are not written. `docs/licensing.md` and `docs/marketing.md` (the "Do not say" list) were written when the binaries were commercial and unavailable, and still say so; they need updating to match this pricing decision, and the page copy deliberately does not say "open source", "MIT" or "free" without the qualification the user gave.
- Alpha to Beta: no dates are stated, and "Free to use during Alpha and Beta" has no end date by design. Decide whether to announce one.
- Trademark: `docs/branding/README.md` says no trademark check on "HiLo" has been done, and recommends one before a commercial push. Charging a subscription is that push. The closing disclaimer on the page covers non-affiliation only.
- Claims to re-check before publishing: the Claude chat and OpenAI-compatible endpoints are described as young; the 1.0.5-alpha changelog says its changes were not tried by hand in the running IDE, and the rename was not verified on Haiku when written. The copy makes no claim about the rename working beyond what the migration note says is intended, but "your settings, saved conversations and API keys move across on first start" describes what the code is written to do, not something seen on a Haiku machine. Soften it or verify it before launch.
- Collections and tags: whether to add HiLo to a Developer Tools collection, and any tags, are left empty.
- Typography: the page uses the script tagline "Ideas to Applications." and the sign-off "Same spirit. A brighter tomorrow." as plain italic Markdown text. The brand guide sets them in Caveat Brush; that needs site styling, not copy.
