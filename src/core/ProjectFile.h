/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_FILE_H
#define PROJECT_FILE_H


#include <string>
#include <vector>

#include "Project.h"


namespace HiLo {


// The MIME type of project files. HiLo installs it when it is missing
// (with the extension, the sniffer rule below and HiLo as the preferred
// application), lists it in its file_types resource and supplies its icon.
// A text subtype, so that text editors still offer to open the file.
const char* const kProjectFileMimeType
	= "text/x-vnd.Druware-HiLo-project";

// The MIME type that HaikuCode, HiLo's earlier name, gave project files.
// HiLo becomes its preferred application in place of HaikuCode, and a file
// of that type that HiLo opens is given kProjectFileMimeType.
const char* const kLegacyProjectFileMimeType
	= "text/x-vnd.Druware-HaikuCode-project";

// The extension of project files, without the dot.
const char* const kProjectFileExtension = "hiloproj";

// The extension of the project files of HaikuCode, HiLo's earlier name,
// which are still opened; saving one writes a .hiloproj next to it.
const char* const kLegacyProjectFileExtension = "hcproj";

// The first line that Serialize() writes.
const char* const kProjectFileHeader = "# HiLo project file";

// The first line of the project files that HaikuCode wrote. The parser
// takes either header, as it takes any comment line.
const char* const kLegacyProjectFileHeader = "# HaikuCode project file";

// The type's sniffer rule: either header at the start of the file. Its
// priority is above the 0.25 of Haiku's text sniffer, which would otherwise
// type the file as text/plain before the registrar looks at the extension.
const char* const kProjectFileSnifferRule
	= "0.50 (\"# HiLo project file\" | \"# HaikuCode project file\")";

// The newest format version the parser reads.
const int kNewestFormatVersion = 4;


// The lowest format version that can represent the project, which the
// writer writes: 4 when a target has a dependency, else 3 when a target is
// built by jam (jam-target), else 2 when
// a scheme has a Run, Debug or Test configuration of its own, an
// environment or a working directory, else 1, so that an older build keeps
// reading every project that does not use the newer keys, and refuses one
// that does instead of dropping those keys.
int				RequiredFormatVersion(const Project& project);

// Whether the path names a project file: it ends in .hiloproj or .hcproj.
bool			IsProjectFileName(const std::string& path);

// The path that a project read from path is saved to: path itself, or for a
// .hcproj the .hiloproj of the same name next to it, so that the older file
// stays as it was.
std::string		ProjectFileSavePath(const std::string& path);


class ProjectFile {
public:
	// Whether a project file whose MIME type is currentType should be given
	// kProjectFileMimeType: when it has none, the generic type the
	// registrar gives a text file before kProjectFileMimeType is installed
	// (text/plain) or any file it cannot identify
	// (application/octet-stream), or kLegacyProjectFileMimeType, but not
	// when it has any other type, such as one the user chose.
	static	bool		ShouldSetType(const std::string& currentType);

	// Reads the text of a project file (see docs/project-file-format.md);
	// the directory is left as it was. False with the line and the reason
	// in error, for instance for a format newer than kNewestFormatVersion.
	// \param warnings When not nullptr, gets a line for each unknown key,
	// which is skipped.
	static	bool		Parse(const std::string& text, Project& project,
							std::string& error,
							std::vector<std::string>* warnings = nullptr);
	// The text of the project's file, starting with kProjectFileHeader
	// and written in RequiredFormatVersion().
	static	std::string	Serialize(const Project& project);

	// Reads and parses the file at path; the project's directory becomes
	// the file's, with symbolic links resolved. False with the reason,
	// project unchanged.
	static	bool		Load(const std::string& path, Project& project,
							std::string& error);
	// Writes Serialize() to path through "<path>.tmp", renamed over it,
	// so that a failure leaves the old file. False with the reason.
	static	bool		Save(const Project& project,
							const std::string& path, std::string& error);
};


} // namespace HiLo


#endif // PROJECT_FILE_H
