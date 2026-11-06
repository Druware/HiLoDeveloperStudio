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


} // namespace HiLo
