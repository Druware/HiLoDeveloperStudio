# Migrating from HaikuCode to HiLo Developer Studio

HaikuCode is now called HiLo Developer Studio, HiLo for short. The last release under the old name was 1.0.4 alpha. The rename changes more than the name on the window: the application signature, the project file extension and type, the settings folder, the names under which API keys are kept in Haiku's key store, and the package. This note says what HiLo carries over on its own, what it leaves behind for you to remove when you are ready, and what you may have to change yourself. The reason for changing the signature, which the 1.0.1 alpha changelog said would stay fixed, is in the `CHANGELOG.md` entry "Renamed to HiLo Developer Studio": the product has a new name and is still an alpha.

Nothing in this note has been tried on a Haiku machine yet. It describes what the code is written to do; where a step uses a Haiku tool rather than HiLo, the tool's own usage text on your system is the authority.

## Old and new names

| What | HaikuCode (up to 1.0.4 alpha) | HiLo Developer Studio |
| --- | --- | --- |
| Application signature | `application/x-vnd.Druware-HaikuCode` | `application/x-vnd.Druware-HiLo` |
| Catalog signature | `x-vnd.Druware-HaikuCode` | `x-vnd.Druware-HiLo` |
| Project file extension | `.hcproj` | `.hiloproj` (`.hcproj` still opens) |
| Project file header | `# HaikuCode project file` | `# HiLo project file` (the old one is still accepted) |
| Project file MIME type | `text/x-vnd.Druware-HaikuCode-project` | `text/x-vnd.Druware-HiLo-project` |
| Settings folder | `~/config/settings/HaikuCode/` | `~/config/settings/HiLo/` |
| Saved chat conversations | `~/config/settings/HaikuCode/Conversations/` | `~/config/settings/HiLo/Conversations/` |
| Key store, secondary identifier | `HaikuCode` | `HiLo` |
| Key store, endpoint key identifier | `haikucode-chat-endpoint:<id>` | `hilo-chat-endpoint:<id>` |
| Package | `haikucode` | `hilo` |
| Application | `/boot/system/apps/HaikuCode` | `/boot/system/apps/HiLo` |
| Deskbar entry | HaikuCode | HiLo Developer Studio |
| Installed documentation | `/boot/system/documentation/packages/haikucode/` | `/boot/system/documentation/packages/hilo/` |
| GitHub repository | `Druware/HaikuCode` | unchanged for now, see the last section |

## What moves automatically

- Settings. When HiLo starts and `~/config/settings/HiLo/` does not exist but `~/config/settings/HaikuCode/` does, it copies the old folder to the new name, `Conversations/` included. Recent projects and files, the window frame, the last project and scheme, collapsed groups, breakpoints, the Markdown layout, the chat's model, mode and endpoints, and the saved conversations therefore carry over. This happens once: after the first start the two folders are independent, and HaikuCode, if you still run it, keeps writing to its own.
- API keys. HiLo looks up a key under the new names first (secondary identifier `HiLo`, and `hilo-chat-endpoint:<id>` for an OpenAI-compatible endpoint). When that finds nothing it tries the old names (`HaikuCode`, `haikucode-chat-endpoint:<id>`) and, if a key is there, saves it again under the new names. You do not have to type your keys again. Remove Key in View > Chat Settings removes the key under both the new and the old names, so a removed key does not come back from HaikuCode's entry. An `ANTHROPIC_API_KEY` or endpoint environment variable works as before.
- Key store access. Haiku grants keyring access per application, and HiLo has a new signature, so the first time it reads a key Haiku asks whether HiLo may use the keyring. Answer it once ("Allow always" if you do not want to be asked again); the grant HaikuCode had does not carry over.
- The project file type. HiLo installs `text/x-vnd.Druware-HiLo-project` in the MIME database when it starts, with both extensions (`hiloproj` and `hcproj`) and a sniffer rule for both headers, and with HiLo as the preferred application.

## Existing projects

Your `.hcproj` files still open in HiLo: File > Open..., File > Open Recent, drag and drop and the command line all accept them, and the old header line is read as before.

The first time you save such a project from HiLo (an edit in the project editor, the scheme editor, the Inspector, Add Files to Project and the like), HiLo writes `<name>.hiloproj` next to the `.hcproj`, with the new header, says so in the Console, and from then on works with the `.hiloproj`: the project's breakpoints, the last project and the recent projects follow it. If a `<name>.hiloproj` exists there already, HiLo asks before it replaces it (Cancel is the default, and then nothing is saved). The `.hcproj` is left exactly as it was; HiLo never deletes it. A project that is only opened and read is not written.

After that switch:

- Update whatever names the old file: build scripts, shell aliases, Tracker links, and your version control. In git, add the `.hiloproj` and remove the `.hcproj` in the same commit (`git add <name>.hiloproj` and `git rm <name>.hcproj`), so that the history shows the change and nobody else is left with two project files.
- Delete the `.hcproj` yourself once you are satisfied that the `.hiloproj` is right. If both stay, HiLo opens whichever one you choose, and the two can drift apart.

Anyone on your team still running HaikuCode cannot use a `.hiloproj` as a project: HaikuCode decides by the `.hcproj` extension whether a file is a project, so it opens a `.hiloproj` as a text document in a tab. Keep the `.hcproj` until everybody has moved, and remember that it no longer receives HiLo's changes.

## What stays behind

HiLo does not remove anything of HaikuCode's, so you can go back to the old version while you try the new one. When you no longer need them, these can be removed by hand.

- The old settings folder. Delete `~/config/settings/HaikuCode/` (it holds the `settings` file and `Conversations/`). Check first that `~/config/settings/HiLo/` has what you expect, for example that your saved conversations are listed in the Chat navigator.
- The old key store entries. They are in your default keyring, under the identifier `api.anthropic.com` with the secondary identifier `HaikuCode`, and one under `haikucode-chat-endpoint:<id>` for each OpenAI-compatible endpoint with a stored key. Haiku's `keystore` command-line tool lists and removes keys (`keystore list`, then `keystore remove` with the identifier and the secondary identifier; run `keystore` without arguments for its usage on your Haiku version). Remove them only after HiLo has read each key once, so that it has saved it under the new names.
- The old project file type `text/x-vnd.Druware-HaikuCode-project` in the MIME database, with its descriptions "HaikuCode project" and "HaikuCode project file", its extension, sniffer rule, icon and HaikuCode as preferred application. To remove it in FileTypes: open Preferences > FileTypes, open the "text" group in the list on the left, select the entry "HaikuCode project" (the type `text/x-vnd.Druware-HaikuCode-project`) and press Remove. From Terminal, `setmime -remove text/x-vnd.Druware-HaikuCode-project` should do the same.
- Files already typed with the old type. A `.hcproj` that Tracker or HaikuCode typed keeps `text/x-vnd.Druware-HaikuCode-project` in its `BEOS:TYPE` attribute after the type is removed, and Tracker then no longer knows which application opens it on a double-click. After removing the old type, run `mimeset -F <file or folder>` on your projects: the new type also claims the `hcproj` extension and the old header, so the files get the new type and open in HiLo.
- The old application signature `application/x-vnd.Druware-HaikuCode` also has an entry in the MIME database (the application type, with its supported file types). It is harmless; FileTypes' Application types window shows it, and `setmime -remove application/x-vnd.Druware-HaikuCode` removes it once HaikuCode is uninstalled.

## The package

The package is now `hilo` (the file `hilo-<version>-1-x86_64.hpkg`), and it declares that it replaces `haikucode` and conflicts with it, so installing it with `pkgman install` should remove an installed `haikucode` package in the same step, and the two are not meant to be active together. The application moves from `/boot/system/apps/HaikuCode` to `/boot/system/apps/HiLo` and the guide from `documentation/packages/haikucode/` to `documentation/packages/hilo/`.

If both end up installed anyway, or Haiku reports the conflict, for example because one of the two packages was copied into a `packages` folder by hand or the two are in different installation locations (`/boot/system/packages` and `~/config/packages`), remove the old one with `pkgman uninstall haikucode`, or delete its `.hpkg` from the `packages` folder you put it in. While both are active you have two applications with two signatures, two Deskbar entries and two project file types. Because the signatures differ, HaikuCode and HiLo can run at the same time; do not edit the same project in both at once.

A HiLo built from source is `objects/HiLo` (it was `objects/HaikuCode`), and the repository's own project file is `HiLo.hiloproj`.

## Deskbar, Tracker and scripts

- The Deskbar's Applications menu lists "HiLo Developer Studio" instead of "HaikuCode" once the old package is gone. The Deskbar's recent applications and Tracker's recent documents may still show HaikuCode entries until newer ones push them out; choosing one does nothing once HaikuCode is uninstalled.
- Tracker's Open With menu for a project file lists HiLo as the preferred application of the new type. A `.hcproj` still typed with the old type is handled as described under "What stays behind".
- Anything that addresses the application by name, signature or path needs the new one: `hey HiLo ...` or `hey application/x-vnd.Druware-HiLo ...` instead of `hey HaikuCode ...`, `/boot/system/apps/HiLo` instead of `/boot/system/apps/HaikuCode`, and `~/config/settings/HiLo/` in backup scripts.
- A translated catalog you installed yourself goes under `~/config/non-packaged/data/locale/catalogs/x-vnd.Druware-HiLo/` now; the old `x-vnd.Druware-HaikuCode/` folder is no longer read.

## The GitHub repository

The repository is still `Druware/HaikuCode` on GitHub, and the release pages, issue links and the source tarball of a tag (`HaikuCode-<tag>.tar.gz`) keep that name for now. The repository is to be renamed at the next release. GitHub redirects the old address after a rename, but update your clone's remote then (`git remote set-url origin <new address>`) rather than relying on the redirect.
