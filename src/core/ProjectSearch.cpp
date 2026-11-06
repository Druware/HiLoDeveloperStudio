/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectSearch.h"

#include <fstream>
#include <regex>
#include <sstream>


namespace HiLo {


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


static bool
MakeRegex(const std::string& pattern, bool matchCase, std::regex& regex,
	std::string* error)
{
	std::regex::flag_type flags = std::regex::ECMAScript;
	if (!matchCase)
		flags |= std::regex::icase;
	try {
		regex.assign(pattern, flags);
	} catch (const std::regex_error& exception) {
		if (error != nullptr)
			*error = exception.what();
		return false;
	}
	return true;
}


namespace {

struct LineMatch {
	int32_t			line;
	size_t			lineStart;
	size_t			lineEnd;
		// Without a trailing '\r'.
	size_t			start;
	size_t			length;
	std::string		replacement;
};

}


// The matches of query in text, line by line; each gets its replacement
// when one is given.
static std::vector<LineMatch>
FindLineMatches(const std::string& text, const std::string& query,
	bool matchCase, bool regex, const std::string* replacement)
{
	std::vector<LineMatch> matches;
	if (query.empty() || query.find('\n') != std::string::npos)
		return matches;

	std::regex expression;
	if (regex && !MakeRegex(query, matchCase, expression, nullptr))
		return matches;

	// No match spans a newline, so each line is searched on its own.
	int32_t line = 1;
	size_t lineStart = 0;
	try {
		while (lineStart <= text.size()) {
			size_t lineEnd = text.find('\n', lineStart);
			if (lineEnd == std::string::npos)
				lineEnd = text.size();
			size_t textEnd = lineEnd;
			if (textEnd > lineStart && text[textEnd - 1] == '\r')
				textEnd--;

			if (regex) {
				const std::sregex_iterator end;
				for (std::sregex_iterator next(text.begin() + lineStart,
						text.begin() + textEnd, expression);
						next != end; ++next) {
					const std::smatch& results = *next;
					if (results.length(0) == 0)
						continue;
					LineMatch match = { line, lineStart, textEnd,
						static_cast<size_t>(results[0].first - text.begin()),
						static_cast<size_t>(results.length(0)),
						std::string() };
					if (replacement != nullptr)
						match.replacement = results.format(*replacement);
					matches.push_back(match);
				}
			} else {
				size_t position = FindIn(text, lineStart, lineEnd, query,
					matchCase);
				while (position != std::string::npos) {
					matches.push_back({ line, lineStart, textEnd, position,
						query.size(), replacement != nullptr
							? *replacement : std::string() });
					position = FindIn(text, position + query.size(), lineEnd,
						query, matchCase);
				}
			}

			lineStart = lineEnd + 1;
			line++;
		}
	} catch (const std::regex_error&) {
		// Too complex for std::regex on this line: the matches before it.
	}
	return matches;
}


bool
IsValidRegex(const std::string& pattern, std::string& error)
{
	std::regex regex;
	return MakeRegex(pattern, true, regex, &error);
}


std::vector<SearchMatch>
SearchText(const std::string& text, const std::string& query,
	bool matchCase, const std::string& path, bool regex)
{
	std::vector<SearchMatch> matches;
	for (const LineMatch& match
			: FindLineMatches(text, query, matchCase, regex, nullptr)) {
		matches.push_back({ path, match.line,
			static_cast<int32_t>(match.start - match.lineStart),
			static_cast<int32_t>(match.length),
			text.substr(match.lineStart, match.lineEnd - match.lineStart) });
	}
	return matches;
}


std::vector<SearchReplacement>
ReplacementEdits(const std::string& text, const std::string& query,
	const std::string& replacement, bool matchCase, bool regex)
{
	std::vector<SearchReplacement> edits;
	for (const LineMatch& match
			: FindLineMatches(text, query, matchCase, regex, &replacement))
		edits.push_back({ match.start, match.length, match.replacement });
	return edits;
}


std::vector<SearchMatch>
SearchFiles(const std::string& directory,
	const std::vector<std::string>& relativePaths, const std::string& query,
	bool matchCase, const TextProvider& provider, bool regex)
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
			= SearchText(text, query, matchCase, relativePath, regex);
		matches.insert(matches.end(), fileMatches.begin(),
			fileMatches.end());
	}
	return matches;
}


} // namespace HiLo
