/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SKILLS_TEST_H
#define CHAT_SKILLS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatSkillsTest : public CppUnit::TestCase {
public:
								ChatSkillsTest(std::string name = "");

			void				TestNames();
			void				TestParse();
			void				TestParseErrors();
			void				TestLoad();
			void				TestPromptAndResults();
			void				TestTool();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_SKILLS_TEST_H
