/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Project.h"


namespace HaikuCode {


struct TargetTypeEntry {
	TargetType	type;
	const char*	name;
};


static const TargetTypeEntry kTargetTypes[] = {
	{ TargetType::Application, "application" },
	{ TargetType::CommandLineTool, "command-line-tool" },
	{ TargetType::SharedLibrary, "shared-library" },
	{ TargetType::StaticLibrary, "static-library" },
	{ TargetType::UnitTest, "unit-test" }
};


// Settings whose layers are joined with a space instead of replaced.
static bool
IsConcatenatedSetting(const std::string& name)
{
	return name == "CFLAGS" || name == "CXXFLAGS" || name == "LDFLAGS"
		|| name == "DEFINES" || name == "LIBPATHS";
}


static void
OverlaySettings(Settings& result, const Settings& layer)
{
	for (const auto& [name, value] : layer) {
		Settings::iterator existing = result.find(name);
		if (existing != result.end() && IsConcatenatedSetting(name)
			&& !existing->second.empty()) {
			if (!value.empty())
				existing->second += " " + value;
		} else
			result[name] = value;
	}
}


const char*
TargetTypeName(TargetType type)
{
	for (const TargetTypeEntry& entry : kTargetTypes) {
		if (entry.type == type)
			return entry.name;
	}
	return "";
}


bool
TargetTypeFromName(const std::string& name, TargetType& type)
{
	for (const TargetTypeEntry& entry : kTargetTypes) {
		if (name == entry.name) {
			type = entry.type;
			return true;
		}
	}
	return false;
}


std::string
Target::ProductName() const
{
	switch (type) {
		case TargetType::SharedLibrary:
			return "lib" + name + ".so";
		case TargetType::StaticLibrary:
			return "lib" + name + ".a";
		case TargetType::Application:
		case TargetType::CommandLineTool:
		case TargetType::UnitTest:
			break;
	}
	return name;
}


Settings
Target::EffectiveSettings(const Configuration& configuration) const
{
	Settings result = configuration.settings;
	OverlaySettings(result, settings);

	std::map<std::string, Settings>::const_iterator perConfiguration
		= configurationSettings.find(configuration.name);
	if (perConfiguration != configurationSettings.end())
		OverlaySettings(result, perConfiguration->second);

	return result;
}


const Target*
Project::FindTarget(const std::string& targetName) const
{
	for (const Target& target : targets) {
		if (target.name == targetName)
			return &target;
	}
	return nullptr;
}


const Configuration*
Project::FindConfiguration(const std::string& configurationName) const
{
	for (const Configuration& configuration : configurations) {
		if (configuration.name == configurationName)
			return &configuration;
	}
	return nullptr;
}


const Scheme*
Project::FindScheme(const std::string& schemeName) const
{
	for (const Scheme& scheme : schemes) {
		if (scheme.name == schemeName)
			return &scheme;
	}
	return nullptr;
}


bool
operator==(const Configuration& a, const Configuration& b)
{
	return a.name == b.name && a.settings == b.settings;
}


bool
operator==(const Target& a, const Target& b)
{
	return a.name == b.name && a.type == b.type
		&& a.signature == b.signature && a.sources == b.sources
		&& a.headers == b.headers && a.resources == b.resources
		&& a.libraries == b.libraries && a.includePaths == b.includePaths
		&& a.settings == b.settings
		&& a.configurationSettings == b.configurationSettings;
}


bool
operator==(const Scheme& a, const Scheme& b)
{
	return a.name == b.name && a.targetName == b.targetName
		&& a.configurationName == b.configurationName
		&& a.arguments == b.arguments;
}


bool
operator==(const Group& a, const Group& b)
{
	return a.name == b.name && a.files == b.files && a.groups == b.groups;
}


bool
operator==(const Project& a, const Project& b)
{
	return a.name == b.name && a.directory == b.directory
		&& a.formatVersion == b.formatVersion
		&& a.configurations == b.configurations && a.targets == b.targets
		&& a.schemes == b.schemes && a.rootGroup == b.rootGroup;
}


} // namespace HaikuCode
