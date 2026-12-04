/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GitStatus.h"

#include <cctype>
#include <cstdio>


namespace HiLo {


static bool
IsOctalDigit(char c)
{
	return c >= '0' && c <= '7';
}


// Splits fieldCount space-separated fields off the line; the rest of the
// line, which may contain spaces, is the path. Fails when a field or the
// path is missing.
static bool
SplitFields(const std::string& line, size_t fieldCount,
	std::vector<std::string>& fields, std::string& rest)
{
	fields.clear();
	size_t start = 0;
	for (size_t i = 0; i < fieldCount; i++) {
		size_t space = line.find(' ', start);
		if (space == std::string::npos || space == start)
			return false;
		fields.push_back(line.substr(start, space - start));
		start = space + 1;
	}
	rest = line.substr(start);
	return !rest.empty();
}


static ChangeKind
KindForStatus(char x, char y)
{
	if (y == 'D' || x == 'D')
		return ChangeKind::Deleted;
	if (x == 'R')
		return ChangeKind::Renamed;
	if (x == 'C')
		return ChangeKind::Copied;
	if (x == 'A')
		return ChangeKind::Added;
	if (x == 'T' || y == 'T')
		return ChangeKind::TypeChanged;
	return ChangeKind::Modified;
}


// "branch.head main" and friends; unknown headers are ignored.
static bool
ParseHeader(const std::string& header, RepositoryStatus& status,
	bool& sawAheadBehind)
{
	size_t space = header.find(' ');
	if (space == std::string::npos)
		return true;

	std::string key = header.substr(0, space);
	std::string value = header.substr(space + 1);
	if (key == "branch.head")
		status.branch = value;
	else if (key == "branch.upstream")
		status.upstream = value;
	else if (key == "branch.ab") {
		sawAheadBehind = true;
		return std::sscanf(value.c_str(), "+%d -%d", &status.ahead,
			&status.behind) == 2;
	}
	return true;
}


static bool
ParseEntry(const std::string& line, ChangedFile& file)
{
	file = ChangedFile();
	char type = line[0];
	if (type == '?' || type == '!') {
		if (line.size() < 3 || line[1] != ' ')
			return false;
		file.path = UnquoteGitPath(line.substr(2));
		file.indexStatus = type;
		file.workTreeStatus = type;
		file.kind = type == '?' ? ChangeKind::Untracked : ChangeKind::Ignored;
		return true;
	}

	size_t fieldCount;
	switch (type) {
		case '1':
			fieldCount = 8;
			break;
		case '2':
			fieldCount = 9;
			break;
		case 'u':
			fieldCount = 10;
			break;
		default:
			return false;
	}

	std::vector<std::string> fields;
	std::string rest;
	if (!SplitFields(line, fieldCount, fields, rest) || fields[0].size() != 1
		|| fields[1].size() != 2) {
		return false;
	}

	file.indexStatus = fields[1][0];
	file.workTreeStatus = fields[1][1];
	if (type == '2') {
		size_t tab = rest.find('\t');
		if (tab == std::string::npos || tab == 0 || tab + 1 == rest.size())
			return false;
		file.path = UnquoteGitPath(rest.substr(0, tab));
		file.originalPath = UnquoteGitPath(rest.substr(tab + 1));
	} else
		file.path = UnquoteGitPath(rest);

	file.kind = type == 'u' ? ChangeKind::Unmerged
		: KindForStatus(file.indexStatus, file.workTreeStatus);
	return true;
}


std::string
UnquoteGitPath(const std::string& path)
{
	if (path.size() < 2 || path.front() != '"' || path.back() != '"')
		return path;

	// The text between the quotes.
	const size_t end = path.size() - 1;
	std::string result;
	for (size_t i = 1; i < end; i++) {
		char c = path[i];
		if (c != '\\' || i + 1 == end) {
			result += c;
			continue;
		}

		c = path[++i];
		if (IsOctalDigit(c)) {
			int value = 0;
			for (int digits = 0; digits < 3 && i < end
					&& IsOctalDigit(path[i]); digits++, i++) {
				value = value * 8 + (path[i] - '0');
			}
			i--;
			result += static_cast<char>(value);
			continue;
		}

		switch (c) {
			case 'a':
				result += '\a';
				break;
			case 'b':
				result += '\b';
				break;
			case 'f':
				result += '\f';
				break;
			case 'n':
				result += '\n';
				break;
			case 'r':
				result += '\r';
				break;
			case 't':
				result += '\t';
				break;
			case 'v':
				result += '\v';
				break;
			default:
				// \\ and \"
				result += c;
				break;
		}
	}
	return result;
}


bool
ParseGitStatus(const std::string& output, RepositoryStatus& status)
{
	status = RepositoryStatus();

	bool sawAheadBehind = false;
	size_t start = 0;
	while (start < output.size()) {
		size_t newline = output.find('\n', start);
		if (newline == std::string::npos)
			newline = output.size();
		std::string line = output.substr(start, newline - start);
		start = newline + 1;

		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty())
			continue;

		if (line[0] == '#') {
			if (line.size() > 2 && line[1] == ' '
				&& !ParseHeader(line.substr(2), status, sawAheadBehind)) {
				return false;
			}
			continue;
		}

		ChangedFile file;
		if (!ParseEntry(line, file))
			return false;
		status.files.push_back(file);
	}
	status.upstreamGone = !status.upstream.empty() && !sawAheadBehind;
	return true;
}


char
ChangeBadge(ChangeKind kind)
{
	switch (kind) {
		case ChangeKind::Modified:
			return 'M';
		case ChangeKind::Added:
			return 'A';
		case ChangeKind::Deleted:
			return 'D';
		case ChangeKind::Renamed:
			return 'R';
		case ChangeKind::Copied:
			return 'C';
		case ChangeKind::TypeChanged:
			return 'T';
		case ChangeKind::Untracked:
			return '?';
		case ChangeKind::Ignored:
			return '!';
		case ChangeKind::Unmerged:
			break;
	}
	return 'U';
}


Command
GitRootCommand(const std::string& directory)
{
	return Command{directory, {"git", "rev-parse", "--show-toplevel"}};
}


Command
GitStatusCommand(const std::string& directory)
{
	return Command{directory, {"git", "-c", "core.quotepath=off", "status",
		"--porcelain=v2", "--branch", "--untracked-files=normal"}};
}


Command
GitAddCommand(const std::string& root, const std::vector<std::string>& paths)
{
	Command command{root, {"git", "add", "-A", "--"}};
	command.arguments.insert(command.arguments.end(), paths.begin(),
		paths.end());
	return command;
}


Command
GitCommitCommand(const std::string& root, const std::string& message,
	const std::vector<std::string>& paths)
{
	Command command{root, {"git", "commit", "-m", message, "--"}};
	command.arguments.insert(command.arguments.end(), paths.begin(),
		paths.end());
	return command;
}


Command
GitPullCommand(const std::string& root)
{
	Command command{root, {"git", "pull", "--no-edit"}};
	command.environment.push_back({"GIT_TERMINAL_PROMPT", "0"});
	return command;
}


Command
GitPushCommand(const std::string& root)
{
	Command command{root, {"git", "push"}};
	command.environment.push_back({"GIT_TERMINAL_PROMPT", "0"});
	return command;
}


Command
GitRemoteUrlCommand(const std::string& root)
{
	return Command{root, {"git", "ls-remote", "--get-url"}};
}


bool
IsSshRemoteUrl(const std::string& url)
{
	std::string text = url;
	while (!text.empty() && (text.back() == '\n' || text.back() == '\r'
			|| text.back() == ' ' || text.back() == '\t')) {
		text.pop_back();
	}

	if (text.compare(0, 6, "ssh://") == 0
		|| text.compare(0, 10, "git+ssh://") == 0
		|| text.compare(0, 10, "ssh+git://") == 0) {
		return true;
	}
	if (text.find("://") != std::string::npos)
		return false;

	// scp-like: a colon that comes before any slash; otherwise a path.
	const size_t colon = text.find(':');
	const size_t slash = text.find('/');
	if (colon == std::string::npos || colon == 0)
		return false;
	return slash == std::string::npos || colon < slash;
}


std::string
GitHubPullRequestUrl(const std::string& remoteUrl,
	const std::string& branch)
{
	if (branch.empty() || branch == "(detached)")
		return "";

	std::string rest = remoteUrl;
	while (!rest.empty() && (rest.back() == '\n' || rest.back() == '\r'
			|| rest.back() == ' ' || rest.back() == '\t')) {
		rest.pop_back();
	}

	// [user@]host[:port]/path after a scheme, [user@]host:path without.
	const size_t scheme = rest.find("://");
	const bool scpLike = scheme == std::string::npos;
	if (!scpLike)
		rest.erase(0, scheme + 3);
	size_t separator = rest.find_first_of(scpLike ? ":" : "/");
	if (separator == std::string::npos)
		return "";
	const size_t at = rest.find('@');
	if (at != std::string::npos && at < separator) {
		rest.erase(0, at + 1);
		separator -= at + 1;
	}
	std::string host = rest.substr(0, separator);
	if (!scpLike)
		host = host.substr(0, host.find(':'));
	if (host != "github.com")
		return "";

	std::string path = rest.substr(separator + 1);
	while (!path.empty() && path.back() == '/')
		path.pop_back();
	if (path.size() > 4 && path.compare(path.size() - 4, 4, ".git") == 0)
		path.resize(path.size() - 4);
	const size_t slash = path.find('/');
	if (slash == std::string::npos || slash == 0
			|| slash == path.size() - 1
			|| path.find('/', slash + 1) != std::string::npos) {
		return "";
	}

	std::string encoded;
	for (unsigned char c : branch) {
		if (isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~'
				|| c == '/') {
			encoded += (char)c;
		} else {
			static const char* const kHex = "0123456789ABCDEF";
			encoded += '%';
			encoded += kHex[c >> 4];
			encoded += kHex[c & 15];
		}
	}
	return "https://github.com/" + path + "/pull/new/" + encoded;
}


std::string
GitAskPassScript()
{
	return std::string("#!/bin/sh\n")
		+ "case \"$1\" in\n"
		+ "*[Yy]es/[Nn]o*) echo no ;;\n"
		+ "*) printf '%s\\n' \"$" + kGitPasswordVariable + "\" ;;\n"
		+ "esac\n";
}


void
AddGitPassword(Command& command, const std::string& askPassPath,
	const std::string& password)
{
	command.environment.push_back({"SSH_ASKPASS", askPassPath});
	command.environment.push_back({"SSH_ASKPASS_REQUIRE", "force"});
	command.environment.push_back({kGitPasswordVariable, password});
}


bool
GitAuthenticationFailed(const std::vector<std::string>& lines)
{
	static const char* const kMarkers[] = {
		"Permission denied", "incorrect passphrase",
		"Authentication failed"
	};
	for (const std::string& line : lines) {
		for (const char* marker : kMarkers) {
			if (line.find(marker) != std::string::npos)
				return true;
		}
	}
	return false;
}


Command
GitBranchesCommand(const std::string& root)
{
	return Command{root, {"git", "for-each-ref", "--format=%(refname:short)",
		"refs/heads"}};
}


Command
GitSwitchCommand(const std::string& root, const std::string& branch)
{
	return Command{root, {"git", "switch", branch}};
}


Command
GitStashCommand(const std::string& root)
{
	return Command{root, {"git", "stash", "push", "--include-untracked"}};
}


Command
GitStashPopCommand(const std::string& root)
{
	return Command{root, {"git", "stash", "pop"}};
}


Command
GitRemoveCommand(const std::string& root,
	const std::vector<std::string>& paths)
{
	Command command{root, {"git", "rm", "-r", "-f", "--"}};
	command.arguments.insert(command.arguments.end(), paths.begin(),
		paths.end());
	return command;
}


Command
GitCleanCommand(const std::string& root,
	const std::vector<std::string>& paths)
{
	Command command{root, {"git", "clean", "-f", "-d", "-x", "--"}};
	command.arguments.insert(command.arguments.end(), paths.begin(),
		paths.end());
	return command;
}


std::string
GitIgnorePattern(const std::string& path)
{
	std::string pattern = "/";
	for (char c : path) {
		if (c == '*' || c == '?' || c == '[' || c == '\\')
			pattern += '\\';
		pattern += c;
	}
	// git drops trailing spaces unless they are escaped.
	size_t spaces = 0;
	while (spaces < pattern.size()
		&& pattern[pattern.size() - 1 - spaces] == ' ') {
		spaces++;
	}
	if (spaces > 0) {
		pattern.erase(pattern.size() - spaces);
		for (size_t i = 0; i < spaces; i++)
			pattern += "\\ ";
	}
	return pattern;
}


std::string
AddGitIgnorePattern(const std::string& text, const std::string& pattern)
{
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		size_t lineEnd = end;
		if (lineEnd > start && text[lineEnd - 1] == '\r')
			lineEnd--;
		if (text.compare(start, lineEnd - start, pattern) == 0)
			return text;
		start = end + 1;
	}

	std::string result = text;
	if (!result.empty() && result.back() != '\n')
		result += '\n';
	return result + pattern + "\n";
}


} // namespace HiLo
