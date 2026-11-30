/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_H
#define PROJECT_H


#include <map>
#include <string>
#include <vector>


namespace HiLo {


enum class TargetType {
	Application,
	CommandLineTool,
	SharedLibrary,
	StaticLibrary,
	UnitTest
};


// The name the project file uses for the type: "application",
// "command-line-tool", "shared-library", "static-library" or
// "unit-test".
const char*		TargetTypeName(TargetType type);
// The type of such a name; false, and type unchanged, for any other.
bool			TargetTypeFromName(const std::string& name, TargetType& type);
// Whether the product of a target of that type is a program that Run and
// Debug can start: false for the libraries.
bool			CanLaunch(TargetType type);


using Settings = std::map<std::string, std::string>;


struct Configuration {
	std::string		name;
	Settings		settings;
};


struct Target {
	std::string		name;
	TargetType		type = TargetType::Application;
	std::string		signature;
	std::vector<std::string> sources;
	std::vector<std::string> headers;
	std::vector<std::string> resources;
	std::vector<std::string> libraries;
	std::vector<std::string> includePaths;
	// Names of targets of the same project that are built before this one,
	// in order. They only order the build; nothing is linked.
	std::vector<std::string> dependencies;
	Settings		settings;
	std::map<std::string, Settings> configurationSettings;
	// When set, Build runs "jam -q <jamTarget>" in the project directory
	// instead of make on a generated Makefile (BuildPlanner), as for code in
	// a Haiku source tree, whose build only jam knows. Clean, Run, Debug
	// and Test are not available for such a target.
	std::string		jamTarget;

	// The file the build makes: "lib<name>.so" or "lib<name>.a" for a
	// library, else the name.
	std::string		ProductName() const;
	// The configuration's settings, overlaid by the target's and then by
	// the target's for that configuration. CFLAGS, CXXFLAGS, LDFLAGS,
	// DEFINES and LIBPATHS are joined with a space; any other setting is
	// replaced.
	Settings		EffectiveSettings(
						const Configuration& configuration) const;
};


// What a scheme is used for. Clean uses Build's configuration.
enum class SchemeAction {
	Build,
	Run,
	Debug,
	Test
};


struct EnvironmentVariable {
	std::string		name;
	std::string		value;
};


// A portable environment variable name: letters, digits and '_', not
// starting with a digit.
bool			IsEnvironmentVariableName(const std::string& name);

// Reads "NAME=value": the name is the text before the first '=' and the
// value the text after it, both without leading and trailing blanks. The
// value may be empty. False when there is no '=' or the name is not
// portable.
bool			ParseEnvironmentVariable(const std::string& text,
					EnvironmentVariable& variable);


struct Scheme {
	std::string		name;
	std::string		targetName;
	// Build's (and Clean's) configuration. Run, Debug and Test use their
	// own when it is set, else this one.
	std::string		configurationName;
	std::string		runConfigurationName;
	std::string		debugConfigurationName;
	std::string		testConfigurationName;
	// Run and Debug: the program's arguments; the variables set on top of
	// the inherited environment, in order, so that a later one replaces an
	// earlier one and the inherited value; and the working directory, empty
	// for the project directory, else relative to it unless it begins with
	// '/'.
	std::vector<std::string> arguments;
	std::vector<EnvironmentVariable> environment;
	std::string		workingDirectory;

	// The action's own configuration, or configurationName when it has
	// none.
	const std::string&	ConfigurationName(SchemeAction action) const;
};


struct Group {
	std::string		name;
	std::vector<std::string> files;
	std::vector<Group> groups;
};


struct Project {
	std::string		name;
	std::string		directory;
	// The format version the project needs (RequiredFormatVersion() in
	// ProjectFile.h). The parser and the scheme edits of SchemeEdit.h keep
	// it up to date; the writer writes RequiredFormatVersion() regardless.
	int				formatVersion = 1;
	std::vector<Configuration> configurations;
	std::vector<Target> targets;
	std::vector<Scheme> schemes;
	Group			rootGroup;

	// The target, configuration or scheme of that name, or nullptr.
	const Target*	FindTarget(const std::string& targetName) const;
	const Configuration* FindConfiguration(
						const std::string& configurationName) const;
	const Scheme*	FindScheme(const std::string& schemeName) const;
};


// The targets to build for the named target, in order: depth first, each
// after the targets it depends on (in the order they are listed), each once,
// the named target last. False with the reason in error: "unknown target
// 'A'", "target 'A' depends on itself", "target 'A' depends on unknown
// target 'B'" or "dependency cycle: A -> B -> A".
bool			DependencyOrder(const Project& project,
					const std::string& targetName,
					std::vector<const Target*>& order, std::string& error);

// The first dependency error of the project's targets, taken in file order
// (DependencyOrder()'s messages), or an empty string when there is none.
// \param targetIndex, dependencyIndex When not nullptr and there is an
//	error, the edge it is about: the dependency of project.targets that
//	names an unknown target or itself, or that closes the cycle.
std::string		DependencyError(const Project& project,
					size_t* targetIndex = nullptr,
					size_t* dependencyIndex = nullptr);


bool operator==(const Configuration& a, const Configuration& b);
bool operator==(const Target& a, const Target& b);
bool operator==(const EnvironmentVariable& a, const EnvironmentVariable& b);
bool operator==(const Scheme& a, const Scheme& b);
bool operator==(const Group& a, const Group& b);
bool operator==(const Project& a, const Project& b);


} // namespace HiLo


#endif // PROJECT_H
