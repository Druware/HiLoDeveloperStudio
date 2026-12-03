Plan: replace the built-in syntax highlight engine with an LSP-based one

What exists today

   • SyntaxHighlighter (src/core): portable, line-based regex-ish scanner for C, C++, Rdef, Markdown, JSON. Returns contiguous Token {offset, length, kind} ranges; Highlight() for the whole text and an incremental Update() driven by per-line states.
   • SourceTextView (src/ui): owns one SyntaxHighlighter fHighlighter per tab; applies tokens as BTextView style runs (_ApplyTokens), re-highlights synchronously from InsertText/DeleteText, defers while the input method composes.
   • SymbolScanner depends on the highlighter's tokens (blanks code/comments before word-splitting; Markdown headings come straight from Heading tokens).
   • SyntaxTheme maps TokenKind → palette colours.
   • Reusable infrastructure already in the core: Json (RFC 8259 reader with byte offsets + writer), ProcessRunner (pipes, WriteLine, SIGINT/SIGKILL escalation), the chat's mock-server test pattern.

Scope decision (user input needed)

   • Languages: recommend clangd for C/C++ in the first cut; Rdef, Markdown and JSON stay on the built-in scanner (no mature LSP servers for them, and the scanner is already decent there). The design must make the server catalog extensible (e.g. a JSON or Python server later).
   • clangd availability on Haiku is the main risk — the package lists gdb, ctags, git as optional; clangd would be optional too, with silent fallback to the built-in scanner plus a one-time pkgman hint in the console (same pattern as ctags).

Phase 1 — LSP client in the core

   Status (2026-12-03): implemented, see docs/roadmap.md (M9) and docs/architecture.md (LspFraming, LspClient, LspProtocol, LspSession, LanguageServerCatalog, CompilationDatabase). Decisions taken: ProcessRunner got a raw mode (separate stderr pipe, WaitData() over poll(), Write()) rather than a second process layer; LspClient writes through a queue on a writer thread so that a server busy writing its log can never deadlock a sender; compile_commands.json goes to <project>/build/, where clangd looks; the catalog already lists the servers of plan 02 (pylsp, pyright, typescript-language-server, sourcekit-lsp), dormant until installed. clangd verified on Haiku the same day: llvm17_clang provides clangd 17.0.6, which negotiates UTF-8 positions; LspSessionTest/WithClangd runs it when installed.

New portable modules (no Haiku headers, like everything else in src/core):

   • LspFraming / LspClient: JSON-RPC 2.0 over the server's stdio with Content-Length framing. ProcessRunner is not directly usable (it merges stderr into stdout and calls back per line, which breaks framing); either add a raw-byte read mode to ProcessRunner or give LspClient its own fork/exec + pipes reusing its signal/kill helpers.
      ◦ Request/response correlation by id, notifications, per-request callbacks; all parsing through the existing Json.
   • LspSession: lifecycle — initialize/initialized, textDocument/didOpen/didChange/didSave/didClose, shutdown/exit; reads capabilities (token types & modifiers, didChange sync mode, semanticTokensFull|Delta, diagnostics).
   • LanguageServerCatalog: per-SourceLanguage entry (command line, root URI, extra initializationOptions); detection on PATH; one server process per project root, shared by all open tabs of that language.
   • Compile flags: clangd needs a compilation database. Generate compile_commands.json (or compile_flags.txt) from the Project/BuildPlanner model (include dirs, defines, C standard per target) into the project directory, refreshed on project edits — the IDE already computes all of this for the Makefile generator.
   • Tests: framing and correlation on fixed byte fixtures (chat-fixture style); a tools/mock-lsp-server.py answering initialize, semanticTokens and publishDiagnostics for the host suite; an integration test that runs clangd only when it is installed (the DebuggerIntegrationTest/WithGdb skip pattern).

Phase 2 — token mapping and editor integration

   Status (2026-12-03): implemented (docs/roadmap.md, M9). Changed from the plan: no provider interface — the built-in scanner always runs and the server's tokens are laid over its runs (OverlayTokens), which keeps the editor responsive without a switch; variable is left to the built-in colours (colouring every variable was noisy), and Function, Member and Parameter are the new kinds; stale batches are dropped by comparing the document version and the text sent with the editor's text; a LanguageServerPool runs one session per server for the project directory.

   • SemanticTokensDecoder: LSP data array (delta encoding) + the server's tokenTypes/tokenModifiers → a span list in the existing Token shape. Extend TokenKind (or add a small SemanticTokenKind) with the stable LSP subset (function, class, type, namespace, variable, parameter, property, enum, interface, macro, string, keyword, comment, number) and map each to a SyntaxTheme colour in both palettes.
   • Keep both engines alive during transition: introduce a thin provider interface in SourceTextView — BuiltInHighlighter (today's code, unchanged) and LspHighlightProvider. Selection rule: if the file's language has a live LSP session, use it; otherwise built-in.
   • Flow:
      ◦ Open → didOpen with the editor's text → full semanticTokens request → apply on the app thread.
      ◦ Type → built-in Update() applies immediately (keeps the editor responsive), plus a debounced (BMessageRunner, ~200 ms) didChange; when the server's response lands it replaces the built-in runs. Every token batch carries a document revision; stale batches are dropped (this also covers reload and the input-method deferral already in SourceTextView).
   • SyntaxHighlighter and its ~30 tests stay as the fallback and are not deleted.

Phase 3 — diagnostics (the big win)

   Status (2026-12-03): implemented. Diagnostics are Issues navigator rows of their own (IssueItem::IsFromLanguageServer()) and editor badges; builds clear only their own rows; a reload is sent as a load, a save as didSave. Verified on Haiku with a test program around the real DocumentView and clangd 17.0.6, then checked by the author in the running IDE (2026-12-03).

   Milestone 5 (2026-12-03): done; docs/architecture.md, docs/roadmap.md (M9), CHANGELOG.md, README.md and the user guide (clangd in the Install table, "The text", "The Issues navigator") updated.

   • publishDiagnostics → the existing annotation pipeline: DocumentView::SetAnnotations / gutter badges / Issues navigator, tagged by source so build diagnostics and LSP diagnostics coexist (per-open-file, merged with DiagnosticParser's build output).
   • didSave and external reload (CheckDiskChange) must resync the server's copy of the document.

Phase 4 (later, optional)

   Status (2026-12-03): implemented, see docs/roadmap.md (M9): Jump to Definition (with the Symbols index as fallback), Edit > Complete as a menu at the caret, the server's hover in the Inspector's Quick Reference, and Settings > Language Servers for the command per language. Left out: documentSymbol (the jump bar and SymbolScanner keep the highlighter's tokens), the per-file built-in override; the other languages were already in the catalog.

   • Hover, go-to definition, completion, documentSymbol (which would also let the jump bar and SymbolScanner stop depending on the highlighter's tokens).
   • More languages; a setting to pick/customize the server command per language; per-file "use built-in highlighter" override.

Milestones / definition of done

# │ Done when                                                                                                                                                                                      
──┼────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
1 │ LspClient + LspSession + catalog in src/core, all green against the mock server on macOS and Haiku                                                                                             
2 │ Opening a .cpp with clangd installed shows semantic colours that differ from the scanner (e.g. a function call coloured by use, not keywords); without clangd the editor looks exactly as today
3 │ Typing stays smooth (built-in first), server colours settle within ~300 ms; no stale colouring after undo, reload or language switch; make test green on both platforms, zero warnings         
4 │ LSP diagnostics show in the gutter and Issues navigator alongside build diagnostics                                                                                                            
5 │ docs/architecture.md + docs/roadmap.md (new M9 entry) + CHANGELOG.md updated; user guide documents the optional dependency                                                                     

Risks

   • clangd on Haiku — must be verified early (HaikuPorts clang/llvm provides it, needs a check on the R1/beta6 box). If it doesn't work, the whole feature stays dormant behind the fallback; Phase 1 is still worth having.
   • ProcessRunner's line-based I/O — don't force LSP through it; extend it carefully rather than forking a second process layer.
   • Large files: full semanticTokens responses are big; prefer semanticTokensFullDelta when offered, and a size cap beyond which the built-in scanner is kept (consistent with the existing 2 MB/16 MB caps).
   • Multi-tab: the server is per project root, but didOpen/didClose must track each DocumentView's open state and unsaved text independently.

Say the word and I'll start on Phase 1 (the LspClient core module plus the mock LSP server and its tests), or adjust the scope (e.g. which languages, or whether diagnostics belong in the first cut).
