/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HELP_PATHS_H
#define HELP_PATHS_H


#include <string>
#include <vector>


namespace HaikuCode {


// The places where Help > HaikuCode Help looks for the user guide, in the
// order they are tried:
//	<systemDocumentationDirectory>/packages/haikucode/user-guide.md
//	<userNonPackagedDocumentationDirectory>/haikucode/user-guide.md
//	<executableDirectory>/../docs/user-guide.md (a source checkout, whose
//		binary is in objects.<arch>-<compiler>-<mode>/)
//	<executableDirectory>/docs/user-guide.md
// An empty directory skips its entries, a directory that ends with a slash
// gets no second one, and each path is listed once.
std::vector<std::string> HelpSearchPaths(
	const std::string& systemDocumentationDirectory,
	const std::string& userNonPackagedDocumentationDirectory,
	const std::string& executableDirectory);


} // namespace HaikuCode


#endif // HELP_PATHS_H
