/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GIT_STATUS_TEST_H
#define GIT_STATUS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class GitStatusTest : public CppUnit::TestCase {
public:
								GitStatusTest(std::string name = "");

			void				TestFullSample();
			void				TestInitialCommit();
			void				TestDetachedHead();
			void				TestEmptyOutput();
			void				TestPathWithSpaces();
			void				TestRenameEntry();
			void				TestRenameWithoutTab();
			void				TestUnmergedEntry();
			void				TestUntrackedAndIgnored();
			void				TestQuotedPath();
			void				TestUnquoteGitPath();
			void				TestUnknownHeaderIgnored();
			void				TestMalformedLines();
			void				TestCarriageReturns();
			void				TestKindTable();
			void				TestChangeBadge();
			void				TestCommands();
			void				TestUpstreamGone();
			void				TestUpstreamWithCountsIsNotGone();
			void				TestNoUpstreamIsNotGone();
			void				TestUntrackedPathWithSpaces();
			void				TestRepositoryCommands();
			void				TestIgnorePattern();
			void				TestAddIgnorePattern();
			void				TestSshRemoteUrl();
			void				TestRemoteUrlCommand();
			void				TestPullRequestUrl();
			void				TestAskPassScript();
			void				TestAddGitPassword();
			void				TestAuthenticationFailed();

	static	CppUnit::Test*		suite();
};


#endif // GIT_STATUS_TEST_H
