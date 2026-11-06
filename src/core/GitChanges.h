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


} // namespace HiLo


#endif // GIT_CHANGES_H
