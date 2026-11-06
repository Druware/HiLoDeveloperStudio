/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_FILE_H
#define PROJECT_FILE_H


#include <string>
#include <vector>

#include "Project.h"


namespace HaikuCode {


// The MIME type of project files. HaikuCode installs it when it is missing
// (with the extension, the sniffer rule below and HaikuCode as the preferred
// application), lists it in its file_types resource and supplies its icon.
// A text subtype, so that text editors still offer to open the file.
const char* const kProjectFileMimeType
	= "text/x-vnd.Druware-HaikuCode-project";

// The extension of project files, without the dot.
const char* const kProjectFileExtension = "hcproj";

// The first line that Serialize() writes.
const char* const kProjectFileHeader = "# HaikuCode project file";

// The type's sniffer rule: the header at the start of the file. Its priority
// is above the 0.25 of Haiku's text sniffer, which would otherwise type the
// file as text/plain before the registrar looks at the extension.
const char* const kProjectFileSnifferRule
	= "0.50 (\"# HaikuCode project file\")";

// The newest format version the parser reads.
const int kNewestFormatVersion = 3;


// The lowest format version that can represent the project, which the
// writer writes: 3 when a target is built by jam (jam-target), else 2 when
// a scheme has a Run, Debug or Test configuration of its own, an
// environment or a working directory, else 1, so that an older build keeps
// reading every project that does not use the newer keys, and refuses one
// that does instead of dropping those keys.
int				RequiredFormatVersion(const Project& project);


class ProjectFile {
public:
	// Whether a project file whose MIME type is currentType should be given
	// kProjectFileMimeType: when it has none or the generic type the
	// registrar gives a text file before kProjectFileMimeType is installed
	// (text/plain) or any file it cannot identify
	// (application/octet-stream), but not when it has any other type, such
	// as one the user chose.
	static	bool		ShouldSetType(const std::string& currentType);

	static	bool		Parse(const std::string& text, Project& project,
							std::string& error,
							std::vector<std::string>* warnings = nullptr);
	static	std::string	Serialize(const Project& project);

	static	bool		Load(const std::string& path, Project& project,
							std::string& error);
	static	bool		Save(const Project& project,
							const std::string& path, std::string& error);
};


} // namespace HaikuCode


#endif // PROJECT_FILE_H
