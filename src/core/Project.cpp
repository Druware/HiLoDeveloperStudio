/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Project.h"

#include <algorithm>


namespace HiLo {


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


// The blanks the project file trims from values.
static const char* kBlanks = " \t\r";


static std::string
TrimBlanks(const std::string& text)
{
	size_t start = text.find_first_not_of(kBlanks);
	if (start == std::string::npos)
		return std::string();

	size_t end = text.find_last_not_of(kBlanks);
	return text.substr(start, end - start + 1);
}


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


bool
CanLaunch(TargetType type)
{
	switch (type) {
		case TargetType::SharedLibrary:
		case TargetType::StaticLibrary:
			return false;
		case TargetType::Application:
		case TargetType::CommandLineTool:
		case TargetType::UnitTest:
			break;
	}
	return true;
}


bool
IsEnvironmentVariableName(const std::string& name)
{
	if (name.empty() || (name[0] >= '0' && name[0] <= '9'))
		return false;

	for (char c : name) {
		bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
			|| (c >= '0' && c <= '9') || c == '_';
		if (!valid)
			return false;
	}
	return true;
}


bool
ParseEnvironmentVariable(const std::string& text,
	EnvironmentVariable& variable)
{
	size_t equals = text.find('=');
	if (equals == std::string::npos)
		return false;

	std::string name = TrimBlanks(text.substr(0, equals));
	if (!IsEnvironmentVariableName(name))
		return false;

	variable.name = name;
	variable.value = TrimBlanks(text.substr(equals + 1));
	return true;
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


const std::string&
Scheme::ConfigurationName(SchemeAction action) const
{
	const std::string* own = nullptr;
	switch (action) {
		case SchemeAction::Build:
			break;
		case SchemeAction::Run:
			own = &runConfigurationName;
			break;
		case SchemeAction::Debug:
			own = &debugConfigurationName;
			break;
		case SchemeAction::Test:
			own = &testConfigurationName;
			break;
	}
	if (own != nullptr && !own->empty())
		return *own;
	return configurationName;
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


// Appends target's dependency closure to order after a depth-first visit;
// stack holds the targets being visited. On failure, failedTarget and
// failedIndex name the innermost edge that failed.
static bool
VisitDependencies(const Project& project, const Target& target,
	std::vector<const Target*>& stack, std::vector<const Target*>& order,
	std::string& error, const Target*& failedTarget, size_t& failedIndex)
{
	if (std::find(order.begin(), order.end(), &target) != order.end())
		return true;

	std::vector<const Target*>::iterator onStack
		= std::find(stack.begin(), stack.end(), &target);
	if (onStack != stack.end()) {
		error = "dependency cycle: ";
		for (; onStack != stack.end(); onStack++)
			error += (*onStack)->name + " -> ";
		error += target.name;
		return false;
	}

	stack.push_back(&target);
	for (size_t i = 0; i < target.dependencies.size(); i++) {
		const std::string& name = target.dependencies[i];
		const Target* dependency = project.FindTarget(name);
		if (dependency == &target)
			error = "target '" + target.name + "' depends on itself";
		else if (dependency == nullptr) {
			error = "target '" + target.name + "' depends on unknown target '"
				+ name + "'";
		} else if (VisitDependencies(project, *dependency, stack, order,
				error, failedTarget, failedIndex)) {
			continue;
		}

		if (failedTarget == nullptr) {
			failedTarget = &target;
			failedIndex = i;
		}
		return false;
	}
	stack.pop_back();
	order.push_back(&target);
	return true;
}


bool
DependencyOrder(const Project& project, const std::string& targetName,
	std::vector<const Target*>& order, std::string& error)
{
	order.clear();
	const Target* target = project.FindTarget(targetName);
	if (target == nullptr) {
		error = "unknown target '" + targetName + "'";
		return false;
	}

	std::vector<const Target*> stack;
	const Target* failedTarget = nullptr;
	size_t failedIndex = 0;
	return VisitDependencies(project, *target, stack, order, error,
		failedTarget, failedIndex);
}


std::string
DependencyError(const Project& project, size_t* targetIndex,
	size_t* dependencyIndex)
{
	std::vector<const Target*> order;
	for (const Target& target : project.targets) {
		std::vector<const Target*> stack;
		std::string error;
		const Target* failedTarget = nullptr;
		size_t failedIndex = 0;
		if (VisitDependencies(project, target, stack, order, error,
				failedTarget, failedIndex)) {
			continue;
		}

		if (targetIndex != nullptr)
			*targetIndex = failedTarget - project.targets.data();
		if (dependencyIndex != nullptr)
			*dependencyIndex = failedIndex;
		return error;
	}
	return std::string();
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
		&& a.dependencies == b.dependencies && a.settings == b.settings
		&& a.configurationSettings == b.configurationSettings
		&& a.jamTarget == b.jamTarget;
}


bool
operator==(const EnvironmentVariable& a, const EnvironmentVariable& b)
{
	return a.name == b.name && a.value == b.value;
}


bool
operator==(const Scheme& a, const Scheme& b)
{
	return a.name == b.name && a.targetName == b.targetName
		&& a.configurationName == b.configurationName
		&& a.runConfigurationName == b.runConfigurationName
		&& a.debugConfigurationName == b.debugConfigurationName
		&& a.testConfigurationName == b.testConfigurationName
		&& a.arguments == b.arguments && a.environment == b.environment
		&& a.workingDirectory == b.workingDirectory;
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


} // namespace HiLo
