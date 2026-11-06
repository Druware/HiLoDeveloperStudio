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
	static	bool		Validate(const Target& target, std::string& error);

			std::string	Generate(const Project& project,
							const Target& target,
							const Configuration& configuration) const;
};


} // namespace HiLo


#endif // MAKEFILE_GENERATOR_H
