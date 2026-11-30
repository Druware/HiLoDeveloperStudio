/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectEdit.h"

#include <algorithm>
#include <cctype>

#include "ProjectFile.h"


namespace HiLo {


typedef std::vector<std::string> Target::* TargetList;


static std::string
JoinGroupPath(const std::vector<std::string>& groupPath)
{
	std::string text;
	for (const std::string& name : groupPath)
		text += (text.empty() ? "" : "/") + name;
	return text.empty() ? "(root)" : text;
}


// The target list for files of the given role, or nullptr for Other.
static TargetList
ListForRole(FileRole role)
{
	switch (role) {
		case FileRole::Source:
			return &Target::sources;
		case FileRole::Header:
			return &Target::headers;
		case FileRole::Resource:
			return &Target::resources;
		case FileRole::Other:
			break;
	}
	return nullptr;
}


static Target*
FindMutableTarget(Project& project, const std::string& name)
{
	for (Target& target : project.targets) {
		if (target.name == name)
			return &target;
	}
	return nullptr;
}


static Group*
FindChildGroup(Group& parent, const std::string& name)
{
	for (Group& group : parent.groups) {
		if (group.name == name)
			return &group;
	}
	return nullptr;
}


static Group*
FindGroup(Project& project, const std::vector<std::string>& groupPath)
{
	Group* group = &project.rootGroup;
	for (const std::string& name : groupPath) {
		group = FindChildGroup(*group, name);
		if (group == nullptr)
			return nullptr;
	}
	return group;
}


static bool
Contains(const std::vector<std::string>& list, const std::string& item)
{
	return std::find(list.begin(), list.end(), item) != list.end();
}


static void
AddUnique(std::vector<std::string>& list, const std::string& item)
{
	if (!Contains(list, item))
		list.push_back(item);
}


static bool
RemoveAll(std::vector<std::string>& list, const std::string& item)
{
	std::vector<std::string>::iterator end
		= std::remove(list.begin(), list.end(), item);
	bool removed = end != list.end();
	list.erase(end, list.end());
	return removed;
}


static bool
RemoveFromGroup(Group& group, const std::string& relativePath)
{
	bool removed = RemoveAll(group.files, relativePath);
	for (Group& child : group.groups)
		removed = RemoveFromGroup(child, relativePath) || removed;
	return removed;
}


static void
CollectFiles(const Group& group, std::vector<std::string>& files)
{
	files.insert(files.end(), group.files.begin(), group.files.end());
	for (const Group& child : group.groups)
		CollectFiles(child, files);
}


FileRole
FileRoleForPath(const std::string& relativePath)
{
	size_t slash = relativePath.rfind('/');
	std::string name = slash == std::string::npos
		? relativePath : relativePath.substr(slash + 1);
	size_t dot = name.rfind('.');
	if (dot == std::string::npos)
		return FileRole::Other;

	std::string extension = name.substr(dot);
	if (extension == ".c" || extension == ".cpp" || extension == ".cc"
		|| extension == ".cxx")
		return FileRole::Source;
	if (extension == ".h" || extension == ".hpp" || extension == ".hh")
		return FileRole::Header;
	if (extension == ".rdef")
		return FileRole::Resource;
	return FileRole::Other;
}


bool
OpensInEditor(const std::string& mimeType)
{
	std::string type;
	for (char c : mimeType)
		type += (char)std::tolower((unsigned char)c);

	if (type.empty() || type == "application/octet-stream"
		|| type.compare(0, 5, "text/") == 0) {
		return true;
	}

	static const char* const kTextualTypes[] = {
		"application/json",
		"application/javascript",
		"application/xml",
		"application/x-sh",
		"application/x-shellscript",
		"application/x-yaml"
	};
	for (const char* textual : kTextualTypes) {
		if (type == textual)
			return true;
	}
	return false;
}


bool
RelativeProjectPath(const Project& project, const std::string& absolutePath,
	std::string& relativePath)
{
	if (project.directory.empty())
		return false;

	std::string prefix = project.directory == "/"
		? "/" : project.directory + "/";
	if (absolutePath.compare(0, prefix.size(), prefix) != 0)
		return false;

	std::string rest = absolutePath.substr(prefix.size());
	while (!rest.empty() && rest.back() == '/')
		rest.pop_back();
	if (rest.empty() || rest == ".")
		return false;

	relativePath = rest;
	return true;
}


bool
AddFile(Project& project, const std::string& relativePath,
	const std::string& targetName, const std::vector<std::string>& groupPath,
	std::string& error)
{
	if (relativePath.empty()) {
		error = "the file path is empty";
		return false;
	}

	Target* target = nullptr;
	if (!targetName.empty()) {
		target = FindMutableTarget(project, targetName);
		if (target == nullptr) {
			error = "unknown target '" + targetName + "'";
			return false;
		}
	}

	Group* group = FindGroup(project, groupPath);
	if (group == nullptr) {
		error = "unknown group '" + JoinGroupPath(groupPath) + "'";
		return false;
	}

	AddUnique(group->files, relativePath);
	TargetList list = ListForRole(FileRoleForPath(relativePath));
	if (target != nullptr && list != nullptr)
		AddUnique(target->*list, relativePath);
	return true;
}


// The directory part of a project-relative path; empty for a file at the
// top of the project directory.
static std::string
DirectoryOf(const std::string& path)
{
	size_t slash = path.rfind('/');
	return slash == std::string::npos ? std::string() : path.substr(0, slash);
}


// Whether the target lists a file other than except in directory.
static bool
ListsFileIn(const Target& target, const std::string& directory,
	const std::string& except)
{
	for (TargetList list : { &Target::sources, &Target::headers,
			&Target::resources }) {
		for (const std::string& file : target.*list) {
			if (file != except && DirectoryOf(file) == directory)
				return true;
		}
	}
	return false;
}


std::vector<std::string>
TargetsForNewFile(const Project& project, const std::string& relativePath)
{
	std::vector<std::string> names;
	if (ListForRole(FileRoleForPath(relativePath)) == nullptr)
		return names;

	std::string directory = DirectoryOf(relativePath);
	for (;;) {
		for (const Target& target : project.targets) {
			if (ListsFileIn(target, directory, relativePath))
				names.push_back(target.name);
		}
		if (!names.empty() || directory.empty())
			break;
		directory = DirectoryOf(directory);
	}
	if (names.empty() && project.targets.size() == 1)
		names.push_back(project.targets.front().name);
	return names;
}


// Finds, depth first, a group under group that holds a file of directory;
// path is the path to it from group.
static bool
FindGroupHolding(const Group& group, const std::string& directory,
	std::vector<std::string>& path)
{
	for (const std::string& file : group.files) {
		if (DirectoryOf(file) == directory)
			return true;
	}
	for (const Group& child : group.groups) {
		path.push_back(child.name);
		if (FindGroupHolding(child, directory, path))
			return true;
		path.pop_back();
	}
	return false;
}


std::vector<std::string>
GroupForNewFile(const Project& project, const std::string& relativePath)
{
	std::string directory = DirectoryOf(relativePath);
	for (;;) {
		std::vector<std::string> path;
		if (FindGroupHolding(project.rootGroup, directory, path))
			return path;
		if (directory.empty())
			return std::vector<std::string>();
		directory = DirectoryOf(directory);
	}
}


bool
RemoveFile(Project& project, const std::string& relativePath)
{
	bool removed = false;
	for (Target& target : project.targets) {
		removed = RemoveAll(target.sources, relativePath) || removed;
		removed = RemoveAll(target.headers, relativePath) || removed;
		removed = RemoveAll(target.resources, relativePath) || removed;
	}
	return RemoveFromGroup(project.rootGroup, relativePath) || removed;
}


bool
AddGroup(Project& project, const std::vector<std::string>& parentGroupPath,
	const std::string& name, std::string& error)
{
	if (name.empty()) {
		error = "the group name is empty";
		return false;
	}

	Group* parent = FindGroup(project, parentGroupPath);
	if (parent == nullptr) {
		error = "unknown group '" + JoinGroupPath(parentGroupPath) + "'";
		return false;
	}
	if (FindChildGroup(*parent, name) != nullptr) {
		error = "a group named '" + name + "' already exists";
		return false;
	}

	Group group;
	group.name = name;
	parent->groups.push_back(group);
	return true;
}


bool
RemoveGroup(Project& project, const std::vector<std::string>& groupPath,
	std::string& error)
{
	if (groupPath.empty()) {
		error = "the root group cannot be removed";
		return false;
	}

	std::vector<std::string> parentPath(groupPath.begin(),
		groupPath.end() - 1);
	Group* parent = FindGroup(project, parentPath);
	Group* group = parent == nullptr
		? nullptr : FindChildGroup(*parent, groupPath.back());
	if (group == nullptr) {
		error = "unknown group '" + JoinGroupPath(groupPath) + "'";
		return false;
	}
	if (!group->files.empty() || !group->groups.empty()) {
		error = "the group '" + JoinGroupPath(groupPath) + "' is not empty";
		return false;
	}

	parent->groups.erase(parent->groups.begin()
		+ (group - parent->groups.data()));
	return true;
}


bool
SetTargetMembership(Project& project, const std::string& relativePath,
	const std::string& targetName, bool member, std::string& error)
{
	TargetList list = ListForRole(FileRoleForPath(relativePath));
	if (list == nullptr) {
		error = "'" + relativePath + "' is not a source, header or resource";
		return false;
	}

	Target* target = FindMutableTarget(project, targetName);
	if (target == nullptr) {
		error = "unknown target '" + targetName + "'";
		return false;
	}

	if (member)
		AddUnique(target->*list, relativePath);
	else
		RemoveAll(target->*list, relativePath);
	return true;
}


bool
SetDependencies(Project& project, const std::string& targetName,
	const std::vector<std::string>& names, std::string& error)
{
	Target* target = FindMutableTarget(project, targetName);
	if (target == nullptr) {
		error = "unknown target '" + targetName + "'";
		return false;
	}

	std::vector<std::string> previous = target->dependencies;
	target->dependencies.clear();
	for (const std::string& name : names)
		AddUnique(target->dependencies, name);

	error = DependencyError(project);
	if (!error.empty()) {
		target->dependencies = previous;
		return false;
	}
	project.formatVersion = RequiredFormatVersion(project);
	return true;
}


std::vector<std::string>
TargetsContaining(const Project& project, const std::string& relativePath)
{
	std::vector<std::string> names;
	for (const Target& target : project.targets) {
		if (Contains(target.sources, relativePath)
			|| Contains(target.headers, relativePath)
			|| Contains(target.resources, relativePath))
			names.push_back(target.name);
	}
	return names;
}


std::vector<std::string>
AllFiles(const Project& project)
{
	std::vector<std::string> files;
	CollectFiles(project.rootGroup, files);
	return files;
}


const std::vector<BuildSettingInfo>&
KnownBuildSettings()
{
	static const std::vector<BuildSettingInfo> sSettings = {
		{ "OPTIMIZE", "Optimization level, passed as -O<value>.", "0" },
		{ "DEBUG", "When not 0, adds -g for debugging information.", "0" },
		{ "DEFINES", "Preprocessor macros, each word passed as -D<word>.",
			"" },
		{ "CFLAGS", "Additional flags for the C compiler.", "" },
		{ "CXXFLAGS", "Additional flags for the C++ compiler.", "" },
		{ "LDFLAGS", "Additional flags for the linker.", "" },
		{ "LIBPATHS", "Library directories, each word passed as -L<word>, "
			"relative to the project directory unless absolute.", "" },
		{ "CC", "The C compiler.", "gcc" },
		{ "CXX", "The C++ compiler.", "g++" }
	};
	return sSettings;
}


} // namespace HiLo
