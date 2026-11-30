/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BuildPlanner.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

#include "MakefileGenerator.h"


namespace HiLo {


static std::string
BuildDirectoryFor(const Project& project, const std::string& targetName,
	const std::string& configurationName)
{
	return project.directory + "/build/" + targetName + "-"
		+ configurationName;
}


// Creates path and any missing parent directories, like "mkdir -p".
static bool
MakeDirectories(const std::string& path, std::string& error)
{
	size_t slash = path.find('/', 1);
	while (true) {
		std::string prefix = path.substr(0, slash);
		if (mkdir(prefix.c_str(), 0755) != 0 && errno != EEXIST) {
			error = "cannot create directory '" + prefix + "': "
				+ strerror(errno);
			return false;
		}
		if (slash == std::string::npos)
			break;
		slash = path.find('/', slash + 1);
	}

	struct stat status;
	if (stat(path.c_str(), &status) != 0 || !S_ISDIR(status.st_mode)) {
		error = "'" + path + "' is not a directory";
		return false;
	}
	return true;
}


static bool
ReadExistingFile(const std::string& path, std::string& text)
{
	FILE* file = fopen(path.c_str(), "rb");
	if (file == nullptr)
		return false;

	char buffer[4096];
	size_t bytesRead;
	while ((bytesRead = fread(buffer, 1, sizeof(buffer), file)) > 0)
		text.append(buffer, bytesRead);

	bool failed = ferror(file) != 0;
	fclose(file);
	return !failed;
}


static bool
WriteFile(const std::string& path, const std::string& text,
	std::string& error)
{
	FILE* file = fopen(path.c_str(), "wb");
	if (file == nullptr) {
		error = "cannot create '" + path + "': " + strerror(errno);
		return false;
	}

	bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
	int writeError = errno;
	if (fclose(file) != 0 && written) {
		written = false;
		writeError = errno;
	}
	if (!written) {
		error = "cannot write '" + path + "': " + strerror(writeError);
		return false;
	}
	return true;
}


static std::string
JobsArgument()
{
	long processors = sysconf(_SC_NPROCESSORS_ONLN);
	return "-j" + std::to_string(processors < 1 ? 1 : processors);
}


std::string
BuildPlanner::BuildDirectory(const Project& project, const Target& target,
	const Configuration& configuration)
{
	if (!target.jamTarget.empty())
		return project.directory;
	return BuildDirectoryFor(project, target.name, configuration.name);
}


std::string
BuildPlanner::ProductPath(const Project& project, const Target& target,
	const Configuration& configuration)
{
	return BuildDirectory(project, target, configuration) + "/"
		+ target.ProductName();
}


std::string
BuildPlanner::WorkingDirectory(const Project& project, const Scheme& scheme)
{
	const std::string& directory = scheme.workingDirectory;
	if (directory.empty())
		return project.directory;
	if (directory[0] == '/')
		return directory;
	return project.directory + "/" + directory;
}


bool
BuildPlanner::Prepare(const Project& project, const Scheme& scheme,
	SchemeAction action, std::string& error, BuildAction buildAction) const
{
	if (project.directory.empty()) {
		error = "the project has not been saved yet";
		return false;
	}

	const Target* target = project.FindTarget(scheme.targetName);
	if (target == nullptr) {
		error = "scheme '" + scheme.name + "' references unknown target '"
			+ scheme.targetName + "'";
		return false;
	}

	const std::string& configurationName = scheme.ConfigurationName(action);
	const Configuration* configuration
		= project.FindConfiguration(configurationName);
	if (configuration == nullptr) {
		error = "scheme '" + scheme.name
			+ "' references unknown configuration '" + configurationName
			+ "'";
		return false;
	}

	if (!target->jamTarget.empty()) {
		if (buildAction == BuildAction::Clean) {
			error = "target '" + target->name + "' is built by jam, which "
				"cannot clean a single target; jam rebuilds what has changed";
			return false;
		}
		if (action != SchemeAction::Build) {
			error = "target '" + target->name + "' is built by jam; Run, "
				"Debug and Test are not available for it, only Build";
			return false;
		}
		return true;
	}

	std::string validationError;
	if (!MakefileGenerator::Validate(*target, validationError)) {
		error = "target '" + target->name + "': " + validationError;
		return false;
	}

	std::string directory = BuildDirectory(project, *target, *configuration);
	if (!MakeDirectories(directory, error))
		return false;

	std::string makefile = MakefileGenerator().Generate(project, *target,
		*configuration);
	std::string path = directory + "/Makefile";
	std::string existing;
	if (ReadExistingFile(path, existing) && existing == makefile)
		return true;

	return WriteFile(path, makefile, error);
}


bool
BuildPlanner::Plan(const Project& project, const Scheme& scheme,
	SchemeAction action, std::vector<BuildStep>& steps, std::string& error,
	BuildAction buildAction) const
{
	steps.clear();
	std::vector<const Target*> order;
	if (buildAction == BuildAction::Build) {
		if (project.FindTarget(scheme.targetName) != nullptr
			&& !DependencyOrder(project, scheme.targetName, order, error)) {
			return false;
		}
		// The scheme's own target is the last; Prepare() reports it unknown.
		if (!order.empty())
			order.pop_back();
	}

	for (const Target* target : order) {
		Scheme dependency;
		dependency.name = scheme.name;
		dependency.targetName = target->name;
		dependency.configurationName = scheme.ConfigurationName(action);
		steps.push_back(BuildStep{dependency, SchemeAction::Build});
	}
	steps.push_back(BuildStep{scheme, action});

	for (const BuildStep& step : steps) {
		if (!Prepare(project, step.scheme, step.action, error, buildAction)) {
			steps.clear();
			return false;
		}
	}
	return true;
}


Command
BuildPlanner::MakeCommand(const Project& project, const Scheme& scheme,
	SchemeAction action, BuildAction buildAction) const
{
	Command command;
	const Target* target = project.FindTarget(scheme.targetName);
	if (target != nullptr && !target->jamTarget.empty()) {
		// Prepare() refuses to clean it.
		command.workingDirectory = project.directory;
		command.arguments = { "jam", "-q", JobsArgument(),
			target->jamTarget };
		return command;
	}

	command.workingDirectory = BuildDirectoryFor(project, scheme.targetName,
		scheme.ConfigurationName(action));
	command.arguments = { "make", JobsArgument(), "-f", "Makefile",
		buildAction == BuildAction::Build ? "all" : "clean" };
	return command;
}


// Returns a command without arguments when the scheme cannot be resolved;
// Prepare() reports the reason.
Command
BuildPlanner::RunCommand(const Project& project, const Scheme& scheme,
	SchemeAction action) const
{
	Command command;
	command.workingDirectory = WorkingDirectory(project, scheme);
	command.environment = scheme.environment;

	const Target* target = project.FindTarget(scheme.targetName);
	const Configuration* configuration
		= project.FindConfiguration(scheme.ConfigurationName(action));
	if (target == nullptr || configuration == nullptr)
		return command;

	command.arguments.push_back(ProductPath(project, *target,
		*configuration));
	command.arguments.insert(command.arguments.end(),
		scheme.arguments.begin(), scheme.arguments.end());
	return command;
}


} // namespace HiLo
