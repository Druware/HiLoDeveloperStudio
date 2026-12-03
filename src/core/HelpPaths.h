/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HELP_PATHS_H
#define HELP_PATHS_H


#include <string>
#include <vector>


namespace HiLo {


// The places where Help > HiLo Help looks for the user guide, in the
// order they are tried:
//	<systemDocumentationDirectory>/packages/hilo/user-guide.md
//	<userNonPackagedDocumentationDirectory>/hilo/user-guide.md
//	<executableDirectory>/../docs/user-guide.md (a source checkout, whose
//		binary is in objects.<arch>-<compiler>-<mode>/)
//	<executableDirectory>/../../docs/user-guide.md (HiLo building itself:
//		build/<target>-<configuration>/)
//	<executableDirectory>/docs/user-guide.md
// An empty directory skips its entries, a directory that ends with a slash
// gets no second one, and each path is listed once.
std::vector<std::string> HelpSearchPaths(
	const std::string& systemDocumentationDirectory,
	const std::string& userNonPackagedDocumentationDirectory,
	const std::string& executableDirectory);


} // namespace HiLo


#endif // HELP_PATHS_H
