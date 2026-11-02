/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BUILD_PLANNER_H
#define BUILD_PLANNER_H


#include <string>
#include <vector>

#include "Project.h"


namespace HaikuCode {


enum class BuildAction {
	Build,
	Clean
};


struct Command {
	std::string		workingDirectory;
	std::vector<std::string> arguments;
};


class BuildPlanner {
public:
	static	std::string	BuildDirectory(const Project& project,
							const Target& target,
							const Configuration& configuration);
	static	std::string	ProductPath(const Project& project,
							const Target& target,
							const Configuration& configuration);

			bool		Prepare(const Project& project,
							const Scheme& scheme,
							std::string& error) const;
			// {buildDirectory, {"make", "-j<N>", "-f", "Makefile",
			// "all" | "clean"}} with N the number of online processors
			// (at least 1).
			Command		MakeCommand(const Project& project,
							const Scheme& scheme,
							BuildAction action) const;
			Command		RunCommand(const Project& project,
							const Scheme& scheme) const;
};


} // namespace HaikuCode


#endif // BUILD_PLANNER_H
