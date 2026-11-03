# Releasing HaikuCode

How a HaikuCode version is numbered, what has to agree before it is released, and the steps from a finished tree to a package. The steps are written down as the tools and tests in this tree support them. Where a step has not been run yet, the section "Where 1.0.1-alpha stands" says so.

## The version number

`VERSION` at the repository root is the single source: one line in the form `MAJOR.MIDDLE.MINOR[-VARIETY[.INTERNAL]]`. MAJOR, MIDDLE, MINOR and INTERNAL are decimal numbers without leading zeros (at most 9 digits). VARIETY is one of `development`, `alpha`, `beta`, `gamma` and `golden-master`; no suffix means a final release, and an absent INTERNAL is 0. Examples: `1.0.1-alpha`, `1.0.1-beta.2`, `1.0.1`. `src/core/Version` parses the grammar and writes the other spellings:

| Spelling | Example for `1.0.1-alpha` | Where it is used |
|---|---|---|
| Version text | `1.0.1-alpha` | `VERSION`, the changelog heading, the git tag (`v1.0.1-alpha`) |
| Display version | `1.0.1 alpha` | About HaikuCode, the tag message |
| Package version (`PackageVersion()`) | `1.0.1~alpha` | the recipe's file name, `.PackageInfo`, the `.hpkg` file name; a pre-release is written after `~` so that it sorts before the final version |
| Rdef block | `major 1, middle 0, minor 1, variety B_APPV_ALPHA, internal 0` | `resource app_version` in `resources/HaikuCode.rdef` |

Three places must agree with `VERSION`, and the core tests fail when they do not: `resources/HaikuCode.rdef` (`VersionTest/FilesAgree` compares the `app_version` block), `CHANGELOG.md` (it needs a `## <version>` heading, optionally followed by ` - <date>` or ` (<text>)`; also `VersionTest/FilesAgree`) and the file name of the recipe in `packaging/` (`VersionTest/RecipeNameAgrees`). About HaikuCode does not hold the number anywhere else: it reads it from the `app_version` resource of the executable, so the box always shows what the binary was built with.

`tools/bump-version <version>` moves everything at once. It checks the version against the grammar and everything it is going to change first, then rewrites `VERSION`, rewrites the five version fields of the `app_version` block (nothing else in the rdef changes), adds a `## <version> - <today>` section with empty Added and Changed headings to `CHANGELOG.md` before the first existing section (unless the version has one already) and renames `packaging/haikucode-*.recipe` to the new package version. It never runs git. It prints what it did and the commit, tag and push commands to run next. A test runs it on a scratch copy of the tree.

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
12. Put the checksum of the tag's source archive into the recipe's `CHECKSUM_SHA256` (the recipe's placeholder is `<fill in at release>`, which haikuporter rejects), and when the repository is public and the licence of a distributed binary is decided (`docs/licensing.md`), open the HaikuPorts pull request with the recipe.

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

`packaging/haikucode-1.0.1~alpha.recipe` is the HaikuPorts recipe. It builds the same way (release build, then `bindcatalogs`) from the archive of the git tag and installs the same files. The tag is spelled as `VERSION` (`v1.0.1-alpha`) and the port version as the package version (`1.0.1~alpha`); the recipe maps one to the other. `x86_gcc2` is excluded because the code is C++17. The recipe has not been run in haikuporter, and every line that follows memory or other recipes instead of a trial says `unverified`. The package metadata names both licences, `MIT` and `GNU GPL v3`, and the package says nowhere that the binary is MIT.

## Where 1.0.1-alpha stands

As of 2026-11-02:

- Done: the version number in `VERSION`, the rdef and the changelog, with the tests that keep them equal; `tools/bump-version`; the localisation (English and German) with its sync test; the packaging files (`tools/make-package`, `packaging/PackageInfo.in`, the recipe); the user guide; the host tests and the syntax check on the Mac.
- Being verified on Haiku now: the package build with `tools/make-package`. Until that session reports, the package and the steps after it are untried.
- Not done: the `Version 1.0.1-alpha` commit, the tag `v1.0.1-alpha`, the push of the tag, the smoke test of an installed package, the GitHub release and the recipe's checksum. The repository (`Druware/HaikuCode` on GitHub) is private and no tag exists, so the recipe's `SOURCE_URI` cannot be fetched by haikuporter yet.

Open decision: the licence of a distributed binary. A binary built from this tree combines HaikuCode's MIT code with Markedly's GPLv3-or-commercial code and cannot be distributed under the MIT terms alone (`docs/licensing.md`). Until that is settled, the package names both licences and carries `LICENSE`, `COPYING-markedly`, `LICENSE-markedly` and `LICENSE-md4c.md`, the HaikuPorts pull request is held back, and a GitHub release attaching the `.hpkg` is a distribution of that binary: decide the licensing before step 11, not after.

## Files

| Path | Role |
|---|---|
| `VERSION` | The version, one line |
| `src/core/Version.{h,cpp}` | Grammar, spellings, rdef and changelog checks |
| `tests/VersionTest.{h,cpp}` | The grammar, the spellings, the real rdef and the registry test that compares `VERSION`, the rdef, the changelog and the recipe name |
| `tools/bump-version` | Moves the tree to a new version |
| `tools/make-package` | Release build and `.hpkg` on Haiku |
| `packaging/PackageInfo.in` | `.PackageInfo` template for `tools/make-package` |
| `packaging/haikucode-<package version>.recipe` | The HaikuPorts recipe |
| `locales/*.catkeys`, `tests/CatkeysTest.{h,cpp}` | The catalogs and the test that keeps them in step with the sources |
| `CHANGELOG.md` | One section per version, newest first |
