/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "CompilationDatabase.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <vector>

#include "BuildPlanner.h"
#include "Json.h"


namespace HiLo {


static std::string
SettingValue(const Settings& settings, const char* name,
	const char* fallback)
{
	Settings::const_iterator setting = settings.find(name);
	if (setting == settings.end() || setting->second.empty())
		return fallback;
	return setting->second;
}


static std::vector<std::string>
SplitWords(const std::string& text)
{
	std::vector<std::string> words;
	size_t start = text.find_first_not_of(" \t");
	while (start != std::string::npos) {
		size_t end = text.find_first_of(" \t", start);
		words.push_back(text.substr(start, end - start));
		start = text.find_first_not_of(" \t", end);
	}
	return words;
}


// 'c' for a C source, '+' for a C++ source, 0 for anything else, as
// MakefileGenerator tells them apart.
static char
SourceKind(const std::string& path)
{
	size_t slash = path.rfind('/');
	size_t dot = path.rfind('.');
	if (dot == std::string::npos
		|| (slash != std::string::npos && dot < slash)) {
		return 0;
	}
	std::string extension = path.substr(dot);
	if (extension == ".c")
		return 'c';
	if (extension == ".cpp" || extension == ".cc" || extension == ".cxx")
		return '+';
	return 0;
}


static std::string
ProjectPath(const Project& project, const std::string& path)
{
	if (!path.empty() && path[0] == '/')
		return path;
	return project.directory + "/" + path;
}


std::string
CompilationDatabasePath(const Project& project)
{
	return project.directory + "/build/compile_commands.json";
}


std::string
GenerateCompilationDatabase(const Project& project,
	const std::string& configurationName)
{
	Configuration configuration;
	configuration.name = configurationName;
	if (const Configuration* found
			= project.FindConfiguration(configurationName)) {
		configuration = *found;
	}

	std::set<std::string> listed;
	std::vector<std::string> entries;
	for (const Target& target : project.targets) {
		if (!target.jamTarget.empty())
			continue;

		// The flags MakefileGenerator::Generate() gives the compiler.
		Settings settings = target.EffectiveSettings(configuration);
		std::vector<std::string> common;
		common.push_back("-O" + SettingValue(settings, "OPTIMIZE", "0"));
		if (SettingValue(settings, "DEBUG", "0") != "0")
			common.push_back("-g");
		if (target.type == TargetType::SharedLibrary)
			common.push_back("-fPIC");
		for (const std::string& define
				: SplitWords(SettingValue(settings, "DEFINES", "")))
			common.push_back("-D" + define);
		for (const std::string& include : target.includePaths)
			common.push_back("-I" + ProjectPath(project, include));

		std::string directory = BuildPlanner::BuildDirectory(project, target,
			configuration);
		for (const std::string& source : target.sources) {
			char kind = SourceKind(source);
			std::string file = ProjectPath(project, source);
			if (kind == 0 || !listed.insert(file).second)
				continue;

			JsonValue arguments = JsonValue::Array();
			std::vector<std::string> extra;
			if (kind == 'c') {
				arguments.Append(JsonValue::String(
					SettingValue(settings, "CC", "gcc")));
				extra = SplitWords(SettingValue(settings, "CFLAGS", ""));
			} else {
				arguments.Append(JsonValue::String(
					SettingValue(settings, "CXX", "g++")));
				arguments.Append(JsonValue::String("-std=c++17"));
				extra = SplitWords(SettingValue(settings, "CXXFLAGS", ""));
			}
			for (const std::string& flag : common)
				arguments.Append(JsonValue::String(flag));
			for (const std::string& flag : extra)
				arguments.Append(JsonValue::String(flag));
			arguments.Append(JsonValue::String("-c"));
			arguments.Append(JsonValue::String(file));

			JsonValue entry = JsonValue::Object();
			entry.Set("directory", JsonValue::String(directory));
			entry.Set("file", JsonValue::String(file));
			entry.Set("arguments", arguments);
			entries.push_back(entry.Serialize());
		}
	}

	std::string text = "[";
	for (size_t index = 0; index < entries.size(); index++) {
		text += index == 0 ? "\n  " : ",\n  ";
		text += entries[index];
	}
	text += entries.empty() ? "]\n" : "\n]\n";
	return text;
}


bool
WriteCompilationDatabase(const Project& project,
	const std::string& configurationName, std::string& error, bool* changed)
{
	if (changed != nullptr)
		*changed = false;

	std::string text = GenerateCompilationDatabase(project,
		configurationName);
	std::string path = CompilationDatabasePath(project);
	{
		std::ifstream existing(path, std::ios::binary);
		if (existing) {
			std::ostringstream contents;
			contents << existing.rdbuf();
			if (contents.str() == text)
				return true;
		}
	}

	std::string directory = project.directory + "/build";
	if (mkdir(directory.c_str(), 0755) != 0 && errno != EEXIST) {
		error = "cannot create directory '" + directory + "': "
			+ strerror(errno);
		return false;
	}

	// Written beside it and renamed, so that clangd never reads half a
	// file.
	std::string temporary = path + ".tmp";
	{
		std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
		file << text;
		file.close();
		if (!file) {
			error = "cannot write '" + temporary + "'";
			remove(temporary.c_str());
			return false;
		}
	}
	if (rename(temporary.c_str(), path.c_str()) != 0) {
		error = "cannot replace '" + path + "': " + strerror(errno);
		remove(temporary.c_str());
		return false;
	}
	if (changed != nullptr)
		*changed = true;
	return true;
}


} // namespace HiLo
