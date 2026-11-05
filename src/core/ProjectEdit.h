/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_EDIT_H
#define PROJECT_EDIT_H


#include <string>
#include <vector>

#include "Project.h"


namespace HaikuCode {


// In-memory edits of a Project; callers save the project afterwards.
// Group paths are lists of group names starting below the root group; an
// empty path is the root group.


enum class FileRole {
	Source,
	Header,
	Resource,
	Other
};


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

std::vector<std::string> TargetsContaining(const Project& project,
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


} // namespace HaikuCode


#endif // PROJECT_EDIT_H
