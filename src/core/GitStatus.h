/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GIT_STATUS_H
#define GIT_STATUS_H


#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HiLo {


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

// {root, {"git", "pull", "--no-edit"}} and {root, {"git", "push"}}, both
// with GIT_TERMINAL_PROMPT=0, so that git fails instead of waiting for
// credentials nobody can type.
Command			GitPullCommand(const std::string& root);
Command			GitPushCommand(const std::string& root);

// {root, {"git", "ls-remote", "--get-url"}}: prints the URL of the remote
// that pull and push use (the current branch's, else origin's), or "origin"
// when there is no remote.
Command			GitRemoteUrlCommand(const std::string& root);

// Whether a remote URL is reached over SSH: "ssh://...", "git+ssh://..."
// or the scp-like "[user@]host:path". Trailing white space is ignored.
bool			IsSshRemoteUrl(const std::string& url);

// The page on which GitHub starts a pull request for the branch,
// "https://github.com/<owner>/<repo>/pull/new/<branch>", from the URL of a
// remote on github.com (scp-like, ssh://, https:// or git://; a ".git"
// suffix and trailing white space are ignored). Empty for any other host,
// a URL that is not owner/repo, or no branch ("" or "(detached)").
std::string		GitHubPullRequestUrl(const std::string& remoteUrl,
					const std::string& branch);

// The name of the environment variable that carries the password to the
// script of GitAskPassScript().
const char* const kGitPasswordVariable = "HILO_GIT_PASSWORD";

// The text of an executable shell script for SSH_ASKPASS: it prints the
// password in kGitPasswordVariable, except for a yes/no question (an
// unknown host key), which it answers with "no".
std::string		GitAskPassScript();

// Makes command answer the password prompts of ssh (a login password or
// the passphrase of a key) with password, by setting SSH_ASKPASS to
// askPassPath, SSH_ASKPASS_REQUIRE to "force" (so that ssh uses it even
// with a terminal) and kGitPasswordVariable.
void			AddGitPassword(Command& command,
					const std::string& askPassPath,
					const std::string& password);

// Whether the lines that a failed git command printed say that ssh or git
// refused the credentials, so that the password was wrong.
bool			GitAuthenticationFailed(const std::vector<std::string>& lines);

// {root, {"git", "for-each-ref", "--format=%(refname:short)",
// "refs/heads"}}: the local branches, one name per line.
Command			GitBranchesCommand(const std::string& root);

// {root, {"git", "switch", branch}}; a branch name cannot begin with '-'.
Command			GitSwitchCommand(const std::string& root,
					const std::string& branch);

// {root, {"git", "stash", "push", "--include-untracked"}}
Command			GitStashCommand(const std::string& root);

// {root, {"git", "stash", "pop"}}
Command			GitStashPopCommand(const std::string& root);

// {root, {"git", "rm", "-r", "-f", "--", paths...}}: deletes tracked files
// from the index and the work tree.
Command			GitRemoveCommand(const std::string& root,
					const std::vector<std::string>& paths);

// {root, {"git", "clean", "-f", "-d", "-x", "--", paths...}}: deletes
// untracked and ignored files and directories.
Command			GitCleanCommand(const std::string& root,
					const std::vector<std::string>& paths);

// The .gitignore line that matches exactly the root-relative path (an
// untracked directory ends in '/'): anchored with a leading '/', with
// git's wildcard characters escaped.
std::string		GitIgnorePattern(const std::string& path);

// The text of a .gitignore with the pattern added as its last line, or
// the text unchanged when a line already is the pattern.
std::string		AddGitIgnorePattern(const std::string& text,
					const std::string& pattern);


} // namespace HiLo


#endif // GIT_STATUS_H
