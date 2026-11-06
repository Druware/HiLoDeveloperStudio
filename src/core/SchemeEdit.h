/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SCHEME_EDIT_H
#define SCHEME_EDIT_H


#include <string>
#include <vector>

#include "Project.h"


namespace HiLo {


// The schemes of the scheme selector and editor. Besides the schemes stored
// in the project file, every target that no stored scheme uses gets a
// default scheme: named after the target, building it with the
// configuration "Debug" when the project declares one, else with its first
// configuration, and nothing else. A default scheme is not written to the
// project file until it is saved with SaveScheme(), so that opening a
// project never changes it. A project without configurations has no
// default schemes.
//
// Errors are short English phrases without a final period, like the other
// core errors, for the UI to put into a message of its own.


struct SchemeEntry {
	Scheme			scheme;
	// Whether the scheme is in project.schemes; false for a default scheme.
	bool			stored = false;
};


// The stored schemes in file order, then the default schemes in target
// order. A default scheme's name is made unique against every name before
// it by appending " 2", " 3", ...
std::vector<SchemeEntry> AvailableSchemes(const Project& project);

// The available scheme of that name; stored, when not nullptr, tells
// whether it is a stored one.
bool			FindAvailableScheme(const Project& project,
					const std::string& name, Scheme& scheme,
					bool* stored = nullptr);

// base when no available scheme has that name, else the first free one of
// "base 2", "base 3", ...
std::string		UniqueSchemeName(const Project& project,
					const std::string& base);

// A new scheme for the target, as New Scheme... starts it: the default
// scheme's configuration and a name from UniqueSchemeName() for the target
// name.
Scheme			DefaultScheme(const Project& project,
					const std::string& targetName);

// Whether the scheme can replace the available scheme named originalName
// (empty for a new scheme): a name that is not blank, has no newline and is
// not the name of another available scheme; a declared target and Build
// configuration; Run, Debug and Test configurations that are empty or
// declared; arguments that are not blank; portable environment variable
// names; and no newline in an argument, a value or the working directory.
bool			ValidateScheme(const Project& project, const Scheme& scheme,
					const std::string& originalName, std::string& error);

// Validates the scheme, with its name, arguments, environment and working
// directory trimmed as the project file would read them back, then replaces
// the stored scheme named originalName in place (a rename keeps its
// position) or, when no stored scheme has that name (a default or a new
// scheme), appends it. Updates project.formatVersion. savedName, when not
// nullptr, receives the name as stored, trimmed.
bool			SaveScheme(Project& project, const std::string& originalName,
					const Scheme& scheme, std::string& error,
					std::string* savedName = nullptr);

// Removes a stored scheme; a default scheme cannot be removed. Updates
// project.formatVersion.
bool			RemoveScheme(Project& project, const std::string& name,
					std::string& error);

// The editor's text fields. Arguments: one per line, each trimmed, blank
// lines skipped.
std::vector<std::string> ArgumentsFromText(const std::string& text);
// The arguments one per line, without a trailing line end.
std::string		ArgumentsToText(const std::vector<std::string>& arguments);

// Environment: one NAME=value per line, read as the project file reads an
// environment statement; blank lines are skipped. Fails with an error that
// names the first invalid line.
bool			EnvironmentFromText(const std::string& text,
					std::vector<EnvironmentVariable>& environment,
					std::string& error);
// The variables as NAME=value, one per line, without a trailing line end.
std::string		EnvironmentToText(
					const std::vector<EnvironmentVariable>& environment);


} // namespace HiLo


#endif // SCHEME_EDIT_H
