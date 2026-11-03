/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEST_UTILITIES_H
#define TEST_UTILITIES_H


#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <limits.h>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "VariableTree.h"


// HAIKUCODE_SOURCE_DIR (the HaikuCode checkout) and HAIKUCODE_TEST_DIR (the
// scratch directory) are defined by tests/Makefile. Without them, as in the
// CoreTests target of HaikuCode.hcproj, whose runner the Tests navigator
// starts in the project directory, the checkout is the current working
// directory and the scratch directory is build/test-scratch below it.


namespace HaikuCodeTest {


inline std::string
CurrentDirectory()
{
	char path[PATH_MAX];
	if (getcwd(path, sizeof(path)) == nullptr)
		return ".";
	return path;
}


inline std::string
SourceDirectory()
{
#ifdef HAIKUCODE_SOURCE_DIR
	return HAIKUCODE_SOURCE_DIR;
#else
	return CurrentDirectory();
#endif
}


inline std::string
TestDirectory()
{
#ifdef HAIKUCODE_TEST_DIR
	return HAIKUCODE_TEST_DIR;
#else
	return CurrentDirectory() + "/build/test-scratch";
#endif
}


inline std::string
SourcePath(const std::string& relativePath)
{
	return SourceDirectory() + "/" + relativePath;
}


// Returns an empty, freshly created directory below the test scratch
// directory, or an empty string when it could not be created.
inline std::string
FreshDirectory(const std::string& name)
{
	std::string path = TestDirectory() + "/" + name;
	std::string command = "rm -rf '" + path + "' && mkdir -p '" + path + "'";
	if (std::system(command.c_str()) != 0)
		return std::string();
	return path;
}


inline std::string
ReadTextFile(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	std::ostringstream text;
	text << file.rdbuf();
	return text.str();
}


inline bool
Contains(const std::string& text, const std::string& part)
{
	return text.find(part) != std::string::npos;
}


// The names of the entries of a directory without "." and "..", in the
// order readdir() returns them; empty when it cannot be opened.
inline std::vector<std::string>
DirectoryEntries(const std::string& path)
{
	std::vector<std::string> names;
	DIR* dir = opendir(path.c_str());
	if (dir == nullptr)
		return names;

	while (dirent* entry = readdir(dir)) {
		std::string name = entry->d_name;
		if (name != "." && name != "..")
			names.push_back(name);
	}
	closedir(dir);
	return names;
}


// The rows of the Variables pane, one line each: indented by depth, then
// "name = value", " +" for a collapsed and " -" for an expanded row with
// members, and "?" while its members are not known.
inline std::string
VariableRows(const std::vector<HaikuCode::Variable>& rows)
{
	std::string text;
	for (const HaikuCode::Variable& row : rows) {
		text += std::string(row.depth * 2, ' ') + row.name + " = " + row.value;
		if (row.expandable)
			text += row.expanded ? " -" : " +";
		if (row.expandable && !row.loaded)
			text += "?";
		text += "\n";
	}
	return text;
}


} // namespace HaikuCodeTest


#endif // TEST_UTILITIES_H
