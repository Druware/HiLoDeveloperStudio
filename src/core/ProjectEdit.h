/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_EDIT_H
#define PROJECT_EDIT_H


#include <string>
#include <vector>

#include "Project.h"


namespace HiLo {


// In-memory edits of a Project; callers save the project afterwards.
// Group paths are lists of group names starting below the root group; an
// empty path is the root group.


enum class FileRole {
	Source,
	Header,
	Resource,
	Other
};


// The role of a file by its extension: .c, .cpp, .cc and .cxx Source;
// .h, .hpp and .hh Header; .rdef Resource; anything else Other.
FileRole		FileRoleForPath(const std::string& relativePath);

// Whether a project file of the MIME type opens in the editor: text types,
// a few textual application types, and an unknown type or
// application/octet-stream, which is what files without a known extension,
// such as Makefile or LICENSE, get. Other files, such as images or an
// application's documents, open in their preferred application. The type
// is compared without regard to case.
bool			OpensInEditor(const std::string& mimeType);

// Strips "<project.directory>/" from absolutePath. Fails for paths outside
// the project directory and for the directory itself.
bool			RelativeProjectPath(const Project& project,
					const std::string& absolutePath,
					std::string& relativePath);

// Adds the file to the target list for its role (none for Other or an empty
// targetName) and to the group. Adding a file again is a no-op success.
bool			AddFile(Project& project, const std::string& relativePath,
					const std::string& targetName,
					const std::vector<std::string>& groupPath,
					std::string& error);

// Removes the file from every target list and every group; false when it
// was in none of them.
bool			RemoveFile(Project& project,
					const std::string& relativePath);

// Adds an empty group called name at the end of the parent group. Fails
// for an empty name, an unknown parent and a name the parent already
// has.
bool			AddGroup(Project& project,
					const std::vector<std::string>& parentGroupPath,
					const std::string& name, std::string& error);

// Removes an empty group; the root group cannot be removed.
bool			RemoveGroup(Project& project,
					const std::vector<std::string>& groupPath,
					std::string& error);

// Adds the file to or removes it from the target's list for its role.
bool			SetTargetMembership(Project& project,
					const std::string& relativePath,
					const std::string& targetName, bool member,
					std::string& error);

// Replaces the target's dependencies with names, duplicates dropped, and
// updates project.formatVersion. Fails, project unchanged, for an unknown
// target, and with DependencyError()'s message for a name that is not a
// target, the target itself or a cycle.
bool			SetDependencies(Project& project,
					const std::string& targetName,
					const std::vector<std::string>& names,
					std::string& error);

// The names of the targets that list the file as a source, header or
// resource, in target order.
std::vector<std::string> TargetsContaining(const Project& project,
					const std::string& relativePath);

// The targets a new file should join, judged by its neighbours: those that
// list a source, header or resource in the file's directory, in target
// order; when none does, the same for the parent directory, and so on up
// to the project directory. When no target lists a file on that way, the
// only target of a project that has one, else none: a new file in an
// unknown place joins no target rather than a wrong one. A file whose role
// is Other joins none. The file itself does not count as a neighbour.
std::vector<std::string> TargetsForNewFile(const Project& project,
					const std::string& relativePath);

// The group a new file should go to: the first group, depth first, that
// holds a file of its directory; when none does, the same for the parent
// directory, and so on; the root group (an empty path) when none holds one.
std::vector<std::string> GroupForNewFile(const Project& project,
					const std::string& relativePath);

// Every file of the root group tree, project-relative, depth first in group
// order: a group's own files before those of its subgroups.
std::vector<std::string> AllFiles(const Project& project);


struct BuildSettingInfo {
	const char*		name;
	const char*		description;
	const char*		defaultValue;
};


// The settings MakefileGenerator understands, in the order the project
// file writes them.
const std::vector<BuildSettingInfo>& KnownBuildSettings();


} // namespace HiLo


#endif // PROJECT_EDIT_H
