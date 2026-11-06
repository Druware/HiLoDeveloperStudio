/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_READ_ACCESS_H
#define CHAT_READ_ACCESS_H


#include <cstddef>
#include <functional>
#include <set>
#include <string>

#include "ChatMode.h"
#include "Project.h"


namespace HiLo {


// Whether read_file may read the file a call names. A path inside the
// project directory, and a file the project lists, are read in every mode;
// any other file is outside the project and is read in Auto mode, or when
// the user allowed it for the conversation (ChatReadGrants), and is asked
// about otherwise. Paths are compared as physical paths, with every
// symbolic link resolved, so that a link inside the project that points
// outside it is outside, and every spelling of a file is the same file.
// Nothing tells whether an outside file exists before the user allowed it.


// Resolves an absolute path to its physical absolute path; false with the
// reason in error when it cannot.
typedef std::function<bool(const std::string& absolutePath,
	std::string& physical, std::string& error)> PathResolver;


// The absolute path with empty and "." components dropped and each ".."
// taking away the component before it, lexically, as in "/a//b/./c/../d/"
// -> "/a/b/d"; ".." at the root stays at the root, and there is no
// trailing slash except for "/" itself. Empty for a path that is not
// absolute.
std::string		NormalizeAbsolutePath(const std::string& absolutePath);

// The default PathResolver: the physical path of an absolute path whose
// end need not exist. realpath(3) resolves the longest leading part that
// exists, and the components after it, which do not exist and so hold no
// symbolic links, are added as NormalizeAbsolutePath() would; when such a
// ".." component goes back into the part that exists, the result is
// resolved again. False with the system's error text for a path that is
// not absolute, a symbolic link loop, a symbolic link whose target does
// not exist, a directory that cannot be searched and every other error of
// realpath(3) but "no such file" and "not a directory".
bool			ResolvePhysicalPath(const std::string& absolutePath,
					std::string& physical, std::string& error);

// Whether path is directory or below it, compared by whole components, so
// that "/a/b" is not within "/a/bc"; everything is within "/". Both paths
// are absolute and normalized.
bool			IsPathWithin(const std::string& path,
					const std::string& directory);


// The files outside the project that the user allowed read_file to read
// for the rest of the conversation: exact physical paths, never a
// directory with what is below it.
class ChatReadGrants {
public:
			void				Grant(const std::string& physicalPath);
									// Allows the file for the rest of the
									// conversation.
			bool				Covers(const std::string& physicalPath) const;
									// Exact match only.
			void				Clear();
									// Drops every grant, as for a new
									// conversation.
			size_t				Count() const;
									// The number of files allowed.

private:
			std::set<std::string> fPaths;
};


enum class ReadDecision {
	Read,
	Ask,
		// The user is asked first.
	Refuse
};


// Why a path may be read.
enum class ReadBasis {
	Project,
		// It is the project directory or below it.
	Listed,
		// It is a file the project lists outside its directory.
	Granted,
		// The user allowed it.
	Auto
		// Auto mode reads it without asking.
};


struct ReadCheck {
	ReadDecision	decision = ReadDecision::Refuse;
	std::string		path;
		// The physical absolute path, for Read and Ask: the file to read.
	ReadBasis		basis = ReadBasis::Project;
		// For Read: every basis but Project is outside the project
		// directory.
	std::string		error;
		// For Refuse: the tool result for the model.
};


// The decision on a read_file call of the path requested, which is
// relative to the project directory unless it is absolute. Refused: a path
// that is empty, contains a control character or a backslash, is not
// shorter than PATH_MAX, or is relative while the project has no
// directory, and one that resolve cannot resolve. Read: a path within the
// project directory (Project), one of the project's listed files, by
// physical identity, in every mode (Listed), one that grants covers, in
// every mode (Granted), and any other in Auto mode (Auto). Asked: every
// other path, whether the file exists or not.
ReadCheck		CheckReadPath(const Project& project, ChatMode mode,
					const ChatReadGrants& grants,
					const std::string& requested,
					const PathResolver& resolve = ResolvePhysicalPath);


} // namespace HiLo


#endif // CHAT_READ_ACCESS_H
