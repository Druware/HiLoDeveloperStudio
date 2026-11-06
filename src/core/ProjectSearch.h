/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_SEARCH_H
#define PROJECT_SEARCH_H


#include <cstdint>
#include <functional>
#include <string>
#include <vector>


namespace HiLo {


// Project-wide search for plain text or, with regex, for an ECMAScript
// regular expression (std::regex). For plain text without matchCase only
// ASCII letters are folded, like BString::IFindFirst, so that the results
// agree with the editor's Replace All; a regular expression without
// matchCase ignores case as std::regex::icase does. Matches do not overlap
// and stay within a line (a regular expression is matched against each
// line without its newline and a trailing '\r', and its empty matches are
// skipped); an empty query, one containing '\n' and an invalid regular
// expression find nothing.


struct SearchMatch {
	std::string		path;		// as given to the search (project-relative)
	int32_t			line;		// 1-based
	int32_t			column;		// 0-based byte offset within the line
	int32_t			length;		// bytes
	std::string		lineText;	// the line without its newline (and
								// without a trailing '\r')
};


// Returns true and the text of a file the caller has in memory (an open
// editor document), so that unsaved edits are searched; false lets the
// search read the file from disk.
typedef std::function<bool(const std::string& absolutePath,
	std::string& text)> TextProvider;


// A replacement in a text: length bytes at start become replacement.
struct SearchReplacement {
	size_t			start;
	size_t			length;
	std::string		replacement;
};


// Whether pattern is a valid regular expression; error says why not.
bool IsValidRegex(const std::string& pattern, std::string& error);

// The matches in text in position order, each with the given path.
std::vector<SearchMatch> SearchText(const std::string& text,
					const std::string& query, bool matchCase,
					const std::string& path, bool regex = false);

// One edit per match of query in text, in position order. With regex the
// replacement may name the match's groups as std::regex's ECMAScript
// format does ($&, $1 to $99, $$); otherwise it is taken as it is.
std::vector<SearchReplacement> ReplacementEdits(const std::string& text,
					const std::string& query,
					const std::string& replacement, bool matchCase,
					bool regex);

// The matches in directory + "/" + each relative path, in file order then
// position order, with the relative path. The provider, when set, is asked
// for each file first; otherwise the file is read from disk. Files that
// cannot be read are skipped.
std::vector<SearchMatch> SearchFiles(const std::string& directory,
					const std::vector<std::string>& relativePaths,
					const std::string& query, bool matchCase,
					const TextProvider& provider, bool regex = false);


} // namespace HiLo


#endif // PROJECT_SEARCH_H
