# Releasing HaikuCode

How a HaikuCode version is numbered, what has to agree before it is released, and the steps from a finished tree to a package. The steps are written down as the tools and tests in this tree support them. Where a step has not been run yet, the sections "Where 1.0.2-alpha stands" and "Where 1.0.1-alpha stands" say so.

## The version number

`VERSION` at the repository root is the single source: one line in the form `MAJOR.MIDDLE.MINOR[-VARIETY[.INTERNAL]]`. MAJOR, MIDDLE, MINOR and INTERNAL are decimal numbers without leading zeros (at most 9 digits). VARIETY is one of `development`, `alpha`, `beta`, `gamma` and `golden-master`; no suffix means a final release, and an absent INTERNAL is 0. Examples: `1.0.1-alpha`, `1.0.1-beta.2`, `1.0.1`. `src/core/Version` parses the grammar and writes the other spellings:

| Spelling | Example for `1.0.1-alpha` | Where it is used |
|---|---|---|
| Version text | `1.0.1-alpha` | `VERSION`, the changelog heading, the git tag (`v1.0.1-alpha`) |
| Display version | `1.0.1 alpha` | About HaikuCode, the tag message |
| Package version (`PackageVersion()`) | `1.0.1~alpha` | the recipe's file name, `.PackageInfo`, the `.hpkg` file name; a pre-release is written after `~` so that it sorts before the final version |
| Rdef block | `major 1, middle 0, minor 1, variety B_APPV_ALPHA, internal 0` | `resource app_version` in `resources/HaikuCode.rdef` |

Three places must agree with `VERSION`, and the core tests fail when they do not: `resources/HaikuCode.rdef` (`VersionTest/FilesAgree` compares the `app_version` block), `CHANGELOG.md` (it needs a `## <version>` heading, optionally followed by ` - <date>` or ` (<text>)`; also `VersionTest/FilesAgree`) and the file name of the recipe in `packaging/` (`VersionTest/RecipeNameAgrees`). About HaikuCode does not hold the number anywhere else: it reads it from the `app_version` resource of the executable, so the box always shows what the binary was built with.

`tools/bump-version <version>` moves everything at once. It checks the version against the grammar and everything it is going to change first, then rewrites `VERSION`, rewrites the five version fields of the `app_version` block (nothing else in the rdef changes), adds a `## <version> - <today>` section with empty Added and Changed headings to `CHANGELOG.md` before the first existing section (unless the version has one already). It inserts before the first `##` heading, whatever it is, so a `## Unreleased` section that already holds the changes ends up below the new section: move its content under the new heading by hand and delete the `## Unreleased` heading, as was done for 1.0.2-alpha and renames `packaging/haikucode-*.recipe` to the new package version. It never runs git. It prints what it did and the commit, tag and push commands to run next. A test runs it on a scratch copy of the tree. The two checks of `VersionTest` that read the real tree no longer hard-code the version, so a bump does not break them.

The application signature is not part of the version: `application/x-vnd.Druware-HaikuCode` must not change after the first release.

## Steps of a release

1. Decide the version number and the kind of release (alpha, beta, final).
2. Run `tools/bump-version <version>` from the repository root.
3. Write the changelog section: group what changed as Added, Changed and Known limitations, one paragraph per line, as the earlier sections do. Check the Known limitations against what the Haiku session finds.
4. On the Mac, run `make -f Makefile.host test` (it needs Homebrew's cppunit: `brew install cppunit`) and `make -f Makefile.host syntax-check`. Both must pass without warnings; the tests include the version, changelog and recipe-name checks above and the catalog checks below.
5. Verify on Haiku: sync the tree to the Haiku machine (copy with `tar -m` when its clock is behind the sender's), run `make` and `make test`, start the IDE and go through the user-visible changes since the last release. Record in the README's Status table what was and was not exercised. Nothing is compiled, linked or run on Haiku from the Mac, so a release is only as verified as this session.
6. Commit with the message `Version <version>`. Commit the files `tools/bump-version` printed (`VERSION`, `resources/HaikuCode.rdef`, `CHANGELOG.md`, `packaging`) together with the documentation updates.
7. Tag the commit: `git tag -a v<version> -m "HaikuCode <display version>"`, for example `git tag -a v1.0.1-alpha -m "HaikuCode 1.0.1 alpha"`.
8. Push the commit and the tag: `git push --follow-tags`.
9. On Haiku, from a checkout of the tagged commit, run `tools/make-package` (see "The package" below).
10. Smoke-test the package: `pkgman install` it (on a Haiku machine that has not got the development build in the way), start HaikuCode from the Deskbar, open Help > HaikuCode Help (the guide must come from `documentation/packages/haikucode`) and About HaikuCode (version and licence text).
11. Create the GitHub release for the tag and attach the `.hpkg` with its sha256.
12. Put the checksum of the tag's source archive (the recipe's own `SOURCE_URI`) into the recipe's `CHECKSUM_SHA256`, in a commit of its own after the tag. `tools/bump-version` keeps the previous release's value in the renamed recipe, it does not reset it to the placeholder `<fill in at release>` (which haikuporter would reject), so the tagged recipe carries the old checksum until this step. GitHub does not promise that the checksum of a generated archive stays the same, so check it again before any HaikuPorts submission. Open the HaikuPorts pull request with the recipe only if the distribution route changes to the GPLv3 and the repository is public (`docs/licensing.md`); the recipe is parked while the decision of 2026-11-03 (commercial for now) stands.

## Localisation before a release

HaikuCode has a catalog for English (`locales/en.catkeys`, the source strings, collected on Haiku) and a full German translation (`locales/de.catkeys`); the Makefile says `LOCALES = en de`. A new or changed user-visible string needs three things, and `tests/CatkeysTest` fails the Mac test run until they are done:

- Write it with `B_TRANSLATE()` (or `B_TRANSLATE_COMMENT()` when the string is short and ambiguous).
- Collect `locales/en.catkeys` on Haiku with `make catkeys` and commit the result. The test scans the sources the way Haiku's `collectcatkeys` does and compares the calls with the English catalog in both directions, including the catalog's fingerprint.
- Add the German line to `locales/de.catkeys`. The test checks that every other catalog has the same keys, a non-empty translation and the same placeholders and ICU argument names.

Counts are formatted by `BStringFormat` plural patterns through `src/ui/PluralText`, so a count message is a pattern such as `{0, plural, one{# file} other{# files}}` in the catalogs. About 40 error strings from the portable core and the warnings of File > Import stay English: the core cannot call `B_TRANSLATE()`.

`make catalogs` builds the binary catalogs, `make catalogsinstall` installs them for testing (an installed catalog overrides the one embedded in the executable; this was verified on Haiku), and `make bindcatalogs` embeds the catalogs of `LOCALES` in the executable as resources. The release build uses `bindcatalogs`, so the package needs no separate catalog files.

## The package

`tools/make-package` builds a package on Haiku without haikuporter. It runs on Haiku only (x86_64); `tools/make-package --print-version` prints the package version anywhere. In order, it:

- computes the package version from `VERSION` with the grammar of `tools/bump-version` and reads the revision from the `REVISION` line of `packaging/haikucode-<package version>.recipe`;
- runs the release build, `make DEBUGGER= OPTIMIZE=FULL OBJ_DIR=objects`, and `make bindcatalogs` (unless `--no-build` is given), producing `objects/HaikuCode`;
- assembles `build/package/` from scratch: `apps/HaikuCode` (after `mimeset -f`), the Deskbar menu link `data/deskbar/menu/Applications/HaikuCode`, and under `documentation/packages/haikucode` the user guide, its screenshots, `CHANGELOG.md` and the licence files `LICENSE`, `COPYING-markedly`, `LICENSE-markedly` and `LICENSE-md4c.md`;
- writes `.PackageInfo` from `packaging/PackageInfo.in`, replacing `@VERSION@` and `@REVISION@` and dropping the template's comment lines;
- runs `package create`, which writes `build/haikucode-<package version>-<revision>-x86_64.hpkg`, and lists the package.

The user guide is installed where Help > HaikuCode Help looks first (`src/core/HelpPaths`): the packaged documentation directory, then the user's non-packaged documentation directory (`haikucode/user-guide.md`), then `docs/` next to the executable's parent directory (a source checkout) and `docs/` next to the executable.

`packaging/haikucode-1.0.1~alpha.recipe` is the HaikuPorts recipe. It builds the same way (release build, then `bindcatalogs`) from the archive of the git tag and installs the same files. The tag is spelled as `VERSION` (`v1.0.1-alpha`) and the port version as the package version (`1.0.1~alpha`); the recipe maps one to the other. `x86_gcc2` is excluded because the code is C++17. The recipe has not been run in haikuporter, and every line that follows memory or other recipes instead of a trial says `unverified`. The recipe's `LICENSE` field names `MIT` and `GNU GPL v3`, because a HaikuPorts build is a build from source under the tree's licences; the package that `tools/make-package` builds names `MIT` and `Markedly Commercial Licence` (see "Where 1.0.1-alpha stands"), and neither says anywhere that the binary is MIT alone.

## Where 1.0.2-alpha stands

As of the commit `Version 1.0.2-alpha` and its tag `v1.0.2-alpha` (2026-11-03), the second release; it carries the six changes of the author's issue list of 2026-11-03 and the scheme selector and editor (`CHANGELOG.md`):

- Steps 1 to 8 are done. The version moved with `tools/bump-version 1.0.2-alpha` (`VERSION`, the rdef, the recipe renamed to `packaging/haikucode-1.0.2~alpha.recipe`), the two `VersionTest` cases that hard-coded 1.0.1-alpha were fixed, and the content of `## Unreleased` was moved under the new `## 1.0.2-alpha - 2026-11-03` heading by hand. On the Mac `make -f Makefile.host test` passed 485 of 485. The commit, the tag and the push were done.
- Verified on Haiku (step 5) on 2026-11-03, 20:46 to 20:54 EST, on the same machine as for 1.0.1-alpha (R1/beta6 hrev60299, x86_64, gcc 13.3.0), on the merged tree with the version bump: `make -j4` with 0 warnings and `make test` 485 of 485. Driven by script: with the scheme editor open, Delete Scheme through its alert closed the editor together with the alert and the file went back to `format 1`; Edit Scheme... shows its label with no shortcut (`hey` cannot read a menu item's shortcut, and a key posted with `hey` does not reach window shortcuts, so the missing shortcut is shown by the source only and a real keystroke was not tried); `version -n` on the binary prints 1.0.2 alpha (the About window was not opened); Build and Run of a copy of HelloHaiku worked. The earlier runs of that day (the six changes on their branches and the merged tree, the scheme selector and editor) are in the README's Status table.
- Steps 9 to 12, done on 2026-11-03, 21:00 to 21:05 EST, on the same machine:
  - Step 9: a fresh `git clone --branch v1.0.2-alpha` on the box (HEAD `c3d16a3`, clean before and after) and `tools/make-package`, which exited 0 after a release build with 0 warnings and produced `haikucode-1.0.2~alpha-1-x86_64.hpkg` (2,776,067 bytes, sha256 `f5b2ac8b255f214458ea2b92aa9f8c2dabb7a70a4106d9d533009c41a15daa8c`). `package list` shows version `1.0.2~alpha-1`, the licences `MIT` and `Markedly Commercial Licence`, vendor Druware, `provides` `haikucode = 1.0.2~alpha` and `app:haikucode`, and `requires` `haiku`, `cmd:make`, `cmd:gcc`, `cmd:g++` and `cmd:ar`. Its files are `apps/HaikuCode`, the Deskbar link, `data/licenses/Markedly Commercial Licence`, and under `documentation/packages/haikucode` `CHANGELOG.md`, `COPYING-markedly`, `LICENSE`, `LICENSE-markedly`, `LICENSE-md4c.md`, `user-guide.md` and 16 screenshots.
  - Step 10: no haikucode package was installed beforehand. `pkgman install -y` put the application at `/boot/system/apps/HaikuCode` (`version -n` prints 1.0.2 alpha), the Deskbar link, the documentation directory and the licence file. The installed application, started by its path with a copy of HelloHaiku, showed About reading "HaikuCode 1.0.2 alpha" (read as text; there is no screenshot of it, because both captures came back as the whole desktop and were deleted unseen), opened the installed guide read-only from Help, built and ran HelloHaiku, and opened the scheme editor from Edit Scheme..., where Cancel left the project file unchanged. `pkgman uninstall -y haikucode` removed all four paths. Not tried with the package: a Deskbar launch, a double-click in Tracker, a physical mouse or keyboard, Debug from the installed application and the German catalog.
  - Step 11: the GitHub pre-release https://github.com/Druware/HaikuCode/releases/tag/v1.0.2-alpha of the private repository, with the package attached. GitHub does not allow a tilde in an asset name, so it is stored as `haikucode-1.0.2.alpha-1-x86_64.hpkg`; GitHub's digest of it equals the sha256 above, and a `.sha256` file is attached too.
  - Step 12: the recipe's `CHECKSUM_SHA256` is `3400d0673a8daa81ee5eeedb4cc001d81a2c04164ccea223c9ea71fbde05d983`, the sha256 of the archive at the recipe's `SOURCE_URI` (`/archive/refs/tags/v1.0.2-alpha.tar.gz`, 2,531,400 bytes, one top directory `HaikuCode-1.0.2-alpha`, whose `git get-tar-commit-id` is `c3d16a3`). It was committed on its own after the tag (`2293237`), because the tagged 1.0.2-alpha recipe still carried the checksum of 1.0.1-alpha. GitHub does not promise that a generated archive keeps its checksum.
- Not done, as for 1.0.1-alpha: the HaikuPorts pull request (the distribution decision of 2026-11-03 sets that route aside while the repository is private) and a run of the recipe in haikuporter.

## Where 1.0.1-alpha stands

As of the release that follows the documentation commit of 2026-11-02:

- Verified on Haiku on 2026-11-02 (R1/beta6 hrev60299, x86_64, gcc 13.3.0), step 5 of the release: the debug build and the release build at `-O3` with zero warnings, `make test` (285 tests) and the IDE's own `CoreTests` target, the English and German catalogs, the features added since the first drop (reload of changed files, the Markdown layouts, File > Import, Help, the Source Control and Tests changes), and the package: `tools/make-package` built `haikucode-1.0.1~alpha-1-x86_64.hpkg`, `pkgman install` put it in `/boot/system/apps/HaikuCode`, the Deskbar menu and `documentation/packages/haikucode`, HelloHaiku built and ran from the installed application, Help opened the installed guide, About showed 1.0.1 alpha, and `pkgman uninstall` removed all three. What that session could not cover (it needs a physical pointer or a system setting) is listed in the "Not verified on Haiku" row of the Status table in `README.md`.
- Done: the version number in `VERSION`, the rdef and the changelog, with the tests that keep them equal; `tools/bump-version`; the localisation (English and German) with its sync test; the packaging files (`tools/make-package`, `packaging/PackageInfo.in`, the recipe); the user guide with its ten figures; the `Version 1.0.1-alpha` commit and the tag `v1.0.1-alpha`, pushed with the commit.
- The package was rebuilt on Haiku from the tagged commit, so that it holds the current guide and figures, smoke-tested as in step 10, and attached with its sha256 to the GitHub release of the private repository `Druware/HaikuCode`. Only people who have been given access to the repository can see that release.
- The recipe's `CHECKSUM_SHA256` was filled in after the tag, in a commit of its own, because the checksum is that of the tag's source archive and so cannot be part of the tagged commit.
- Not done: the HaikuPorts pull request. It is set aside: a HaikuPorts build is a build from source under the tree's licences, the route that the decision of 2026-11-03 (below) sets aside for now, and the repository is private. The recipe has not been run in haikuporter either, and its lines marked `unverified` are still untried.

Decision (2026-11-03): commercial for now. A binary built from this tree combines HaikuCode's MIT code with Markedly's GPLv3-or-commercial code, and the binaries Druware distributes include the Markedly code under its commercial option (`docs/licensing.md`). For the package this means: `packaging/PackageInfo.in` names the licences `MIT` and `Markedly Commercial Licence`, and `tools/make-package` installs the statement file `packaging/Markedly-Commercial-Licence.txt` at `data/licenses/Markedly Commercial Licence`, because `package create` refuses a licence name that is neither a system licence nor a file at that place in the package (checked on Haiku on 2026-11-03 with a probe package). The package still carries `LICENSE`, `COPYING-markedly`, `LICENSE-markedly` and `LICENSE-md4c.md` under `documentation/packages/haikucode`, and the About sentence says that the binaries Druware distributes include the Markedly code under the commercial licence. A GitHub release attaching the `.hpkg` is still a distribution of the binary: it stays inside the private repository until the terms of the commercial licence are published. The 1.0.1-alpha package predates the decision (its metadata names `MIT` and `GNU GPL v3` and its About box shows the older sentence); the next release carries the new metadata and text. On Haiku on 2026-11-03, in a scratch copy of the new tree with the debug build as the product, `tools/make-package --no-build` ran to completion, `package create` accepted the names, and `package list` showed the attributes `license: MIT` and `license: Markedly Commercial Licence` and the file `data/licenses/Markedly Commercial Licence`; that package was discarded, not installed, and the release build was not rerun. The next release is the first full package with the new metadata.

## Files

| Path | Role |
|---|---|
| `VERSION` | The version, one line |
| `src/core/Version.{h,cpp}` | Grammar, spellings, rdef and changelog checks |
| `tests/VersionTest.{h,cpp}` | The grammar, the spellings, the real rdef and the registry test that compares `VERSION`, the rdef, the changelog and the recipe name |
| `tools/bump-version` | Moves the tree to a new version |
| `tools/make-package` | Release build and `.hpkg` on Haiku |
| `packaging/PackageInfo.in` | `.PackageInfo` template for `tools/make-package` |
| `packaging/Markedly-Commercial-Licence.txt` | Statement installed in the package at `data/licenses/Markedly Commercial Licence` |
| `packaging/haikucode-<package version>.recipe` | The HaikuPorts recipe |
| `locales/*.catkeys`, `tests/CatkeysTest.{h,cpp}` | The catalogs and the test that keeps them in step with the sources |
| `CHANGELOG.md` | One section per version, newest first |
