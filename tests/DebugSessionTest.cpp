/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugSessionTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "DebugSession.h"
#include "TestPrinters.h"


using namespace HaikuCode;


static const char* kMainFile = "/boot/home/Sources/stubborn/src/main.cpp";

// A recorded gdb 17.2 session on Haiku: break at main, run, list frames and
// variables, step over and exit.
static const char* kTranscript[] = {
	"=thread-group-added,id=\"i1\"",
	"(gdb) ",
	"^done",
	"(gdb) ",
	"^done,bkpt={number=\"1\",type=\"breakpoint\",disp=\"keep\","
		"enabled=\"y\",addr=\"0x0000000000000879\",func=\"main()\","
		"file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"thread-groups=[\"i1\"],times=\"0\",original-location=\"main\"}",
	"(gdb) ",
	"=thread-group-started,id=\"i1\",pid=\"256353\"",
	"=library-loaded,id=\"commpage\",target-name=\"commpage\","
		"host-name=\"commpage\",symbols-loaded=\"0\",thread-group=\"i1\","
		"ranges=[{from=\"0x00007ffffd7f2000\",to=\"0x00007ffffd7fa000\"}]",
	"^running",
	"*running,thread-id=\"all\"",
	"(gdb) ",
	"~\"\\n\"",
	"~\"Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\\n\"",
	"*stopped,reason=\"breakpoint-hit\",disp=\"keep\",bkptno=\"1\","
		"frame={addr=\"0x0000000000600879\",func=\"main\",args=[],"
		"file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"",
	"(gdb) ",
	"^done,stack=[frame={level=\"0\",addr=\"0x0000000000600879\","
		"func=\"main\",file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"arch=\"i386:x86-64\"}]",
	"(gdb) ",
	"^done,variables=[]",
	"(gdb) ",
	"^running",
	"*running,thread-id=\"all\"",
	"(gdb) ",
	"stubborn: ignoring SIGTERM",
	"*stopped,reason=\"end-stepping-range\",frame={"
		"addr=\"0x000000000060087e\",func=\"main\",args=[],"
		"file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"9\","
		"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"",
	"(gdb) ",
	"^exit"
};


static const char*
KindName(DebugEvent::Kind kind)
{
	switch (kind) {
		case DebugEvent::Kind::StateChanged:
			return "StateChanged";
		case DebugEvent::Kind::StoppedAt:
			return "StoppedAt";
		case DebugEvent::Kind::BreakpointSet:
			return "BreakpointSet";
		case DebugEvent::Kind::BreakpointDeleted:
			return "BreakpointDeleted";
		case DebugEvent::Kind::Frames:
			return "Frames";
		case DebugEvent::Kind::Variables:
			return "Variables";
		case DebugEvent::Kind::Console:
			return "Console";
		case DebugEvent::Kind::TargetOutput:
			return "TargetOutput";
		case DebugEvent::Kind::Error:
			return "Error";
		case DebugEvent::Kind::Exited:
			return "Exited";
	}
	return "?";
}


static std::vector<DebugEvent>
Feed(DebugSession& session, const std::vector<std::string>& lines)
{
	std::vector<DebugEvent> events;
	for (const std::string& line : lines) {
		std::vector<DebugEvent> lineEvents = session.HandleLine(line);
		events.insert(events.end(), lineEvents.begin(), lineEvents.end());
	}
	return events;
}


static std::string
Kinds(const std::vector<DebugEvent>& events, bool includeOutput)
{
	std::string kinds;
	for (const DebugEvent& event : events) {
		if (!includeOutput && (event.kind == DebugEvent::Kind::Console
				|| event.kind == DebugEvent::Kind::TargetOutput))
			continue;
		kinds += std::string(kinds.empty() ? "" : " ")
			+ KindName(event.kind);
	}
	return kinds;
}


DebugSessionTest::DebugSessionTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
DebugSessionTest::TestRecordedTranscript()
{
	DebugSession session;
	CPPUNIT_ASSERT_EQUAL(DebugState::Idle, session.State());
	std::vector<DebugEvent> events = Feed(session, std::vector<std::string>(
		std::begin(kTranscript), std::end(kTranscript)));

	CPPUNIT_ASSERT_EQUAL(std::string("BreakpointSet StateChanged StoppedAt "
		"Frames Variables StateChanged StoppedAt Exited"),
		Kinds(events, false));
	CPPUNIT_ASSERT_EQUAL(std::string("BreakpointSet StateChanged Console "
		"Console StoppedAt Frames Variables StateChanged TargetOutput "
		"StoppedAt Exited"),
		Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(DebugState::Exited, session.State());

	CPPUNIT_ASSERT_EQUAL(1, events[0].breakpoint.number);
	CPPUNIT_ASSERT_EQUAL(std::string(kMainFile), events[0].breakpoint.file);
	CPPUNIT_ASSERT_EQUAL(8, events[0].breakpoint.line);
	CPPUNIT_ASSERT_EQUAL(DebugState::Running, events[1].state);
	CPPUNIT_ASSERT_EQUAL(std::string("Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\n"),
		events[3].text);
	CPPUNIT_ASSERT_EQUAL(std::string("breakpoint-hit"), events[4].reason);
	CPPUNIT_ASSERT_EQUAL(std::string("main"), events[4].frame.function);
	CPPUNIT_ASSERT_EQUAL(std::string(kMainFile), events[4].frame.file);
	CPPUNIT_ASSERT_EQUAL(8, events[4].frame.line);
	CPPUNIT_ASSERT_EQUAL(std::string("0x0000000000600879"),
		events[4].frame.address);
	CPPUNIT_ASSERT_EQUAL(size_t(1), events[5].frames.size());
	CPPUNIT_ASSERT_EQUAL(0, events[5].frames[0].level);
	CPPUNIT_ASSERT_EQUAL(std::string("main"), events[5].frames[0].function);
	CPPUNIT_ASSERT_EQUAL(8, events[5].frames[0].line);
	CPPUNIT_ASSERT(events[6].variables.empty());
	CPPUNIT_ASSERT_EQUAL(DebugState::Running, events[7].state);
	CPPUNIT_ASSERT_EQUAL(std::string("stubborn: ignoring SIGTERM"),
		events[8].text);
	CPPUNIT_ASSERT_EQUAL(std::string("end-stepping-range"), events[9].reason);
	CPPUNIT_ASSERT_EQUAL(9, events[9].frame.line);
	CPPUNIT_ASSERT_EQUAL(0, events[10].exitCode);

	CPPUNIT_ASSERT_EQUAL(size_t(1), session.Breakpoints().size());
	CPPUNIT_ASSERT_EQUAL(size_t(1), session.Frames().size());
	CPPUNIT_ASSERT(session.Variables().empty());
}


void
DebugSessionTest::TestStatesFramesAndVariables()
{
	DebugSession session;
	std::vector<DebugEvent> events = Feed(session, {
		"*running,thread-id=\"all\"",
		"*stopped,reason=\"signal-received\",signal-name=\"SIGSEGV\","
			"frame={addr=\"0x10\",func=\"??\",args=[]},thread-id=\"1\"",
		"^done,stack=[frame={level=\"0\",addr=\"0x0000000000600879\","
			"func=\"main\",file=\"main.cpp\",fullname=\"/x/main.cpp\","
			"line=\"8\"},frame={level=\"1\",addr=\"0x1\",func=\"_start\"}]",
		"^done,variables=[{name=\"x\",type=\"int\",value=\"1\"},"
			"{name=\"p\",type=\"char *\",value=\"0x0\"},"
			"{name=\"s\",type=\"Settings\"}]"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("StateChanged StoppedAt Frames Variables"),
		Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(DebugState::Stopped, session.State());

	CPPUNIT_ASSERT_EQUAL(std::string("signal-received"), events[1].reason);
	CPPUNIT_ASSERT_EQUAL(std::string("SIGSEGV"), events[1].text);
	CPPUNIT_ASSERT_EQUAL(std::string("??"), events[1].frame.function);
	CPPUNIT_ASSERT_EQUAL(std::string(""), events[1].frame.file);
	CPPUNIT_ASSERT_EQUAL(0, events[1].frame.line);

	const std::vector<StackFrame>& frames = session.Frames();
	CPPUNIT_ASSERT_EQUAL(size_t(2), frames.size());
	CPPUNIT_ASSERT_EQUAL(std::string("/x/main.cpp"), frames[0].file);
	CPPUNIT_ASSERT_EQUAL(1, frames[1].level);
	CPPUNIT_ASSERT_EQUAL(std::string("_start"), frames[1].function);
	CPPUNIT_ASSERT_EQUAL(std::string(""), frames[1].file);
	CPPUNIT_ASSERT_EQUAL(std::string("0x1"), frames[1].address);

	const std::vector<Variable>& variables = session.Variables();
	CPPUNIT_ASSERT_EQUAL(size_t(3), variables.size());
	CPPUNIT_ASSERT_EQUAL(std::string("x"), variables[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("1"), variables[0].value);
	CPPUNIT_ASSERT_EQUAL(std::string("char *"), variables[1].type);
	CPPUNIT_ASSERT_EQUAL(std::string("Settings"), variables[2].type);
	CPPUNIT_ASSERT_EQUAL(std::string(""), variables[2].value);
}


void
DebugSessionTest::TestExitsAndErrors()
{
	DebugSession session;
	std::vector<DebugEvent> events = Feed(session, {
		"^running",
		"*stopped,reason=\"exited\",exit-code=\"011\"",
		"=thread-group-exited,id=\"i1\",exit-code=\"011\"",
		"^error,msg=\"No symbol \\\"foo\\\" in current context.\"",
		"^exit"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("StateChanged Exited Error"),
		Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(DebugState::Exited, session.State());
	CPPUNIT_ASSERT_EQUAL(9, events[1].exitCode);
	CPPUNIT_ASSERT_EQUAL(
		std::string("No symbol \"foo\" in current context."),
		events[2].text);

	DebugSession signalled;
	events = Feed(signalled, {
		"*running,thread-id=\"all\"",
		"*stopped,reason=\"exited-signalled\",signal-name=\"SIGKILL\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("StateChanged Exited"),
		Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(-1, events[1].exitCode);
	CPPUNIT_ASSERT_EQUAL(std::string("SIGKILL"), events[1].text);

	DebugSession groupExit;
	events = Feed(groupExit, {
		"=thread-group-exited,id=\"i1\",exit-code=\"0377\"",
		"=thread-group-exited,id=\"i1\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Exited"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(255, events[0].exitCode);

	// A new run reports its own exit.
	events = Feed(groupExit, { "^running",
		"*stopped,reason=\"exited-normally\"", "^exit" });
	CPPUNIT_ASSERT_EQUAL(std::string("StateChanged Exited"),
		Kinds(events, true));
}


void
DebugSessionTest::TestBreakpointNotifications()
{
	DebugSession session;
	std::vector<DebugEvent> events = Feed(session, {
		"=breakpoint-created,bkpt={number=\"2\",type=\"breakpoint\","
			"file=\"a.cpp\",fullname=\"/x/a.cpp\",line=\"3\"}",
		"^done,bkpt={number=\"3\",file=\"b.cpp\",line=\"7\"}",
		"=breakpoint-modified,bkpt={number=\"2\",fullname=\"/x/a.cpp\","
			"line=\"4\",times=\"1\"}",
		"=breakpoint-deleted,id=\"3\"",
		"=breakpoint-deleted,id=\"9\"",
		"(gdb) ",
		"=thread-created,id=\"1\",group-id=\"i1\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("BreakpointSet BreakpointSet "
		"BreakpointDeleted BreakpointDeleted"),
		Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(std::string("/x/a.cpp"), events[0].breakpoint.file);
	CPPUNIT_ASSERT_EQUAL(std::string("b.cpp"), events[1].breakpoint.file);
	CPPUNIT_ASSERT_EQUAL(3, events[2].breakpoint.number);
	CPPUNIT_ASSERT_EQUAL(7, events[2].breakpoint.line);
	CPPUNIT_ASSERT_EQUAL(9, events[3].breakpoint.number);

	const std::vector<Breakpoint>& breakpoints = session.Breakpoints();
	CPPUNIT_ASSERT_EQUAL(size_t(1), breakpoints.size());
	CPPUNIT_ASSERT_EQUAL(2, breakpoints[0].number);
	CPPUNIT_ASSERT_EQUAL(4, breakpoints[0].line);
}


void
DebugSessionTest::TestCommands()
{
	Command launch = DebugSession::LaunchCommand("/bin/gdb",
		"/x/build/App-Debug/App", { "--flag", "two words" }, "/x");
	CPPUNIT_ASSERT_EQUAL(std::string("/x"), launch.workingDirectory);
	CPPUNIT_ASSERT(launch.arguments == (std::vector<std::string>{ "/bin/gdb",
		"--interpreter=mi2", "-q", "--args", "/x/build/App-Debug/App",
		"--flag", "two words" }));

	CPPUNIT_ASSERT(DebugSession::SetupCommands() == (std::vector<std::string>{
		"-gdb-set mi-async off", "-gdb-set confirm off" }));
	CPPUNIT_ASSERT_EQUAL(std::string("-break-insert /x/src/main.cpp:12"),
		DebugSession::BreakInsertCommand("/x/src/main.cpp", 12));
	CPPUNIT_ASSERT_EQUAL(std::string("-break-insert \"/x/My App/main.cpp:3\""),
		DebugSession::BreakInsertCommand("/x/My App/main.cpp", 3));
	CPPUNIT_ASSERT_EQUAL(std::string("-break-delete 4"),
		DebugSession::BreakDeleteCommand(4));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-run"),
		std::string(DebugSession::RunCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-continue"),
		std::string(DebugSession::ContinueCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-next"),
		std::string(DebugSession::StepOverCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-step"),
		std::string(DebugSession::StepIntoCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-finish"),
		std::string(DebugSession::StepOutCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-interrupt"),
		std::string(DebugSession::InterruptCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-stack-list-frames"),
		std::string(DebugSession::FramesCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-stack-list-variables --simple-values"),
		std::string(DebugSession::VariablesCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-stack-select-frame 2"),
		DebugSession::SelectFrameCommand(2));
	CPPUNIT_ASSERT_EQUAL(std::string("-gdb-exit"),
		std::string(DebugSession::ExitCommand()));
}


void
DebugSessionTest::TestInferiorPid()
{
	DebugSession session;
	CPPUNIT_ASSERT_EQUAL(0, session.InferiorPid());
	Feed(session, { "=thread-group-added,id=\"i1\"",
		"=thread-group-started,id=\"i1\",pid=\"256353\"",
		"*running,thread-id=\"all\"" });
	CPPUNIT_ASSERT_EQUAL(256353, session.InferiorPid());

	std::vector<DebugEvent> events = Feed(session, {
		"*stopped,reason=\"signal-received\",signal-name=\"SIGINT\","
			"frame={addr=\"0x1\",func=\"read\",args=[]},thread-id=\"1\"" });
	CPPUNIT_ASSERT_EQUAL(std::string("StoppedAt"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(std::string("SIGINT"), events[0].text);
	CPPUNIT_ASSERT_EQUAL(256353, session.InferiorPid());

	Feed(session, { "*running,thread-id=\"all\"",
		"*stopped,reason=\"exited-normally\"" });
	CPPUNIT_ASSERT_EQUAL(0, session.InferiorPid());

	Feed(session, { "=thread-group-started,id=\"i1\",pid=\"7\"" });
	CPPUNIT_ASSERT_EQUAL(7, session.InferiorPid());
	Feed(session, { "^exit" });
	CPPUNIT_ASSERT_EQUAL(0, session.InferiorPid());
}


CppUnit::Test*
DebugSessionTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("DebugSessionTest");
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"RecordedTranscript", &DebugSessionTest::TestRecordedTranscript));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"StatesFramesAndVariables",
		&DebugSessionTest::TestStatesFramesAndVariables));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("ExitsAndErrors",
		&DebugSessionTest::TestExitsAndErrors));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"BreakpointNotifications",
		&DebugSessionTest::TestBreakpointNotifications));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("Commands",
		&DebugSessionTest::TestCommands));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("InferiorPid",
		&DebugSessionTest::TestInferiorPid));
	return suite;
}
