/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_IMPORT_H
#define PROJECT_IMPORT_H


#include <functional>
#include <string>
#include <vector>

#include "Project.h"


namespace HiLo {


// Builds a Project from a Haiku makefile-engine Makefile or a Haiku Jamfile,
// for File > Import. Nothing is run and no other file is read: variables
// are expanded only from the build file's own text, except that
// $(wildcard ...) lists directories through an ImportListDirectory, the
// directories of a Jamfile's SEARCH_SOURCE are searched through an
// ImportFileExists and the Jamfiles that SubInclude names are read through
// an ImportReadFile. What cannot be represented in a project file is left
// out with a warning ("line <n>: <message>", or just the message when no
// line applies; "<path>: " goes before either for a Jamfile that
// SubInclude named, path being relative to the build file's directory).
//
// Every path in the project is relative to the build file's directory,
// except include and library directories, which may be absolute; the
// caller writes the project file next to the build file and sets
// project.directory (ProjectFile::Save and Load do the latter). The project
// gets the configurations Debug (OPTIMIZE 0, DEBUG 1) and Release
// (OPTIMIZE 2, DEBUG 0), as the New Project templates make them, one scheme
// with the Debug configuration per target except unit-test targets (which
// the Tests navigator runs with a scheme of its own), and groups that
// mirror the directories of the files (src/core/A.cpp goes into the group
// "src" > "core", a file without a directory into the root group).
//
// An importer returns false and sets error only when no target with at
// least one C or C++ source was found; warnings are replaced either way.
// Each target of the result passes MakefileGenerator::Validate, except one
// built by jam: a Jamfile's KernelAddon becomes a shared-library target
// with Target::jamTarget set, because only jam has the kernel's flags,
// Haiku's private headers and the libraries it builds in the tree.


enum class ImportKind {
	Makefile,
	Jamfile,
	Unknown
};


// Tells whether a file exists; relativePath is relative to the build file's
// directory unless it begins with '/', as a file in an absolute
// SEARCH_SOURCE directory does. When an importer is given one, it adds the
// header next to each source (the same path with the extension .h) when
// that exists, because neither build file lists headers, and the Jamfile
// importer looks for each source and resource in the directories of
// SEARCH_SOURCE, as jam does.
typedef std::function<bool(const std::string& relativePath)>
	ImportFileExists;

// Returns the names of the entries of a directory, without "." and "..", in
// any order; an empty list when the directory does not exist or cannot be
// read. relativeDirectory is relative to the build file's directory ("."
// for that directory itself) unless it begins with '/', as in an absolute
// $(wildcard ...) pattern. The Makefile importer evaluates $(wildcard ...)
// and $(shell find ...) (start points, -name, -type f, -a, -o and -print,
// optionally piped to sort) with it.
typedef std::function<std::vector<std::string>(
	const std::string& relativeDirectory)> ImportListDirectory;

// Reads a file into text and returns true; false when it does not exist or
// cannot be read. relativePath is relative to the build file's directory.
// The Jamfile importer reads the Jamfile of each subdirectory that
// SubInclude names with it.
typedef std::function<bool(const std::string& relativePath,
	std::string& text)> ImportReadFile;


// Makefile, makefile, GNUmakefile and *.mk are Makefiles, Jamfile is a
// Jamfile; fileName may be a path.
ImportKind		ImportKindForFileName(const std::string& fileName);

// projectName is used as the project and target name when the Makefile does
// not set NAME; the caller passes the name of the build file's directory.
// A Makefile that does not set SRCS, such as one not written for the
// makefile-engine, gets the sources of the variable whose name contains SRC
// or SOURCE and whose value is the longest list of C and C++ sources only,
// with a warning that names it; without such a variable the import fails
// with an error that says so.
bool			ImportMakefile(const std::string& text,
					const std::string& projectName, Project& project,
					std::vector<std::string>& warnings, std::string& error,
					const ImportFileExists& fileExists = ImportFileExists(),
					const ImportListDirectory& listDirectory
						= ImportListDirectory());

// The project is named after the first application target; projectName is
// used when there is none. Without readFile, SubInclude is not followed.
bool			ImportJamfile(const std::string& text,
					const std::string& projectName, Project& project,
					std::vector<std::string>& warnings, std::string& error,
					const ImportFileExists& fileExists = ImportFileExists(),
					const ImportReadFile& readFile = ImportReadFile());

// Calls ImportMakefile() or ImportJamfile(); fails for ImportKind::Unknown.
// Only the Makefile importer uses listDirectory, only the Jamfile importer
// readFile.
bool			ImportBuildFile(ImportKind kind, const std::string& text,
					const std::string& projectName, Project& project,
					std::vector<std::string>& warnings, std::string& error,
					const ImportFileExists& fileExists = ImportFileExists(),
					const ImportListDirectory& listDirectory
						= ImportListDirectory(),
					const ImportReadFile& readFile = ImportReadFile());


// For File > Open of a directory: a project without targets (the Debug and
// Release configurations only) whose groups mirror the directory's tree and
// hold every regular file in it, with paths relative to the directory. False
// with error when the directory cannot be read.
bool			ProjectFromDirectory(const std::string& directory,
						const std::string& projectName, Project& project,
						std::string& error);


} // namespace HiLo


#endif // PROJECT_IMPORT_H
