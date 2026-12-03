/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSkillsTest.h"

#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatMode.h"
#include "ChatSkills.h"
#include "ChatTools.h"
#include "Json.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static void
WriteFile(const std::string& path, const std::string& text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
}


// Writes root/name/SKILL.md, creating the directories.
static void
WriteSkill(const std::string& root, const std::string& name,
	const std::string& text)
{
	mkdir(root.c_str(), 0755);
	mkdir((root + "/" + name).c_str(), 0755);
	WriteFile(root + "/" + name + "/SKILL.md", text);
}


ChatSkillsTest::ChatSkillsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatSkillsTest::TestNames()
{
	CPPUNIT_ASSERT(IsValidSkillName("haiku-review"));
	CPPUNIT_ASSERT(IsValidSkillName("a1"));
	CPPUNIT_ASSERT(IsValidSkillName(std::string(64, 'a')));
	CPPUNIT_ASSERT(!IsValidSkillName(std::string(65, 'a')));
	CPPUNIT_ASSERT(!IsValidSkillName(""));
	CPPUNIT_ASSERT(!IsValidSkillName("Review"));
	CPPUNIT_ASSERT(!IsValidSkillName("my skill"));
	CPPUNIT_ASSERT(!IsValidSkillName("-review"));
	CPPUNIT_ASSERT(!IsValidSkillName("review-"));
	CPPUNIT_ASSERT(!IsValidSkillName("a/b"));
}


void
ChatSkillsTest::TestParse()
{
	ChatSkill skill;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ParseSkill("---\n"
		"name: haiku-review\n"
		"description: Reviews a change.\n"
		"license: MIT\n"
		"---\n"
		"\n"
		"# Review\n"
		"Check the tabs.\n\n", "folder", skill, error));
	CPPUNIT_ASSERT_EQUAL(std::string("haiku-review"), skill.name);
	CPPUNIT_ASSERT_EQUAL(std::string("Reviews a change."), skill.description);
	CPPUNIT_ASSERT_EQUAL(std::string("# Review\nCheck the tabs."),
		skill.instructions);

	// A byte order mark, CRLF line ends, quotes and the name of the
	// directory.
	skill = ChatSkill();
	CPPUNIT_ASSERT_MESSAGE(error, ParseSkill("\xEF\xBB\xBF---\r\n"
		"description: \"Says \\\"hi\\\": loudly\"\r\n"
		"---\r\n"
		"Hi.\r\n", "greet", skill, error));
	CPPUNIT_ASSERT_EQUAL(std::string("greet"), skill.name);
	CPPUNIT_ASSERT_EQUAL(std::string("Says \"hi\": loudly"),
		skill.description);
	CPPUNIT_ASSERT_EQUAL(std::string("Hi."), skill.instructions);

	skill = ChatSkill();
	CPPUNIT_ASSERT_MESSAGE(error, ParseSkill("---\n"
		"name: 'it''s'\n"
		"description: >\n"
		"  Folds these\n"
		"  two lines.\n"
		"---\n", "x", skill, error) == false);
	CPPUNIT_ASSERT(Contains(error, "it's"));

	skill = ChatSkill();
	CPPUNIT_ASSERT_MESSAGE(error, ParseSkill("---\n"
		"name: folded\n"
		"description: >\n"
		"  Folds these\n"
		"\n"
		"  two lines.\n"
		"---\n", "x", skill, error));
	CPPUNIT_ASSERT_EQUAL(std::string("Folds these two lines."),
		skill.description);
	CPPUNIT_ASSERT_EQUAL(std::string(), skill.instructions);
}


void
ChatSkillsTest::TestParseErrors()
{
	ChatSkill skill;
	std::string error;
	CPPUNIT_ASSERT(!ParseSkill("# No front matter\n", "a", skill, error));
	CPPUNIT_ASSERT(Contains(error, "front matter"));
	CPPUNIT_ASSERT(!ParseSkill("---\nname: a\ndescription: b\n", "a", skill,
		error));
	CPPUNIT_ASSERT(Contains(error, "does not end"));
	CPPUNIT_ASSERT(!ParseSkill("---\nname: a\n---\n", "a", skill, error));
	CPPUNIT_ASSERT(Contains(error, "description"));
	CPPUNIT_ASSERT(!ParseSkill("---\ndescription: b\n---\n", "My Skill",
		skill, error));
	CPPUNIT_ASSERT(Contains(error, "My Skill"));
	CPPUNIT_ASSERT(!ParseSkill("---\nname: a\ndescription: "
		+ std::string(1025, 'x') + "\n---\n", "a", skill, error));
	CPPUNIT_ASSERT(Contains(error, "longer"));
	CPPUNIT_ASSERT(skill.name.empty());
}


void
ChatSkillsTest::TestLoad()
{
	const std::string base = FreshDirectory("ChatSkillsTest");
	CPPUNIT_ASSERT(!base.empty());
	const std::string user = base + "/user";
	const std::string project = base + "/project";
	mkdir(project.c_str(), 0755);
	mkdir((project + "/.hilo").c_str(), 0755);
	const std::string projectRoot = project + "/.hilo/skills";

	WriteSkill(user, "review", "---\nname: review\ndescription: The "
		"user's.\n---\nUser.\n");
	WriteSkill(user, "zeta", "---\ndescription: Last.\n---\n");
	WriteSkill(user, "broken", "No front matter.\n");
	mkdir((user + "/empty").c_str(), 0755);
	WriteSkill(projectRoot, "review", "---\nname: review\ndescription: "
		"The project's.\n---\nProject.\n");
	mkdir((projectRoot + "/review/scripts").c_str(), 0755);
	WriteFile(projectRoot + "/review/scripts/check.sh", "exit 0\n");
	WriteFile(projectRoot + "/review/REFERENCE.md", "More.\n");
	WriteFile(projectRoot + "/review/.hidden", "");

	std::vector<SkillRoot> roots = { { user, "user" } };
	for (const SkillRoot& root : ProjectSkillRoots(project))
		roots.push_back(root);
	CPPUNIT_ASSERT_EQUAL((size_t)3, roots.size());
	CPPUNIT_ASSERT_EQUAL(project + "/.claude/skills", roots[1].directory);
	CPPUNIT_ASSERT_EQUAL(projectRoot, roots[2].directory);
	CPPUNIT_ASSERT(ProjectSkillRoots("").empty());

	std::vector<std::string> problems;
	std::vector<ChatSkill> skills = LoadSkills(roots, problems);
	CPPUNIT_ASSERT_EQUAL((size_t)2, skills.size());
	CPPUNIT_ASSERT_EQUAL(std::string("review"), skills[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("The project's."),
		skills[0].description);
	CPPUNIT_ASSERT_EQUAL(std::string("Project."), skills[0].instructions);
	CPPUNIT_ASSERT_EQUAL(projectRoot + "/review", skills[0].directory);
	CPPUNIT_ASSERT_EQUAL((size_t)2, skills[0].files.size());
	CPPUNIT_ASSERT_EQUAL(std::string("REFERENCE.md"), skills[0].files[0]);
	CPPUNIT_ASSERT_EQUAL(std::string("scripts/check.sh"),
		skills[0].files[1]);
	CPPUNIT_ASSERT_EQUAL(std::string("zeta"), skills[1].name);
	CPPUNIT_ASSERT(skills[1].files.empty());

	CPPUNIT_ASSERT_EQUAL((size_t)1, problems.size());
	CPPUNIT_ASSERT(Contains(problems[0], "broken/SKILL.md"));
	CPPUNIT_ASSERT(Contains(problems[0], "front matter"));

	CPPUNIT_ASSERT(FindSkill(skills, "zeta") == &skills[1]);
	CPPUNIT_ASSERT(FindSkill(skills, "nothing") == nullptr);
}


void
ChatSkillsTest::TestPromptAndResults()
{
	CPPUNIT_ASSERT_EQUAL(std::string(), ChatSkillsPrompt({}));

	ChatSkill review;
	review.name = "review";
	review.description = "Reviews a change.";
	review.instructions = "Check the tabs.";
	review.directory = "/skills/review";
	review.files = { "scripts/check.sh" };
	ChatSkill plain;
	plain.name = "plain";
	plain.description = "Nothing more.";
	plain.directory = "/skills/plain";
	const std::vector<ChatSkill> skills = { plain, review };

	const std::string prompt = ChatSkillsPrompt(skills);
	CPPUNIT_ASSERT_EQUAL((size_t)0, prompt.find("\n\n"));
	CPPUNIT_ASSERT(Contains(prompt, "use_skill"));
	CPPUNIT_ASSERT(Contains(prompt,
		"- plain: Nothing more.\n- review: Reviews a change.\n"));

	std::string result = UseSkillResult(review);
	CPPUNIT_ASSERT(Contains(result, "/skills/review/SKILL.md"));
	CPPUNIT_ASSERT(Contains(result, "Check the tabs."));
	CPPUNIT_ASSERT(Contains(result, "/skills/review/scripts/check.sh\n"));

	result = UseSkillResult(plain);
	CPPUNIT_ASSERT(Contains(result, "no instructions besides"));
	CPPUNIT_ASSERT(Contains(result, "no other files"));

	CPPUNIT_ASSERT_EQUAL(std::string("There is no skill \"x\". The skills "
		"are: plain, review."), UnknownSkillResult("x", skills));
	CPPUNIT_ASSERT(Contains(UnknownSkillResult("x", {}), "no skills"));
}


void
ChatSkillsTest::TestTool()
{
	const JsonValue plain = ChatToolDefinitions();
	const JsonValue withSkills = ChatToolDefinitions(true);
	CPPUNIT_ASSERT_EQUAL(plain.Size() + 1, withSkills.Size());
	const JsonValue& tool = withSkills.At(withSkills.Size() - 1);
	CPPUNIT_ASSERT_EQUAL(std::string("use_skill"), tool.StringAt("name"));
	CPPUNIT_ASSERT(ChatToolForName("use_skill") == ChatTool::UseSkill);
	CPPUNIT_ASSERT_EQUAL(std::string("use_skill"),
		std::string(ChatToolName(ChatTool::UseSkill)));

	std::string error;
	JsonValue input;
	CPPUNIT_ASSERT(ParseJson("{\"name\": \"review\"}", input, error));
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::UseSkill, input, error));
	CPPUNIT_ASSERT(ParseJson("{}", input, error));
	CPPUNIT_ASSERT(!ValidateToolInput(ChatTool::UseSkill, input, error));
	CPPUNIT_ASSERT(ParseJson("{\"name\": 1}", input, error));
	CPPUNIT_ASSERT(!ValidateToolInput(ChatTool::UseSkill, input, error));

	// It changes nothing, so it runs in every mode, Plan included.
	CPPUNIT_ASSERT(IsReadOnlyChatTool(ChatTool::UseSkill));
	for (ChatMode mode : { ChatMode::Plan, ChatMode::Ask, ChatMode::Allow,
			ChatMode::Auto }) {
		CPPUNIT_ASSERT(ChatCallActionFor(mode, ChatTool::UseSkill)
			== ChatCallAction::Run);
	}
}


CppUnit::Test*
ChatSkillsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatSkillsTest");
	suite->addTest(new CppUnit::TestCaller<ChatSkillsTest>("Names",
		&ChatSkillsTest::TestNames));
	suite->addTest(new CppUnit::TestCaller<ChatSkillsTest>("Parse",
		&ChatSkillsTest::TestParse));
	suite->addTest(new CppUnit::TestCaller<ChatSkillsTest>("ParseErrors",
		&ChatSkillsTest::TestParseErrors));
	suite->addTest(new CppUnit::TestCaller<ChatSkillsTest>("Load",
		&ChatSkillsTest::TestLoad));
	suite->addTest(new CppUnit::TestCaller<ChatSkillsTest>(
		"PromptAndResults", &ChatSkillsTest::TestPromptAndResults));
	suite->addTest(new CppUnit::TestCaller<ChatSkillsTest>("Tool",
		&ChatSkillsTest::TestTool));
	return suite;
}
