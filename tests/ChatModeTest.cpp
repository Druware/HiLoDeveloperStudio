/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatModeTest.h"

#include <set>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatMode.h"
#include "ChatTools.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const ChatMode kModes[] = {
	ChatMode::Plan, ChatMode::Ask, ChatMode::Allow, ChatMode::Auto
};

static const ChatTool kReadOnlyTools[] = {
	ChatTool::ListFiles, ChatTool::ReadFile, ChatTool::SearchProject,
	ChatTool::BuildIssues, ChatTool::BuildOutput
};


ChatModeTest::ChatModeTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatModeTest::TestNames()
{
	CPPUNIT_ASSERT_EQUAL(std::string("plan"),
		std::string(ChatModeName(ChatMode::Plan)));
	CPPUNIT_ASSERT_EQUAL(std::string("ask"),
		std::string(ChatModeName(ChatMode::Ask)));
	CPPUNIT_ASSERT_EQUAL(std::string("allow"),
		std::string(ChatModeName(ChatMode::Allow)));
	CPPUNIT_ASSERT_EQUAL(std::string("auto"),
		std::string(ChatModeName(ChatMode::Auto)));

	for (ChatMode mode : kModes) {
		ChatMode parsed = mode == ChatMode::Plan ? ChatMode::Auto
			: ChatMode::Plan;
		CPPUNIT_ASSERT(ChatModeForName(ChatModeName(mode), parsed));
		CPPUNIT_ASSERT(parsed == mode);
	}

	// An unknown name leaves the mode as it was.
	ChatMode mode = ChatMode::Ask;
	CPPUNIT_ASSERT(!ChatModeForName("", mode));
	CPPUNIT_ASSERT(!ChatModeForName("Plan", mode));
	CPPUNIT_ASSERT(!ChatModeForName("yolo", mode));
	CPPUNIT_ASSERT(mode == ChatMode::Ask);

	// Today's behaviour is the default.
	CPPUNIT_ASSERT(kDefaultChatMode == ChatMode::Allow);
}


void
ChatModeTest::TestReadOnlyTools()
{
	for (ChatTool tool : kReadOnlyTools)
		CPPUNIT_ASSERT(IsReadOnlyChatTool(tool));
	CPPUNIT_ASSERT(!IsReadOnlyChatTool(ChatTool::Build));
	CPPUNIT_ASSERT(!IsReadOnlyChatTool(ChatTool::RunTests));
	CPPUNIT_ASSERT(!IsReadOnlyChatTool(ChatTool::ProposeChange));
	CPPUNIT_ASSERT(!IsReadOnlyChatTool(ChatTool::RunCommand));
	CPPUNIT_ASSERT(!IsReadOnlyChatTool(ChatTool::Unknown));
}


void
ChatModeTest::TestActions()
{
	// The read-only tools run at once in every mode.
	for (ChatMode mode : kModes) {
		for (ChatTool tool : kReadOnlyTools) {
			CPPUNIT_ASSERT(ChatCallActionFor(mode, tool)
				== ChatCallAction::Run);
		}
		// An unknown tool goes to the input check, which refuses it.
		CPPUNIT_ASSERT(ChatCallActionFor(mode, ChatTool::Unknown)
			== ChatCallAction::Run);
	}

	// Plan: nothing that builds or changes.
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Plan, ChatTool::Build)
		== ChatCallAction::Refuse);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Plan, ChatTool::RunTests)
		== ChatCallAction::Refuse);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Plan, ChatTool::ProposeChange)
		== ChatCallAction::Refuse);

	// Ask: every build, test run and change asks first.
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Ask, ChatTool::Build)
		== ChatCallAction::AskFirst);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Ask, ChatTool::RunTests)
		== ChatCallAction::AskFirst);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Ask, ChatTool::ProposeChange)
		== ChatCallAction::Review);

	// Allow: builds and tests run, changes are reviewed.
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Allow, ChatTool::Build)
		== ChatCallAction::Run);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Allow, ChatTool::RunTests)
		== ChatCallAction::Run);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Allow,
		ChatTool::ProposeChange) == ChatCallAction::Review);

	// Auto: nothing asks.
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Auto, ChatTool::Build)
		== ChatCallAction::Run);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Auto, ChatTool::RunTests)
		== ChatCallAction::Run);
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Auto, ChatTool::ProposeChange)
		== ChatCallAction::Apply);

	// A command is approved first in every mode but Auto, Plan included.
	for (ChatMode mode : { ChatMode::Plan, ChatMode::Ask, ChatMode::Allow }) {
		CPPUNIT_ASSERT(ChatCallActionFor(mode, ChatTool::RunCommand)
			== ChatCallAction::AskFirst);
	}
	CPPUNIT_ASSERT(ChatCallActionFor(ChatMode::Auto, ChatTool::RunCommand)
		== ChatCallAction::Run);
}


void
ChatModeTest::TestNotes()
{
	std::set<std::string> notes;
	for (ChatMode mode : kModes) {
		const std::string note = ChatModeNote(mode);
		CPPUNIT_ASSERT(Contains(note, "HaikuCode"));
		notes.insert(note);
	}
	CPPUNIT_ASSERT_EQUAL((size_t)4, notes.size());

	// Each note names its mode.
	CPPUNIT_ASSERT(Contains(ChatModeNote(ChatMode::Plan), "Plan mode"));
	CPPUNIT_ASSERT(Contains(ChatModeNote(ChatMode::Ask), "Ask mode"));
	CPPUNIT_ASSERT(Contains(ChatModeNote(ChatMode::Allow), "Allow mode"));
	CPPUNIT_ASSERT(Contains(ChatModeNote(ChatMode::Auto), "Auto mode"));

	// Plan names the tools it offers and those it refuses, and asks for a
	// plan.
	const std::string plan = ChatModeNote(ChatMode::Plan);
	for (ChatTool tool : kReadOnlyTools)
		CPPUNIT_ASSERT(Contains(plan, ChatToolName(tool)));
	CPPUNIT_ASSERT(Contains(plan, "build"));
	CPPUNIT_ASSERT(Contains(plan, "run_tests"));
	CPPUNIT_ASSERT(Contains(plan, "propose_change"));
	CPPUNIT_ASSERT(Contains(plan, "plan"));

	// Ask says that builds and tests are approved first; Auto that changes
	// are applied without review.
	CPPUNIT_ASSERT(Contains(ChatModeNote(ChatMode::Ask), "approve"));
	CPPUNIT_ASSERT(Contains(ChatModeNote(ChatMode::Auto), "without"));

	// Reading outside the project: Plan, Ask and Allow ask first, Auto does
	// not; each note says that it replaces the read_file description's
	// rule, and that the other tools stay inside the project.
	for (ChatMode mode : { ChatMode::Plan, ChatMode::Ask, ChatMode::Allow }) {
		const std::string note = ChatModeNote(mode);
		CPPUNIT_ASSERT_MESSAGE(note,
			Contains(note, "outside the project directory"));
		CPPUNIT_ASSERT_MESSAGE(note, Contains(note, "asked first"));
		CPPUNIT_ASSERT_MESSAGE(note, Contains(note, "propose_change"));
		CPPUNIT_ASSERT_MESSAGE(note,
			Contains(note, "This replaces what the read_file description"));
		CPPUNIT_ASSERT_MESSAGE(note, Contains(note, "This holds until"));
	}
	const std::string automatic = ChatModeNote(ChatMode::Auto);
	CPPUNIT_ASSERT(Contains(automatic, "outside the project directory"));
	CPPUNIT_ASSERT(Contains(automatic, "without asking"));
	CPPUNIT_ASSERT(!Contains(automatic, "asked first"));
	CPPUNIT_ASSERT(Contains(automatic, "propose_change"));
	CPPUNIT_ASSERT(Contains(automatic,
		"This replaces what the read_file description"));
	CPPUNIT_ASSERT(Contains(automatic, "This holds until"));
}


void
ChatModeTest::TestRefusalAndDenial()
{
	// The refusal names the tool and the mode, and what is offered
	// instead.
	for (ChatTool tool : { ChatTool::Build, ChatTool::RunTests,
			ChatTool::ProposeChange }) {
		const std::string refusal = ChatModeRefusal(tool);
		CPPUNIT_ASSERT(Contains(refusal, ChatToolName(tool)));
		CPPUNIT_ASSERT(Contains(refusal, "Plan mode"));
		CPPUNIT_ASSERT(Contains(refusal, "read_file"));
		CPPUNIT_ASSERT(Contains(refusal, "not run"));
	}

	CPPUNIT_ASSERT_EQUAL(std::string("The user denied this build."),
		ChatDeniedResult(ChatTool::Build, "build"));
	CPPUNIT_ASSERT_EQUAL(std::string("The user denied this clean."),
		ChatDeniedResult(ChatTool::Build, "clean"));
	CPPUNIT_ASSERT_EQUAL(std::string("The user denied this test run."),
		ChatDeniedResult(ChatTool::RunTests, ""));
	CPPUNIT_ASSERT_EQUAL(std::string("The user denied this command."),
		ChatDeniedResult(ChatTool::RunCommand, ""));

	// Every note names run_command and says that propose_change may change
	// files outside the project.
	for (ChatMode mode : { ChatMode::Plan, ChatMode::Ask, ChatMode::Allow,
			ChatMode::Auto }) {
		const std::string note = ChatModeNote(mode);
		CPPUNIT_ASSERT_MESSAGE(note, Contains(note, "run_command"));
		CPPUNIT_ASSERT_MESSAGE(note,
			Contains(note, "propose_change can"));
	}
}


void
ChatModeTest::TestOutsideReadPredicate()
{
	CPPUNIT_ASSERT(ChatModeAsksToReadOutside(ChatMode::Plan));
	CPPUNIT_ASSERT(ChatModeAsksToReadOutside(ChatMode::Ask));
	CPPUNIT_ASSERT(ChatModeAsksToReadOutside(ChatMode::Allow));
	CPPUNIT_ASSERT(!ChatModeAsksToReadOutside(ChatMode::Auto));
}


void
ChatModeTest::TestReadDeniedResult()
{
	const std::string result = ChatReadDeniedResult("/x/y");
	CPPUNIT_ASSERT(Contains(result, "/x/y"));
	CPPUNIT_ASSERT(Contains(result, "denied"));
	CPPUNIT_ASSERT(Contains(result, "outside the project directory"));
}


void
ChatModeTest::TestNoticeNotSentToModel()
{
	// The notice on LLM-generated code is shown in the navigator only: no
	// text that reaches the model holds it.
	const std::string notice = "cannot be committed to the Haiku core project";
	CPPUNIT_ASSERT(!Contains(ChatSystemPrompt("Sample", "/boot/home/Sample"),
		notice));
	for (ChatMode mode : kModes)
		CPPUNIT_ASSERT(!Contains(ChatModeNote(mode), notice));
	CPPUNIT_ASSERT(!Contains(ChatReadDeniedResult("/x/y"), notice));
	CPPUNIT_ASSERT(!Contains(ChatToolDefinitions().Serialize(), notice));
}


CppUnit::Test*
ChatModeTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatModeTest");
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>("Names",
		&ChatModeTest::TestNames));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>("ReadOnlyTools",
		&ChatModeTest::TestReadOnlyTools));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>("Actions",
		&ChatModeTest::TestActions));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>("Notes",
		&ChatModeTest::TestNotes));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>(
		"RefusalAndDenial", &ChatModeTest::TestRefusalAndDenial));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>(
		"OutsideReadPredicate", &ChatModeTest::TestOutsideReadPredicate));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>(
		"ReadDeniedResult", &ChatModeTest::TestReadDeniedResult));
	suite->addTest(new CppUnit::TestCaller<ChatModeTest>(
		"NoticeNotSentToModel", &ChatModeTest::TestNoticeNotSentToModel));
	return suite;
}
