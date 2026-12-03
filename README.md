<p align="center">
  <img src="docs/branding/assets/hilo-icon-128.png" alt="The HiLo icon" width="128" height="128">
</p>

<h1 align="center">HiLo Developer Studio</h1>

<p align="center"><em>Ideas to Applications.</em></p>

![HiLo's main window](docs/screenshots/marketing/hilo-main-window.png)

HiLo (short for HiLo Developer Studio) is a native IDE for [Haiku](https://www.haiku-os.org). It is written in C++17 against the public Haiku API, with no Qt, and it follows the one-window workflow of Xcode: a Navigator on the left, the editor in the middle, an Inspector on the right and a Debug area below, with Build, Run, Stop and Debug buttons and a scheme pop-up in the toolbar.

> **HiLo is an alpha (1.0.10-alpha).** It is early and small, and it has been built and tried on one Haiku machine (R1/beta6). Expect rough edges. [docs/status.md](docs/status.md) lists what was checked and what was not.

## New to HiLo? Start here

If you have used Xcode, Visual Studio or any other IDE you already know the idea: you open a *project*, it lists your *targets* (an application, a library, a test suite), and a *scheme* says which target to build and run and how. HiLo keeps that in one text file, `<name>.hiloproj`, and writes the Makefile for you.

1. Build and start HiLo (see below).
2. **File > New Project...** and pick a template, or open `examples/HelloHaiku`.
3. Press **Build**, then **Run**. Compiler errors appear in the Issues navigator; click one to jump to the line.
4. Set a breakpoint by clicking the gutter and choose **Product > Debug**.
5. **Help > HiLo Help** opens the [user guide](docs/user-guide.md), which goes through each of these by task.

Already have a project? **File > Import** reads a Makefile or Jamfile.

## What it does

- **Edit** with syntax colouring, a jump bar, find and replace in the file or the whole project, a symbols navigator and configurable key bindings (HiLo, Xcode, Visual Studio and IntelliJ presets).
- **Build and run** C and C++ projects through a generated Makefile; targets can depend on other targets.
- **Debug** with gdb: breakpoints (also conditional), stack frames, variables, watches, threads, registers and memory.
- **Test** with CppUnit targets and a Tests navigator that shows pass and fail marks.
- **Source control** with git: status, commit, a diff of each file against HEAD, per-file history, and PatchWork compare-and-merge.
- **Markdown** files open beside a live preview.
- **Language servers**: with clangd installed (`pkgman install llvm17_clang`) C and C++ get clangd's colours, live errors and warnings, Jump to Definition and completion.
- **A chat** with Claude or any OpenAI-compatible service (including local ones such as Ollama) that can read your project, build it, run its tests and propose changes as diffs you apply or reject. You bring your own API key; nothing is sent until you start a conversation.
- English and German interface.

## Recent changes

The full list is in [CHANGELOG.md](CHANGELOG.md). Lately:

- **1.0.10-alpha**: fully MIT; Help finds the user guide from a build folder; this README. It also carries the changes below, which were never tagged on their own.
- **1.0.8-alpha**: editor plugins (a file can open in a view of its own); a PatchWork compare-and-merge tab and Apply Patch; `.issues` files open in the I Have Issues editor; target dependencies; language server support with clangd; chat skills, `AGENTS.md` instructions and conversation compaction.
- **1.0.7-alpha**: a Settings window, editor font and column marker, key bindings with presets, conditional breakpoints and watch expressions.
- **1.0.6-alpha**: several projects open at once, threads, registers and memory in the debugger, and an Inspector with History and Quick Reference tabs.

## Build it

On Haiku, with the development tools installed:

```
git clone https://github.com/Druware/HiLoDeveloperStudio.git
cd HiLoDeveloperStudio
make              # builds the app
make test         # optional; needs: pkgman install cppunit_devel
```

The app is built into `objects.<arch>-<compiler>-<debug|release>/`. To make an installable package, run `tools/make-package`. The tests also run on macOS and Linux (`make -f Makefile.host test`).

## Documentation

| Document | What is in it |
|---|---|
| [docs/user-guide.md](docs/user-guide.md) | The user guide, by task |
| [docs/status.md](docs/status.md) | What was verified on Haiku, and the known limitations |
| [docs/architecture.md](docs/architecture.md) | How the code is organised |
| [docs/project-file-format.md](docs/project-file-format.md) | The `.hiloproj` format |
| [docs/editor-plugins.md](docs/editor-plugins.md) | Writing an editor plugin |
| [docs/roadmap.md](docs/roadmap.md) | Milestones and open decisions |
| [docs/releasing.md](docs/releasing.md) | Versioning and releases |
| [docs/migrating-from-haikucode.md](docs/migrating-from-haikucode.md) | For users of HaikuCode, HiLo's former name |

Haiku already has the IDEs [Genio](https://github.com/Genio-The-Haiku-IDE/Genio) and [Paladin](https://github.com/HaikuArchives/Paladin); HiLo is another take, not a replacement.

## Contributing

Issues and pull requests are welcome. Code follows the Haiku coding guidelines (tabs, 80 columns, `fMember` names); `src/core` must not include Haiku headers so that it also builds on other hosts; every user-visible string goes through `B_TRANSLATE()` and into both catalogs in `locales/`.

## Licence

HiLo is MIT (see [LICENSE](LICENSE)), and so is everything it includes: the Markdown preview from Markedly, the issues editor from I Have Issues, PatchWork's diff code and md4c. Druware Software Designs, which owns Markedly, I Have Issues and PatchWork, keeps the right to offer commercial licences as well. [docs/licensing.md](docs/licensing.md) has the details.
