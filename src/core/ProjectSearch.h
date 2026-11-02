/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_SEARCH_H
#define PROJECT_SEARCH_H


#include <cstdint>
#include <functional>
#include <string>
#include <vector>


namespace HaikuCode {


// Project-wide plain-text search, no regular expressions. Without
// matchCase only ASCII letters are folded, like BString::IFindFirst, so
// that the results agree with the editor's Replace All. Matches do not
// overlap, and an empty query or one containing '\n' finds nothing.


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


// The matches in text in position order, each with the given path.
std::vector<SearchMatch> SearchText(const std::string& text,
					const std::string& query, bool matchCase,
					const std::string& path);

// The matches in directory + "/" + each relative path, in file order then
// position order, with the relative path. The provider, when set, is asked
// for each file first; otherwise the file is read from disk. Files that
// cannot be read are skipped.
std::vector<SearchMatch> SearchFiles(const std::string& directory,
					const std::vector<std::string>& relativePaths,
					const std::string& query, bool matchCase,
					const TextProvider& provider);


} // namespace HaikuCode


#endif // PROJECT_SEARCH_H
