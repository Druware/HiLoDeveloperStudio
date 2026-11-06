/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "RecentPaths.h"

#include <algorithm>
#include <map>


namespace HiLo {


static const char* const kLabelSeparator = " \xE2\x80\x93 ";


// The file name and the directory of a path; the directory of "/x" is "/",
// a path without a slash has none.
static void
SplitPath(const std::string& path, std::string& directory, std::string& name)
{
	const size_t slash = path.rfind('/');
	if (slash == std::string::npos) {
		directory.clear();
		name = path;
		return;
	}
	directory = slash == 0 ? std::string("/") : path.substr(0, slash);
	name = path.substr(slash + 1);
}


std::vector<std::string>
AddRecentPath(const std::vector<std::string>& paths, const std::string& path,
	size_t limit)
{
	std::vector<std::string> added;
	added.reserve(paths.size() + 1);
	added.push_back(path);
	added.insert(added.end(), paths.begin(), paths.end());
	return TidyRecentPaths(added, limit);
}


std::vector<std::string>
TidyRecentPaths(const std::vector<std::string>& paths, size_t limit)
{
	std::vector<std::string> tidy;
	for (const std::string& path : paths) {
		if (tidy.size() >= limit)
			break;
		if (path.empty()
			|| std::find(tidy.begin(), tidy.end(), path) != tidy.end()) {
			continue;
		}
		tidy.push_back(path);
	}
	return tidy;
}


std::vector<std::string>
ExistingRecentPaths(const std::vector<std::string>& paths,
	const RecentPathExists& exists)
{
	std::vector<std::string> existing;
	for (const std::string& path : paths) {
		if (exists(path))
			existing.push_back(path);
	}
	return existing;
}


std::vector<std::string>
RecentPathLabels(const std::vector<std::string>& paths)
{
	std::vector<std::string> directories(paths.size());
	std::vector<std::string> names(paths.size());
	std::map<std::string, int> nameCounts;
	for (size_t i = 0; i < paths.size(); i++) {
		SplitPath(paths[i], directories[i], names[i]);
		nameCounts[names[i]]++;
	}

	std::vector<std::string> labels;
	for (size_t i = 0; i < paths.size(); i++) {
		if (nameCounts[names[i]] > 1 && !directories[i].empty())
			labels.push_back(names[i] + kLabelSeparator + directories[i]);
		else
			labels.push_back(names[i]);
	}
	return labels;
}


} // namespace HiLo
