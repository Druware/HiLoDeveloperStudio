/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HelpPaths.h"

#include <algorithm>


namespace HiLo {


// Appends directory/relativePath, unless the directory is empty or the path
// is already listed.
static void
AddPath(std::vector<std::string>& paths, const std::string& directory,
	const char* relativePath)
{
	if (directory.empty())
		return;

	std::string path = directory;
	if (path.back() != '/')
		path += '/';
	path += relativePath;
	if (std::find(paths.begin(), paths.end(), path) == paths.end())
		paths.push_back(path);
}


std::vector<std::string>
HelpSearchPaths(const std::string& systemDocumentationDirectory,
	const std::string& userNonPackagedDocumentationDirectory,
	const std::string& executableDirectory)
{
	std::vector<std::string> paths;
	AddPath(paths, systemDocumentationDirectory,
		"packages/hilo/user-guide.md");
	AddPath(paths, userNonPackagedDocumentationDirectory,
		"hilo/user-guide.md");
	AddPath(paths, executableDirectory, "../docs/user-guide.md");
	AddPath(paths, executableDirectory, "../../docs/user-guide.md");
	AddPath(paths, executableDirectory, "docs/user-guide.md");
	return paths;
}


} // namespace HiLo
