/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GIT_CHANGES_H
#define GIT_CHANGES_H


#include <string>

#include "BuildPlanner.h"


namespace HiLo {


// The git commands of the editor's Changes view, which diffs a file
// against its text in HEAD. Like those in GitStatus.h they are argument
// vectors run without a shell.


// {directory, {"git", "rev-parse", "--show-toplevel", "--show-prefix"}}.
// Run in the directory of the file: git prints the repository root and
// then the file's directory relative to it ("" at the root, else ending
// in '/'), so the root-relative path of the file is the prefix plus its
// name, without any string matching on paths.
Command			GitFileInfoCommand(const std::string& directory);

// Parses that output (the two lines; a '\r' before a newline is dropped
// and the lines are not trimmed otherwise). False when the root line is
// missing or empty; a missing second line is an empty prefix.
bool			ParseGitFileInfo(const std::string& output, std::string& root,
					std::string& prefix);

// {root, {"git", "show", "HEAD:" + path}}, path relative to the root. git
// exits with 128 when the path is not in HEAD (an untracked or newly added
// file) and when HEAD does not exist yet.
Command			GitShowHeadCommand(const std::string& root,
					const std::string& path);


// A commit of a file's history, as the Inspector's History tab lists it.
struct GitCommit {
	std::string		hash;
	std::string		shortHash;
	std::string		date;
		// YYYY-MM-DD, the author date.
	std::string		author;
	std::string		subject;
};

// {directory, {"git", "log", "--follow", "--date=short", "--format=...",
// "--", fileName}}, run in the file's directory: one line per commit that
// changed the file, across renames, newest first, the fields separated by
// the unit separator (0x1f). git exits with 128 outside a repository and
// prints nothing for a file that was never committed.
Command			GitLogCommand(const std::string& directory,
					const std::string& fileName);

// One line of that output; false for a line that is not a commit.
bool			ParseGitLogLine(const std::string& line, GitCommit& commit);

// {directory, {"git", "show", "--no-color", "--stat", "--format=fuller",
// hash}}: the commit's author, committer, dates, whole message and the
// files it changed.
Command			GitShowCommitCommand(const std::string& directory,
					const std::string& hash);


} // namespace HiLo


#endif // GIT_CHANGES_H
