/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEST_UTILITIES_H
#define TEST_UTILITIES_H


#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>


namespace HaikuCodeTest {


inline std::string
SourcePath(const std::string& relativePath)
{
	return std::string(HAIKUCODE_SOURCE_DIR) + "/" + relativePath;
}


// Returns an empty, freshly created directory below the test scratch
// directory, or an empty string when it could not be created.
inline std::string
FreshDirectory(const std::string& name)
{
	std::string path = std::string(HAIKUCODE_TEST_DIR) + "/" + name;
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


} // namespace HaikuCodeTest


#endif // TEST_UTILITIES_H
