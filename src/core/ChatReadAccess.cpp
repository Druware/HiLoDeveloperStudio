/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatReadAccess.h"

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <vector>

#include "ProjectEdit.h"


namespace HiLo {


// The components of an absolute path without the empty and "." ones; ".."
// is kept.
static std::vector<std::string>
PathComponents(const std::string& path)
{
	std::vector<std::string> components;
	size_t start = 0;
	while (start < path.size()) {
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		const std::string component = path.substr(start, end - start);
		if (!component.empty() && component != ".")
			components.push_back(component);
		start = end + 1;
	}
	return components;
}


// "/" followed by the first count components, joined by slashes.
static std::string
JoinedPath(const std::vector<std::string>& components, size_t count)
{
	std::string path;
	for (size_t i = 0; i < count; i++)
		path += "/" + components[i];
	return path.empty() ? "/" : path;
}


// The path with the component added, or with its last component taken
// away for "..".
static void
AppendComponent(std::string& path, const std::string& component)
{
	if (component == "..") {
		const size_t slash = path.rfind('/');
		path = slash == 0 || slash == std::string::npos ? "/"
			: path.substr(0, slash);
		return;
	}
	if (path != "/")
		path += "/";
	path += component;
}


std::string
NormalizeAbsolutePath(const std::string& absolutePath)
{
	if (absolutePath.empty() || absolutePath[0] != '/')
		return std::string();

	std::string path = "/";
	for (const std::string& component : PathComponents(absolutePath))
		AppendComponent(path, component);
	return path;
}


bool
ResolvePhysicalPath(const std::string& absolutePath, std::string& physical,
	std::string& error)
{
	if (absolutePath.empty() || absolutePath[0] != '/') {
		error = "not an absolute path";
		return false;
	}

	// ".." stays until the part before it is resolved: after a symbolic
	// link to a directory, it leads to the parent of the link's target.
	const std::vector<std::string> components = PathComponents(absolutePath);
	size_t existing = components.size();
	std::string resolvedPath;
	while (true) {
		const std::string prefix = JoinedPath(components, existing);
		char* resolved = realpath(prefix.c_str(), nullptr);
		if (resolved != nullptr) {
			resolvedPath = resolved;
			free(resolved);
			break;
		}

		const int code = errno;
		if ((code != ENOENT && code != ENOTDIR) || existing == 0) {
			error = strerror(code);
			return false;
		}
		// The last component would be taken as a name that does not
		// exist. An entry that is there although its path does not
		// resolve is a symbolic link whose target does not exist, which
		// a read would follow.
		struct stat info;
		if (lstat(prefix.c_str(), &info) == 0) {
			error = "it is a symbolic link whose target does not exist";
			return false;
		}
		existing--;
	}

	bool backtracked = false;
	for (size_t i = existing; i < components.size(); i++) {
		backtracked = backtracked || components[i] == "..";
		AppendComponent(resolvedPath, components[i]);
	}
	// A ".." after a name that does not exist went back into the part that
	// does, which may hold symbolic links: the result, now without "..",
	// is resolved once more.
	if (backtracked)
		return ResolvePhysicalPath(resolvedPath, physical, error);

	physical = resolvedPath;
	return true;
}


bool
IsPathWithin(const std::string& path, const std::string& directory)
{
	if (directory.empty() || path.empty() || path[0] != '/')
		return false;
	if (directory == "/")
		return true;
	if (path.compare(0, directory.size(), directory) != 0)
		return false;
	return path.size() == directory.size() || path[directory.size()] == '/';
}


void
ChatReadGrants::Grant(const std::string& physicalPath)
{
	fPaths.insert(physicalPath);
}


bool
ChatReadGrants::Covers(const std::string& physicalPath) const
{
	return fPaths.find(physicalPath) != fPaths.end();
}


void
ChatReadGrants::Clear()
{
	fPaths.clear();
}


size_t
ChatReadGrants::Count() const
{
	return fPaths.size();
}


static bool
IsUsableReadPath(const Project& project, const std::string& requested)
{
	if (requested.empty() || requested.size() >= PATH_MAX)
		return false;
	if (requested[0] != '/' && project.directory.empty())
		return false;
	for (char character : requested) {
		if ((unsigned char)character < 0x20 || character == 0x7f
			|| character == '\\') {
			return false;
		}
	}
	return true;
}


ReadCheck
CheckReadPath(const Project& project, ChatMode mode,
	const ChatReadGrants& grants, const std::string& requested,
	const PathResolver& resolve)
{
	ReadCheck check;
	const std::string quoted = "\"" + requested + "\"";
	if (!IsUsableReadPath(project, requested)) {
		check.error = quoted + " cannot be read: give a path inside the "
			"project directory, or an absolute path or one with \"..\" "
			"components that names a file; it must not be empty or contain "
			"control characters or backslashes.";
		return check;
	}

	const std::string absolute = requested[0] == '/' ? requested
		: project.directory + "/" + requested;
	std::string physical;
	std::string error;
	if (!resolve(absolute, physical, error)) {
		check.error = quoted + " could not be resolved: " + error;
		return check;
	}

	check.decision = ReadDecision::Read;
	check.path = physical;
	if (!project.directory.empty()) {
		std::string root;
		if (!resolve(project.directory, root, error)) {
			check.decision = ReadDecision::Refuse;
			check.path.clear();
			check.error = "The project directory could not be resolved: "
				+ error;
			return check;
		}
		if (IsPathWithin(physical, root)) {
			check.basis = ReadBasis::Project;
			return check;
		}

		// The listed files are the user's own; an absolute entry is not
		// one of them, as IsAllowedToolPath() refuses it too.
		for (const std::string& file : AllFiles(project)) {
			if (file.empty() || file[0] == '/')
				continue;
			std::string listed;
			if (resolve(project.directory + "/" + file, listed, error)
				&& listed == physical) {
				check.basis = ReadBasis::Listed;
				return check;
			}
		}
	}

	// A granted file says so in every mode, Auto too.
	if (grants.Covers(physical)) {
		check.basis = ReadBasis::Granted;
		return check;
	}
	if (!ChatModeAsksToReadOutside(mode)) {
		check.basis = ReadBasis::Auto;
		return check;
	}
	check.decision = ReadDecision::Ask;
	return check;
}


} // namespace HiLo
