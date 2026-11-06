/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_TOOLS_TEST_H
#define CHAT_TOOLS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatToolsTest : public CppUnit::TestCase {
public:
								ChatToolsTest(std::string name = "");

			void				TestDefinitions();
			void				TestSystemPrompt();
			void				TestValidateInput();
			void				TestSafePaths();
			void				TestListFiles();
			void				TestReadFileRange();
			void				TestReadFileBadRange();
			void				TestReadFileTruncated();
			void				TestSearchResultText();
			void				TestIssuesText();
			void				TestIssuesTextWithoutFile();
			void				TestTailText();
			void				TestOutcomeTexts();
			void				TestProposalApplies();
			void				TestProposalNewFile();
			void				TestProposalFillsEmptyFile();
			void				TestProposalRejects();
			void				TestAllowedPaths();
			void				TestProposalListedPath();
			void				TestRunCommandInput();
			void				TestCommandTexts();
			void				TestProposalOutside();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_TOOLS_TEST_H
