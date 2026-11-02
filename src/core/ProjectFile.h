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


class ProjectFile {
public:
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
