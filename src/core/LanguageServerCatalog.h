/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LANGUAGE_SERVER_CATALOG_H
#define LANGUAGE_SERVER_CATALOG_H


#include <map>
#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HiLo {


// A language server HiLo knows how to start. All of them are optional:
// a language whose servers are not on the PATH keeps the built-in
// highlighter, and the IDE says once what to install (hint).
struct LanguageServer {
	std::string		name;
	// Looked up on the PATH.
	std::string		program;
	// After the program; the server speaks LSP on its stdin and stdout.
	std::vector<std::string> arguments;
	// The LSP language IDs it serves (LspLanguageIdForPath()).
	std::vector<std::string> languageIds;
	std::string		hint;
};


// The LSP language ID of a file by its extension, in any letter case: "c"
// for .c; "cpp" for .cpp, .cc, .cxx, .c++, .h, .hh, .hpp and .hxx (a .h is
// taken for C++, as SourceLanguageForPath() does); "javascript" for .js,
// .mjs and .cjs; "javascriptreact" for .jsx; "typescript" for .ts, .mts and
// .cts; "typescriptreact" for .tsx; "python" for .py; "swift" for .swift;
// empty for anything else.
std::string		LspLanguageIdForPath(const std::string& path);

// The servers in order of preference: clangd for C and C++; pylsp, then
// pyright, for Python; typescript-language-server for JavaScript and
// TypeScript; sourcekit-lsp for Swift.
const std::vector<LanguageServer>& KnownLanguageServers();

// The executable file program names on pathVariable, a list of
// directories separated by ':' in which an empty entry is the current
// directory, as a shell looks it up; a program with a '/' is taken as it
// is. Empty when there is none.
std::string		FindProgramOnPath(const std::string& program,
					const std::string& pathVariable);

// The first known server for the language whose program is on
// pathVariable, its executable in executable when that is not nullptr;
// nullptr when there is none.
const LanguageServer* FindLanguageServer(const std::string& languageId,
					const std::string& pathVariable,
					std::string* executable = nullptr);

// What to install for the language's first known server, or empty when
// HiLo knows no server for it.
std::string		LanguageServerHint(const std::string& languageId);

// The languages whose server can be chosen in the settings, each by a key
// with its LSP language IDs: "cpp" for C and C++, "python", "javascript"
// for JavaScript and TypeScript, and "swift".
struct LanguageServerChoice {
	std::string		key;
	std::vector<std::string> languageIds;
};
const std::vector<LanguageServerChoice>& LanguageServerChoices();

// The chosen commands by key, from one "key = command line" per line; lines
// without '=', unknown keys and empty commands are left out, the commands
// trimmed. LanguageServerCommandsText() writes them in that form, in the
// order of LanguageServerChoices().
std::map<std::string, std::string> ParseLanguageServerCommands(
					const std::string& text);
std::string		LanguageServerCommandsText(
					const std::map<std::string, std::string>& commands);

// The server a chosen command line starts for the languages: its words,
// split at white space (no quoting), are the program and its arguments; it
// is named after the program's file name. False for a line without words.
bool			ChosenLanguageServer(const std::string& commandLine,
					const std::vector<std::string>& languageIds,
					LanguageServer& server);

// The command that starts the server's executable in rootDirectory.
Command			LanguageServerCommand(const LanguageServer& server,
					const std::string& executable,
					const std::string& rootDirectory);


} // namespace HiLo


#endif // LANGUAGE_SERVER_CATALOG_H
