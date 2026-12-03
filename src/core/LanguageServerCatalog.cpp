/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LanguageServerCatalog.h"

#include <sstream>

#include <sys/stat.h>
#include <unistd.h>


namespace HiLo {


static bool
IsExecutableFile(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode)
		&& access(path.c_str(), X_OK) == 0;
}


std::string
LspLanguageIdForPath(const std::string& path)
{
	size_t slash = path.rfind('/');
	size_t dot = path.rfind('.');
	if (dot == std::string::npos
		|| (slash != std::string::npos && dot < slash)) {
		return std::string();
	}

	std::string extension = path.substr(dot + 1);
	for (char& character : extension) {
		if (character >= 'A' && character <= 'Z')
			character += 'a' - 'A';
	}

	static const struct {
		const char*	extension;
		const char*	languageId;
	} kExtensions[] = {
		{ "c", "c" },
		{ "cpp", "cpp" },
		{ "cc", "cpp" },
		{ "cxx", "cpp" },
		{ "c++", "cpp" },
		{ "h", "cpp" },
		{ "hh", "cpp" },
		{ "hpp", "cpp" },
		{ "hxx", "cpp" },
		{ "js", "javascript" },
		{ "mjs", "javascript" },
		{ "cjs", "javascript" },
		{ "jsx", "javascriptreact" },
		{ "ts", "typescript" },
		{ "mts", "typescript" },
		{ "cts", "typescript" },
		{ "tsx", "typescriptreact" },
		{ "py", "python" },
		{ "swift", "swift" }
	};
	for (const auto& entry : kExtensions) {
		if (extension == entry.extension)
			return entry.languageId;
	}
	return std::string();
}


const std::vector<LanguageServer>&
KnownLanguageServers()
{
	static const std::vector<LanguageServer> kServers = {
		// No background index: it would index the whole project on every
		// start, which costs too much for what HiLo asks. The compiler of
		// compile_commands.json is asked for its system headers.
		{ "clangd", "clangd",
			{ "--background-index=false", "--log=error",
				"--query-driver=**/*gcc*,**/*g++*,**/*clang*" },
			{ "c", "cpp" },
			"clangd is not installed: pkgman install llvm17_clang" },
		{ "pylsp", "pylsp", {}, { "python" },
			"pylsp is not installed: pip install python-lsp-server" },
		{ "pyright", "pyright-langserver", { "--stdio" }, { "python" },
			"pyright is not installed: npm install -g pyright" },
		{ "typescript-language-server", "typescript-language-server",
			{ "--stdio" },
			{ "javascript", "javascriptreact", "typescript",
				"typescriptreact" },
			"typescript-language-server is not installed: npm install -g "
			"typescript-language-server typescript" },
		{ "sourcekit-lsp", "sourcekit-lsp", {}, { "swift" },
			"sourcekit-lsp is not installed: it comes with the Swift "
			"toolchain" }
	};
	return kServers;
}


std::string
FindProgramOnPath(const std::string& program,
	const std::string& pathVariable)
{
	if (program.empty())
		return std::string();
	if (program.find('/') != std::string::npos)
		return IsExecutableFile(program) ? program : std::string();

	size_t start = 0;
	while (start <= pathVariable.size()) {
		size_t end = pathVariable.find(':', start);
		if (end == std::string::npos)
			end = pathVariable.size();
		std::string directory = pathVariable.substr(start, end - start);
		std::string candidate = (directory.empty() ? "." : directory) + "/"
			+ program;
		if (IsExecutableFile(candidate))
			return candidate;
		start = end + 1;
	}
	return std::string();
}


const LanguageServer*
FindLanguageServer(const std::string& languageId,
	const std::string& pathVariable, std::string* executable)
{
	for (const LanguageServer& server : KnownLanguageServers()) {
		bool serves = false;
		for (const std::string& served : server.languageIds)
			serves = serves || served == languageId;
		if (!serves)
			continue;

		std::string found = FindProgramOnPath(server.program, pathVariable);
		if (found.empty())
			continue;
		if (executable != nullptr)
			*executable = found;
		return &server;
	}
	return nullptr;
}


std::string
LanguageServerHint(const std::string& languageId)
{
	for (const LanguageServer& server : KnownLanguageServers()) {
		for (const std::string& served : server.languageIds) {
			if (served == languageId)
				return server.hint;
		}
	}
	return std::string();
}


const std::vector<LanguageServerChoice>&
LanguageServerChoices()
{
	static const std::vector<LanguageServerChoice> kChoices = {
		{ "cpp", { "c", "cpp" } },
		{ "python", { "python" } },
		{ "javascript", { "javascript", "javascriptreact", "typescript",
			"typescriptreact" } },
		{ "swift", { "swift" } }
	};
	return kChoices;
}


static std::string
Trimmed(const std::string& text)
{
	const size_t start = text.find_first_not_of(" \t\r");
	if (start == std::string::npos)
		return std::string();
	return text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
}


std::map<std::string, std::string>
ParseLanguageServerCommands(const std::string& text)
{
	std::map<std::string, std::string> commands;
	std::istringstream lines(text);
	std::string line;
	while (std::getline(lines, line)) {
		const size_t equals = line.find('=');
		if (equals == std::string::npos)
			continue;
		const std::string key = Trimmed(line.substr(0, equals));
		const std::string command = Trimmed(line.substr(equals + 1));
		bool known = false;
		for (const LanguageServerChoice& choice : LanguageServerChoices())
			known = known || choice.key == key;
		if (known && !command.empty())
			commands[key] = command;
	}
	return commands;
}


std::string
LanguageServerCommandsText(const std::map<std::string, std::string>& commands)
{
	std::string text;
	for (const LanguageServerChoice& choice : LanguageServerChoices()) {
		std::map<std::string, std::string>::const_iterator found
			= commands.find(choice.key);
		if (found != commands.end() && !Trimmed(found->second).empty())
			text += choice.key + " = " + Trimmed(found->second) + "\n";
	}
	return text;
}


bool
ChosenLanguageServer(const std::string& commandLine,
	const std::vector<std::string>& languageIds, LanguageServer& server)
{
	std::istringstream words(commandLine);
	server = LanguageServer();
	if (!(words >> server.program))
		return false;
	std::string word;
	while (words >> word)
		server.arguments.push_back(word);
	server.name = server.program.substr(server.program.rfind('/') + 1);
	server.languageIds = languageIds;
	server.hint = server.program + " was not found; it is the server chosen "
		"in Settings > Language Servers";
	return true;
}


Command
LanguageServerCommand(const LanguageServer& server,
	const std::string& executable, const std::string& rootDirectory)
{
	Command command;
	command.workingDirectory = rootDirectory;
	command.arguments.push_back(executable);
	command.arguments.insert(command.arguments.end(),
		server.arguments.begin(), server.arguments.end());
	return command;
}


} // namespace HiLo
