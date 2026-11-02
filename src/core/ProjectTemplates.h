/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_TEMPLATES_H
#define PROJECT_TEMPLATES_H


#include <string>


namespace HaikuCode {


enum class TemplateKind {
	Application,
	CommandLineTool,
	SharedLibrary,
	StaticLibrary
};


const char*		TemplateKindName(TemplateKind kind);


struct TemplateOptions {
	// Project and target name: [A-Za-z][A-Za-z0-9_-]*.
	std::string		name;
	// Absolute parent directory; the project is created in
	// <directory>/<name>.
	std::string		directory;
	// Applications only; empty means "application/x-vnd.<name>".
	std::string		signature;
};


// Creates <directory>/<name> with the template's sources and the project
// file <name>.hcproj, whose path is returned in projectFilePath. Fails when
// the project directory already exists or its parent does not.
bool			CreateProjectFromTemplate(TemplateKind kind,
					const TemplateOptions& options,
					std::string& projectFilePath, std::string& error);


} // namespace HaikuCode


#endif // PROJECT_TEMPLATES_H
