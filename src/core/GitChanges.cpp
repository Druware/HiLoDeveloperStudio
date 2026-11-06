/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GitChanges.h"


namespace HiLo {


// Returns the line starting at start, without its '\n' and a '\r' before
// it, and moves start past the newline (to the end when there is none).
static std::string
NextLine(const std::string& text, size_t& start)
{
	size_t newline = text.find('\n', start);
	std::string line;
	if (newline == std::string::npos) {
		line = text.substr(start);
		start = text.size();
	} else {
		line = text.substr(start, newline - start);
		start = newline + 1;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
	}
	return line;
}


Command
GitFileInfoCommand(const std::string& directory)
{
	return Command{directory,
		{"git", "rev-parse", "--show-toplevel", "--show-prefix"}};
}


bool
ParseGitFileInfo(const std::string& output, std::string& root,
	std::string& prefix)
{
	size_t start = 0;
	root = NextLine(output, start);
	prefix = start < output.size() ? NextLine(output, start) : std::string();
	return !root.empty();
}


Command
GitShowHeadCommand(const std::string& root, const std::string& path)
{
	return Command{root, {"git", "show", "HEAD:" + path}};
}


Command
GitLogCommand(const std::string& directory, const std::string& fileName)
{
	return Command{directory, {"git", "log", "--follow", "--date=short",
		"--format=%H%x1f%h%x1f%ad%x1f%an%x1f%s", "--", fileName}};
}


bool
ParseGitLogLine(const std::string& line, GitCommit& commit)
{
	std::string text = line;
	while (!text.empty() && (text.back() == '\r' || text.back() == '\n'))
		text.pop_back();

	std::string fields[5];
	size_t start = 0;
	for (int i = 0; i < 5; i++) {
		size_t separator = i < 4 ? text.find('\x1f', start)
			: std::string::npos;
		if (i < 4 && separator == std::string::npos)
			return false;
		fields[i] = text.substr(start, separator == std::string::npos
			? std::string::npos : separator - start);
		start = separator + 1;
	}
	if (fields[0].empty() || fields[1].empty())
		return false;

	commit.hash = fields[0];
	commit.shortHash = fields[1];
	commit.date = fields[2];
	commit.author = fields[3];
	commit.subject = fields[4];
	return true;
}


Command
GitShowCommitCommand(const std::string& directory, const std::string& hash)
{
	return Command{directory, {"git", "show", "--no-color", "--stat",
		"--format=fuller", hash}};
}


} // namespace HiLo
