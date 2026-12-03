/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatInstructionsTest.h"

#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatInstructions.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static void
WriteFile(const std::string& path, const std::string& text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
}


ChatInstructionsTest::ChatInstructionsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatInstructionsTest::TestLoad()
{
	const std::string base = FreshDirectory("ChatInstructionsTest");
	CPPUNIT_ASSERT(!base.empty());
	const std::string user = base + "/user";
	const std::string project = base + "/project";
	mkdir(user.c_str(), 0755);
	mkdir(project.c_str(), 0755);

	std::vector<std::string> problems;
	CPPUNIT_ASSERT(LoadChatInstructions(user, project, problems).empty());
	CPPUNIT_ASSERT(LoadChatInstructions("", "", problems).empty());
	CPPUNIT_ASSERT(problems.empty());

	WriteFile(user + "/AGENTS.md", "\xEF\xBB\xBF\n  Be brief.\n\n");
	WriteFile(project + "/AGENTS.md", "# Rules\nUse tabs.\n");
	std::vector<ChatInstructions> files
		= LoadChatInstructions(user, project, problems);
	CPPUNIT_ASSERT(problems.empty());
	CPPUNIT_ASSERT_EQUAL((size_t)2, files.size());
	CPPUNIT_ASSERT_EQUAL(std::string("user"), files[0].scope);
	CPPUNIT_ASSERT_EQUAL(user + "/AGENTS.md", files[0].path);
	CPPUNIT_ASSERT_EQUAL(std::string("Be brief."), files[0].text);
	CPPUNIT_ASSERT_EQUAL(std::string("project"), files[1].scope);
	CPPUNIT_ASSERT_EQUAL(std::string("# Rules\nUse tabs."), files[1].text);
	CPPUNIT_ASSERT(!files[1].truncated);

	// White space only is no instructions; a directory is a problem.
	WriteFile(user + "/AGENTS.md", " \n\t\n");
	CPPUNIT_ASSERT_EQUAL(0, ::unlink((project + "/AGENTS.md").c_str()));
	mkdir((project + "/AGENTS.md").c_str(), 0755);
	CPPUNIT_ASSERT(LoadChatInstructions(user, project, problems).empty());
	CPPUNIT_ASSERT_EQUAL((size_t)1, problems.size());
	CPPUNIT_ASSERT(Contains(problems[0], "not a file"));
}


void
ChatInstructionsTest::TestTruncation()
{
	const std::string project = FreshDirectory("ChatInstructionsLong");
	CPPUNIT_ASSERT(!project.empty());
	const std::string line(99, 'x');
	std::string text;
	while (text.size() <= kMaxInstructionsBytes)
		text += line + "\n";
	WriteFile(project + "/AGENTS.md", text);

	std::vector<std::string> problems;
	std::vector<ChatInstructions> files
		= LoadChatInstructions("", project, problems);
	CPPUNIT_ASSERT_EQUAL((size_t)1, files.size());
	CPPUNIT_ASSERT(files[0].truncated);
	CPPUNIT_ASSERT(files[0].text.size() <= kMaxInstructionsBytes);
	CPPUNIT_ASSERT_EQUAL('x', files[0].text.back());
	// Whole lines of 100 bytes, without the last line end.
	CPPUNIT_ASSERT_EQUAL((size_t)99, files[0].text.size() % 100);
	CPPUNIT_ASSERT_EQUAL((size_t)1, problems.size());
	CPPUNIT_ASSERT(Contains(problems[0], "cut after"));
	CPPUNIT_ASSERT(Contains(ChatInstructionsPrompt(files), "[... cut after"));
}


void
ChatInstructionsTest::TestPrompt()
{
	CPPUNIT_ASSERT_EQUAL(std::string(), ChatInstructionsPrompt({}));

	ChatInstructions user;
	user.path = "/home/AGENTS.md";
	user.scope = "user";
	user.text = "Be brief.";
	ChatInstructions project;
	project.path = "/app/AGENTS.md";
	project.scope = "project";
	project.text = "Use tabs.";

	const std::string prompt = ChatInstructionsPrompt({ user, project });
	CPPUNIT_ASSERT_EQUAL((size_t)0, prompt.find("\n\n"));
	CPPUNIT_ASSERT(Contains(prompt, "AGENTS.md"));
	const size_t first = prompt.find("<instructions scope=\"user\" "
		"file=\"/home/AGENTS.md\">\nBe brief.\n</instructions>\n");
	const size_t second = prompt.find("<instructions scope=\"project\" "
		"file=\"/app/AGENTS.md\">\nUse tabs.\n</instructions>\n");
	CPPUNIT_ASSERT(first != std::string::npos);
	CPPUNIT_ASSERT(second != std::string::npos);
	CPPUNIT_ASSERT(first < second);
	CPPUNIT_ASSERT(!Contains(prompt, "cut after"));
}


CppUnit::Test*
ChatInstructionsTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("ChatInstructionsTest");
	suite->addTest(new CppUnit::TestCaller<ChatInstructionsTest>("Load",
		&ChatInstructionsTest::TestLoad));
	suite->addTest(new CppUnit::TestCaller<ChatInstructionsTest>(
		"Truncation", &ChatInstructionsTest::TestTruncation));
	suite->addTest(new CppUnit::TestCaller<ChatInstructionsTest>("Prompt",
		&ChatInstructionsTest::TestPrompt));
	return suite;
}
