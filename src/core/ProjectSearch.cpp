/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectSearch.h"

#include <fstream>
#include <sstream>


namespace HaikuCode {


static char
FoldAscii(char c)
{
	return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}


// The first match of query in text[start, end), or std::string::npos.
static size_t
FindIn(const std::string& text, size_t start, size_t end,
	const std::string& query, bool matchCase)
{
	const size_t length = query.size();
	for (size_t position = start; position + length <= end; position++) {
		size_t i = 0;
		while (i < length && (matchCase
				? text[position + i] == query[i]
				: FoldAscii(text[position + i]) == FoldAscii(query[i]))) {
			i++;
		}
		if (i == length)
			return position;
	}
	return std::string::npos;
}


std::vector<SearchMatch>
SearchText(const std::string& text, const std::string& query,
	bool matchCase, const std::string& path)
{
	std::vector<SearchMatch> matches;
	if (query.empty() || query.find('\n') != std::string::npos)
		return matches;

	// No match spans a newline, so each line is searched on its own.
	int32_t line = 1;
	size_t lineStart = 0;
	while (lineStart <= text.size()) {
		size_t lineEnd = text.find('\n', lineStart);
		if (lineEnd == std::string::npos)
			lineEnd = text.size();

		size_t position = FindIn(text, lineStart, lineEnd, query, matchCase);
		if (position != std::string::npos) {
			size_t textEnd = lineEnd;
			if (textEnd > lineStart && text[textEnd - 1] == '\r')
				textEnd--;
			const std::string lineText
				= text.substr(lineStart, textEnd - lineStart);
			while (position != std::string::npos) {
				matches.push_back({ path, line,
					static_cast<int32_t>(position - lineStart),
					static_cast<int32_t>(query.size()), lineText });
				position = FindIn(text, position + query.size(), lineEnd,
					query, matchCase);
			}
		}

		lineStart = lineEnd + 1;
		line++;
	}
	return matches;
}


std::vector<SearchMatch>
SearchFiles(const std::string& directory,
	const std::vector<std::string>& relativePaths, const std::string& query,
	bool matchCase, const TextProvider& provider)
{
	std::vector<SearchMatch> matches;
	for (const std::string& relativePath : relativePaths) {
		const std::string absolutePath = directory + "/" + relativePath;
		std::string text;
		if (!provider || !provider(absolutePath, text)) {
			std::ifstream file(absolutePath, std::ios::binary);
			if (!file)
				continue;
			std::ostringstream stream;
			stream << file.rdbuf();
			text = stream.str();
		}

		const std::vector<SearchMatch> fileMatches
			= SearchText(text, query, matchCase, relativePath);
		matches.insert(matches.end(), fileMatches.begin(),
			fileMatches.end());
	}
	return matches;
}


} // namespace HaikuCode
