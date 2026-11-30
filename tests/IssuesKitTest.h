/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ISSUES_KIT_TEST_H
#define ISSUES_KIT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// The vendored I Have Issues kit (third_party/ihaveissues) on the
// project's own HaikuCode.issues, the document the issues editor edits.
class IssuesKitTest : public CppUnit::TestCase {
public:
								IssuesKitTest(std::string name = "");

			void				TestRoundTripsProjectIssues();
			void				TestRefusesNonIssuesJson();

	static	CppUnit::Test*		suite();
};


#endif // ISSUES_KIT_TEST_H
