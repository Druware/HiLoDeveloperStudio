/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef COMPILATION_DATABASE_H
#define COMPILATION_DATABASE_H


#include <string>

#include "Project.h"


namespace HiLo {


// A JSON compilation database, the file clangd reads to know how each
// source is compiled. It holds the flags of the Makefiles HiLo generates
// (MakefileGenerator), with the project's directories made absolute.


// <project directory>/build/compile_commands.json: clangd looks for the
// file in the directories above a source and in their "build"
// subdirectories, and build/ is where HiLo builds anyway.
std::string		CompilationDatabasePath(const Project& project);

// One entry per C and C++ source (.c, .cpp, .cc, .cxx) of the targets built
// with a generated Makefile, in the order of the targets and of their
// sources; targets built by jam are left out, since only jam knows their
// flags. A source of several targets is listed once, with the first
// target's flags. An entry has the target's build directory in
// configuration (BuildPlanner::BuildDirectory()) as "directory", the
// source's absolute path as "file", and as "arguments" the compiler (the
// CC or CXX setting, else gcc or g++), "-std=c++17" for C++, -O, -g,
// -fPIC, -D and -I as the Makefile has them, the words of CFLAGS or
// CXXFLAGS, "-c" and the file. A configuration the project does not have
// adds no settings of its own. The text ends with a line end.
std::string		GenerateCompilationDatabase(const Project& project,
					const std::string& configurationName);

// Writes GenerateCompilationDatabase() to CompilationDatabasePath(),
// creating the build directory when needed, unless the file holds that
// text already. changed, when not nullptr, tells whether it was written.
// False with the reason when it cannot be written.
bool			WriteCompilationDatabase(const Project& project,
					const std::string& configurationName,
					std::string& error, bool* changed = nullptr);


} // namespace HiLo


#endif // COMPILATION_DATABASE_H
