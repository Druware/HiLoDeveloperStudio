/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GIT_STATUS_H
#define GIT_STATUS_H


#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HaikuCode {


// git status parsing and commands. The status is read from
// "git status --porcelain=v2 --branch"; commands are argument vectors run
// without a shell.


enum class ChangeKind {
	Modified,
	Added,
	Deleted,
	Renamed,
	Copied,
	TypeChanged,
	Untracked,
	Ignored,
	Unmerged
};


struct ChangedFile {
	std::string		path;
		// Relative to the repository root; an untracked directory ends
		// in '/'.
	std::string		originalPath;
		// For renames and copies.
	char			indexStatus;
		// X, '.' when unchanged; '?' or '!' for untracked and ignored.
	char			workTreeStatus;
		// Y.
	ChangeKind		kind;
};


struct RepositoryStatus {
	std::string		branch;
		// branch.head as printed, e.g. "main" or "(detached)".
	std::string		upstream;
	int				ahead = 0;
	int				behind = 0;
	bool			upstreamGone = false;
		// An upstream without a branch.ab header: git leaves the counts
		// out when the upstream branch no longer exists.
	std::vector<ChangedFile> files;
		// In output order.
};


// Removes git's C-style quoting from a path when it is quoted.
std::string		UnquoteGitPath(const std::string& path);

// Parses porcelain v2 output; unknown headers are ignored. Returns false
// when an entry line cannot be parsed.
bool			ParseGitStatus(const std::string& output,
					RepositoryStatus& status);

// The badge letter shown in the navigator: M A D R C T ? ! U.
char			ChangeBadge(ChangeKind kind);

// {directory, {"git", "rev-parse", "--show-toplevel"}}
Command			GitRootCommand(const std::string& directory);

// {directory, {"git", "-c", "core.quotepath=off", "status",
// "--porcelain=v2", "--branch", "--untracked-files=normal"}}. git prints
// the paths relative to the directory it runs in, so the repository root
// gives root-relative paths.
Command			GitStatusCommand(const std::string& directory);

// {root, {"git", "add", "-A", "--", paths...}}
Command			GitAddCommand(const std::string& root,
					const std::vector<std::string>& paths);

// {root, {"git", "commit", "-m", message, "--", paths...}}
Command			GitCommitCommand(const std::string& root,
					const std::string& message,
					const std::vector<std::string>& paths);


} // namespace HaikuCode


#endif // GIT_STATUS_H
