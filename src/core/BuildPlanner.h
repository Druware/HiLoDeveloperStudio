/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BUILD_PLANNER_H
#define BUILD_PLANNER_H


#include <string>
#include <vector>

#include "Project.h"


namespace HiLo {


enum class BuildAction {
	Build,
	Clean
};


struct Command {
	std::string		workingDirectory;
	std::vector<std::string> arguments;
	// Set on top of the inherited environment, in order. The initializer
	// lets Command{directory, {arguments...}} leave it out without a
	// -Wmissing-field-initializers warning.
	std::vector<EnvironmentVariable> environment = {};
};


// One build of a plan: Prepare(), MakeCommand() and BuildDirectory() take
// this scheme and action.
struct BuildStep {
	// The requested scheme for its own target; for a dependency, a copy
	// that names the dependency and builds it in the requested action's
	// configuration.
	Scheme			scheme;
	// The requested action for the scheme's own target, else Build.
	SchemeAction	action;
};


// The configuration of each call is the scheme's for the given
// SchemeAction (Scheme::ConfigurationName()): Run, Debug and Test build
// their own configuration before they start the product, and Clean cleans
// Build's.
//
// A target with a jamTarget is built by jam instead: Build runs
// "jam -q -j<N> <jamTarget>" in the project directory, which is then also
// its build directory (the directory the compiler's relative paths are
// relative to), and no Makefile is written. Jam cannot clean one target and
// its product is somewhere in the Haiku tree's generated directory, so
// Prepare() refuses Clean, Run, Debug and Test for it.
class BuildPlanner {
public:
			// The directory the build runs in.
	static	std::string	BuildDirectory(const Project& project,
							const Target& target,
							const Configuration& configuration);
	static	std::string	ProductPath(const Project& project,
							const Target& target,
							const Configuration& configuration);
								// The product in the build directory.
			// The scheme's working directory as an absolute path: the
			// project directory when it is empty, else the directory
			// itself when it begins with '/', else relative to the project
			// directory.
	static	std::string	WorkingDirectory(const Project& project,
							const Scheme& scheme);

			// Checks that the scheme's target and configuration exist and
			// the target can be built, and writes its Makefile to the build
			// directory when it changed. False with the reason in error.
			bool		Prepare(const Project& project,
							const Scheme& scheme, SchemeAction action,
							std::string& error,
							BuildAction buildAction
								= BuildAction::Build) const;
			// The steps that build the scheme's target after the targets it
			// depends on (DependencyOrder()), each Prepare()d before this
			// returns, so that no step starts unless all can. Clean plans
			// the scheme's own target only. False with the reason in error,
			// such as "dependency cycle: A -> B -> A".
			bool		Plan(const Project& project, const Scheme& scheme,
							SchemeAction action,
							std::vector<BuildStep>& steps,
							std::string& error,
							BuildAction buildAction
								= BuildAction::Build) const;
			// {buildDirectory, {"make", "-j<N>", "-f", "Makefile",
			// "all" | "clean"}} with N the number of online processors
			// (at least 1); {projectDirectory, {"jam", "-q", "-j<N>",
			// jamTarget}} for a target built by jam.
			Command		MakeCommand(const Project& project,
							const Scheme& scheme, SchemeAction action,
							BuildAction buildAction) const;
			// The product of action's configuration (Run or Debug) with
			// the scheme's arguments, environment and working directory.
			// The product path is absolute, as the project directory is.
			Command		RunCommand(const Project& project,
							const Scheme& scheme,
							SchemeAction action = SchemeAction::Run) const;
};


} // namespace HiLo


#endif // BUILD_PLANNER_H
