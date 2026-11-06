/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef RECENT_PATHS_H
#define RECENT_PATHS_H


#include <functional>
#include <string>
#include <vector>


namespace HiLo {


// The list behind File > Open Recent: absolute paths of projects and files,
// most recent first, each path once (compared as strings), at most
// kMaxRecentPaths of them.
static const size_t kMaxRecentPaths = 10;

typedef std::function<bool(const std::string& path)> RecentPathExists;


// The list with path first and its earlier occurrence removed, capped at
// limit; an empty path leaves the list as TidyRecentPaths() returns it.
std::vector<std::string> AddRecentPath(const std::vector<std::string>& paths,
	const std::string& path, size_t limit = kMaxRecentPaths);

// The list without empty paths and later duplicates, capped at limit, as
// for a list read from a settings file.
std::vector<std::string> TidyRecentPaths(
	const std::vector<std::string>& paths, size_t limit = kMaxRecentPaths);

// The list without the paths whose file is gone, in the same order: they
// are dropped from the list, not only hidden, so they do not take up
// places.
std::vector<std::string> ExistingRecentPaths(
	const std::vector<std::string>& paths, const RecentPathExists& exists);

// One menu label per path: the file name, followed by " \xE2\x80\x93 " and
// the directory when another path in the list has the same file name.
std::vector<std::string> RecentPathLabels(
	const std::vector<std::string>& paths);


} // namespace HiLo


#endif // RECENT_PATHS_H
