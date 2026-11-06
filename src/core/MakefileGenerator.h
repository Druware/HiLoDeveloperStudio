/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MAKEFILE_GENERATOR_H
#define MAKEFILE_GENERATOR_H


#include <string>

#include "Project.h"


namespace HiLo {


// Objects are placed in a flat "objects/" directory and named after the
// source's basename, so two sources with the same basename in different
// directories would collide; Validate() rejects such targets.
class MakefileGenerator {
public:
	// Whether every source is C or C++ (.c, .cpp, .cc or .cxx) and no two
	// of them map to the same object file; false with the reason.
	static	bool		Validate(const Target& target, std::string& error);

			// The Makefile that builds the target in the configuration,
			// with the target's EffectiveSettings(); run it in the build
			// directory (BuildPlanner::BuildDirectory()).
			std::string	Generate(const Project& project,
							const Target& target,
							const Configuration& configuration) const;
};


} // namespace HiLo


#endif // MAKEFILE_GENERATOR_H
