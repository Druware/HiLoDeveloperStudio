/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SchemeEdit.h"

#include <algorithm>

#include "ProjectFile.h"


namespace HiLo {


// The blanks the project file trims from values.
static const char* kBlanks = " \t\r";


static std::string
Trim(const std::string& text)
{
	size_t start = text.find_first_not_of(kBlanks);
	if (start == std::string::npos)
		return std::string();

	size_t end = text.find_last_not_of(kBlanks);
	return text.substr(start, end - start + 1);
}


// The project file has one statement per line, so no value may hold a
// line break.
static bool
HasLineBreak(const std::string& text)
{
	return text.find_first_of("\n\r") != std::string::npos;
}


static std::vector<std::string>
SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	size_t start = 0;
	while (start <= text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		lines.push_back(text.substr(start, end - start));
		start = end + 1;
	}
	return lines;
}


static std::string
UniqueName(const std::string& base, const std::vector<std::string>& taken)
{
	std::string name = base;
	int suffix = 2;
	while (std::find(taken.begin(), taken.end(), name) != taken.end())
		name = base + " " + std::to_string(suffix++);
	return name;
}


static std::vector<std::string>
AvailableNames(const Project& project)
{
	std::vector<std::string> names;
	for (const SchemeEntry& entry : AvailableSchemes(project))
		names.push_back(entry.scheme.name);
	return names;
}


// "Debug" when declared, else the first configuration, else none.
static std::string
DefaultConfigurationName(const Project& project)
{
	if (project.FindConfiguration("Debug") != nullptr)
		return "Debug";
	if (!project.configurations.empty())
		return project.configurations.front().name;
	return std::string();
}


// The scheme as the project file would read it back.
static Scheme
Normalized(const Scheme& scheme)
{
	Scheme result = scheme;
	result.name = Trim(scheme.name);
	for (std::string& argument : result.arguments)
		argument = Trim(argument);
	for (EnvironmentVariable& variable : result.environment) {
		variable.name = Trim(variable.name);
		variable.value = Trim(variable.value);
	}
	result.workingDirectory = Trim(scheme.workingDirectory);
	return result;
}


static bool
CheckConfiguration(const Project& project, const std::string& name,
	const char* action, std::string& error)
{
	if (name.empty() || project.FindConfiguration(name) != nullptr)
		return true;
	error = std::string("unknown ") + action + " configuration '" + name
		+ "'";
	return false;
}


static bool
CheckNormalizedScheme(const Project& project, const Scheme& scheme,
	const std::string& originalName, std::string& error)
{
	if (scheme.name.empty()) {
		error = "the scheme name is empty";
		return false;
	}
	if (HasLineBreak(scheme.name)) {
		error = "the scheme name contains a line break";
		return false;
	}
	if (scheme.name != originalName) {
		for (const SchemeEntry& entry : AvailableSchemes(project)) {
			if (entry.scheme.name == scheme.name) {
				error = "a scheme named '" + scheme.name
					+ "' already exists";
				return false;
			}
		}
	}

	if (scheme.targetName.empty()) {
		error = "the scheme has no target";
		return false;
	}
	if (project.FindTarget(scheme.targetName) == nullptr) {
		error = "unknown target '" + scheme.targetName + "'";
		return false;
	}

	if (scheme.configurationName.empty()) {
		error = "the scheme has no Build configuration";
		return false;
	}
	if (!CheckConfiguration(project, scheme.configurationName, "Build", error)
		|| !CheckConfiguration(project, scheme.runConfigurationName, "Run",
			error)
		|| !CheckConfiguration(project, scheme.debugConfigurationName,
			"Debug", error)
		|| !CheckConfiguration(project, scheme.testConfigurationName, "Test",
			error)) {
		return false;
	}

	for (size_t i = 0; i < scheme.arguments.size(); i++) {
		const std::string number = std::to_string(i + 1);
		if (scheme.arguments[i].empty()) {
			error = "argument " + number + " is empty";
			return false;
		}
		if (HasLineBreak(scheme.arguments[i])) {
			error = "argument " + number + " contains a line break";
			return false;
		}
	}

	for (const EnvironmentVariable& variable : scheme.environment) {
		if (!IsEnvironmentVariableName(variable.name)) {
			error = "'" + variable.name + "' is not a valid environment "
				"variable name (letters, digits and '_', not starting with "
				"a digit)";
			return false;
		}
		if (HasLineBreak(variable.value)) {
			error = "the value of '" + variable.name
				+ "' contains a line break";
			return false;
		}
	}

	if (HasLineBreak(scheme.workingDirectory)) {
		error = "the working directory contains a line break";
		return false;
	}
	return true;
}


std::vector<SchemeEntry>
AvailableSchemes(const Project& project)
{
	std::vector<SchemeEntry> entries;
	std::vector<std::string> names;
	for (const Scheme& scheme : project.schemes) {
		SchemeEntry entry;
		entry.scheme = scheme;
		entry.stored = true;
		entries.push_back(entry);
		names.push_back(scheme.name);
	}

	const std::string configurationName = DefaultConfigurationName(project);
	if (configurationName.empty())
		return entries;

	for (const Target& target : project.targets) {
		bool used = false;
		for (const Scheme& scheme : project.schemes) {
			if (scheme.targetName == target.name)
				used = true;
		}
		if (used)
			continue;

		SchemeEntry entry;
		entry.scheme.name = UniqueName(target.name, names);
		entry.scheme.targetName = target.name;
		entry.scheme.configurationName = configurationName;
		entry.stored = false;
		entries.push_back(entry);
		names.push_back(entry.scheme.name);
	}
	return entries;
}


bool
FindAvailableScheme(const Project& project, const std::string& name,
	Scheme& scheme, bool* stored)
{
	for (const SchemeEntry& entry : AvailableSchemes(project)) {
		if (entry.scheme.name == name) {
			scheme = entry.scheme;
			if (stored != nullptr)
				*stored = entry.stored;
			return true;
		}
	}
	return false;
}


std::string
UniqueSchemeName(const Project& project, const std::string& base)
{
	return UniqueName(base, AvailableNames(project));
}


Scheme
DefaultScheme(const Project& project, const std::string& targetName)
{
	Scheme scheme;
	scheme.name = UniqueSchemeName(project, targetName);
	scheme.targetName = targetName;
	scheme.configurationName = DefaultConfigurationName(project);
	return scheme;
}


bool
ValidateScheme(const Project& project, const Scheme& scheme,
	const std::string& originalName, std::string& error)
{
	return CheckNormalizedScheme(project, Normalized(scheme), originalName,
		error);
}


bool
SaveScheme(Project& project, const std::string& originalName,
	const Scheme& scheme, std::string& error, std::string* savedName)
{
	const Scheme saved = Normalized(scheme);
	if (!CheckNormalizedScheme(project, saved, originalName, error))
		return false;

	bool replaced = false;
	for (Scheme& stored : project.schemes) {
		if (stored.name == originalName) {
			stored = saved;
			replaced = true;
			break;
		}
	}
	if (!replaced)
		project.schemes.push_back(saved);

	project.formatVersion = RequiredFormatVersion(project);
	if (savedName != nullptr)
		*savedName = saved.name;
	return true;
}


bool
RemoveScheme(Project& project, const std::string& name, std::string& error)
{
	for (size_t i = 0; i < project.schemes.size(); i++) {
		if (project.schemes[i].name == name) {
			project.schemes.erase(project.schemes.begin() + i);
			project.formatVersion = RequiredFormatVersion(project);
			return true;
		}
	}

	Scheme scheme;
	if (FindAvailableScheme(project, name, scheme))
		error = "'" + name + "' is a default scheme and cannot be removed";
	else
		error = "unknown scheme '" + name + "'";
	return false;
}


std::vector<std::string>
ArgumentsFromText(const std::string& text)
{
	std::vector<std::string> arguments;
	for (const std::string& line : SplitLines(text)) {
		std::string argument = Trim(line);
		if (!argument.empty())
			arguments.push_back(argument);
	}
	return arguments;
}


std::string
ArgumentsToText(const std::vector<std::string>& arguments)
{
	std::string text;
	for (const std::string& argument : arguments)
		text += (text.empty() ? "" : "\n") + argument;
	return text;
}


bool
EnvironmentFromText(const std::string& text,
	std::vector<EnvironmentVariable>& environment, std::string& error)
{
	std::vector<EnvironmentVariable> result;
	std::vector<std::string> lines = SplitLines(text);
	for (size_t i = 0; i < lines.size(); i++) {
		std::string line = Trim(lines[i]);
		if (line.empty())
			continue;

		EnvironmentVariable variable;
		if (!ParseEnvironmentVariable(line, variable)) {
			error = "line " + std::to_string(i + 1) + ": '" + line
				+ "' is not NAME=value (NAME: letters, digits and '_', not "
				"starting with a digit)";
			return false;
		}
		result.push_back(variable);
	}

	environment = result;
	return true;
}


std::string
EnvironmentToText(const std::vector<EnvironmentVariable>& environment)
{
	std::string text;
	for (const EnvironmentVariable& variable : environment) {
		text += (text.empty() ? "" : "\n") + variable.name + "="
			+ variable.value;
	}
	return text;
}


} // namespace HiLo
