/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_H
#define PROJECT_H


#include <map>
#include <string>
#include <vector>


namespace HaikuCode {


enum class TargetType {
	Application,
	CommandLineTool,
	SharedLibrary,
	StaticLibrary,
	UnitTest
};


const char*		TargetTypeName(TargetType type);
bool			TargetTypeFromName(const std::string& name, TargetType& type);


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
	Settings		settings;
	std::map<std::string, Settings> configurationSettings;

	std::string		ProductName() const;
	Settings		EffectiveSettings(
						const Configuration& configuration) const;
};


struct Scheme {
	std::string		name;
	std::string		targetName;
	std::string		configurationName;
	std::vector<std::string> arguments;
};


struct Group {
	std::string		name;
	std::vector<std::string> files;
	std::vector<Group> groups;
};


struct Project {
	std::string		name;
	std::string		directory;
	int				formatVersion = 1;
	std::vector<Configuration> configurations;
	std::vector<Target> targets;
	std::vector<Scheme> schemes;
	Group			rootGroup;

	const Target*	FindTarget(const std::string& targetName) const;
	const Configuration* FindConfiguration(
						const std::string& configurationName) const;
	const Scheme*	FindScheme(const std::string& schemeName) const;
};


bool operator==(const Configuration& a, const Configuration& b);
bool operator==(const Target& a, const Target& b);
bool operator==(const Scheme& a, const Scheme& b);
bool operator==(const Group& a, const Group& b);
bool operator==(const Project& a, const Project& b);


} // namespace HaikuCode


#endif // PROJECT_H
