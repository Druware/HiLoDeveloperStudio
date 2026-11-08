/*
 * Copyright 2026, HiLo Developer Studio contributors.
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
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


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
		case DebugEvent::Kind::Watches:
			return "Watches";
		case DebugEvent::Kind::Threads:
			return "Threads";
		case DebugEvent::Kind::ThreadSelected:
			return "ThreadSelected";
		case DebugEvent::Kind::Registers:
			return "Registers";
		case DebugEvent::Kind::Memory:
			return "Memory";
		case DebugEvent::Kind::Command:
			return "Command";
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
	// The locals are created as variable objects; Variables follows when
	// gdb has answered.
	CPPUNIT_ASSERT_EQUAL(std::string("StateChanged StoppedAt Frames Command "
		"Command Command"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(DebugState::Stopped, session.State());
	CPPUNIT_ASSERT_EQUAL(std::string("1-var-create - * x"), events[3].text);
	CPPUNIT_ASSERT_EQUAL(std::string("2-var-create - * p"), events[4].text);
	CPPUNIT_ASSERT_EQUAL(std::string("3-var-create - * s"), events[5].text);
	CPPUNIT_ASSERT(session.Variables().empty());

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

	// An object gdb cannot create stays a row of the listed value.
	events = Feed(session, {
		"1^done,name=\"var1\",numchild=\"0\",value=\"1\",type=\"int\","
			"thread-id=\"1\",has_more=\"0\"",
		"2^done,name=\"var2\",numchild=\"1\",value=\"0x0\","
			"type=\"char *\",thread-id=\"1\",has_more=\"0\"",
		"3^error,msg=\"-var-create: unable to create variable object\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Error Variables"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(
		std::string("-var-create: unable to create variable object"),
		events[0].text);
	const std::vector<Variable>& variables = session.Variables();
	CPPUNIT_ASSERT_EQUAL(size_t(3), variables.size());
	CPPUNIT_ASSERT_EQUAL(std::string("x"), variables[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("1"), variables[0].value);
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), variables[0].object);
	CPPUNIT_ASSERT(!variables[0].expandable);
	CPPUNIT_ASSERT_EQUAL(std::string("char *"), variables[1].type);
	CPPUNIT_ASSERT(variables[1].expandable);
	CPPUNIT_ASSERT(!variables[1].loaded);
	CPPUNIT_ASSERT_EQUAL(std::string("Settings"), variables[2].type);
	CPPUNIT_ASSERT_EQUAL(std::string(""), variables[2].value);
	CPPUNIT_ASSERT_EQUAL(std::string(""), variables[2].object);
	CPPUNIT_ASSERT_EQUAL(size_t(3), events[1].variables.size());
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


// The condition is always one quoted MI argument, so that spaces, quotes
// and a leading minus survive; gdb reports it back as "cond".
void
DebugSessionTest::TestBreakpointConditions()
{
	CPPUNIT_ASSERT_EQUAL(
		std::string("-break-insert -c \"i > 3\" /x/main.cpp:12"),
		DebugSession::BreakInsertCommand("/x/main.cpp", 12, "i > 3"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("-break-insert -c \"-1\" \"/x/My App/a.cpp:3\""),
		DebugSession::BreakInsertCommand("/x/My App/a.cpp", 3, "-1"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("-break-insert -c \"strcmp(name, \\\"a\\\\b\\\") == 0\" "
			"/x/main.cpp:5"),
		DebugSession::BreakInsertCommand("/x/main.cpp", 5,
			"strcmp(name, \"a\\b\") == 0"));
	CPPUNIT_ASSERT_EQUAL(std::string("-break-insert /x/main.cpp:12"),
		DebugSession::BreakInsertCommand("/x/main.cpp", 12, ""));

	CPPUNIT_ASSERT_EQUAL(std::string("-break-condition 4 \"count == 10\""),
		DebugSession::BreakConditionCommand(4, "count == 10"));
	CPPUNIT_ASSERT_EQUAL(std::string("-break-condition 4"),
		DebugSession::BreakConditionCommand(4, ""));

	DebugSession session;
	std::vector<DebugEvent> events = Feed(session, {
		"^done,bkpt={number=\"1\",type=\"breakpoint\","
			"fullname=\"/x/main.cpp\",line=\"12\",cond=\"i > 3\"}",
		"=breakpoint-modified,bkpt={number=\"1\","
			"fullname=\"/x/main.cpp\",line=\"12\"}"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("i > 3"),
		events[0].breakpoint.condition);
	// The modification removed the condition.
	CPPUNIT_ASSERT_EQUAL(size_t(1), session.Breakpoints().size());
	CPPUNIT_ASSERT(session.Breakpoints()[0].condition.empty());
}


void
DebugSessionTest::TestCommands()
{
	Command program;
	program.workingDirectory = "/x";
	program.arguments = { "/x/build/App-Debug/App", "--flag", "two words" };
	Command launch = DebugSession::LaunchCommand("/bin/gdb", program);
	CPPUNIT_ASSERT_EQUAL(std::string("/x"), launch.workingDirectory);
	CPPUNIT_ASSERT(launch.arguments == (std::vector<std::string>{ "/bin/gdb",
		"--interpreter=mi2", "-q", "--args", "/x/build/App-Debug/App",
		"--flag", "two words" }));
	CPPUNIT_ASSERT(launch.environment.empty());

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
	CPPUNIT_ASSERT_EQUAL(std::string("-thread-info"),
		std::string(DebugSession::ThreadsCommand()));
	CPPUNIT_ASSERT_EQUAL(std::string("-thread-select 2"),
		DebugSession::SelectThreadCommand("2"));
	CPPUNIT_ASSERT_EQUAL(std::string("-gdb-exit"),
		std::string(DebugSession::ExitCommand()));
}


// gdb runs on the Debug configuration's product, in the scheme's working
// directory and with its environment, which the program inherits.
void
DebugSessionTest::TestLaunchesSchemeProgram()
{
	Project project;
	project.directory = "/boot/home/App";
	Configuration debug;
	debug.name = "Debug";
	Configuration release;
	release.name = "Release";
	project.configurations = { debug, release };
	Target target;
	target.name = "App";
	project.targets = { target };

	Scheme scheme;
	scheme.name = "App";
	scheme.targetName = "App";
	scheme.configurationName = "Debug";
	scheme.runConfigurationName = "Debug";
	scheme.debugConfigurationName = "Release";
	scheme.arguments = { "--flag", "two words" };
	scheme.environment = { { "TRACE", "1" }, { "QUOTED", "a \"b\" $c" } };
	scheme.workingDirectory = "data";

	Command launch = DebugSession::LaunchCommand("gdb",
		BuildPlanner().RunCommand(project, scheme, SchemeAction::Debug));
	CPPUNIT_ASSERT(launch.arguments == (std::vector<std::string>{ "gdb",
		"--interpreter=mi2", "-q", "--args",
		"/boot/home/App/build/App-Release/App", "--flag", "two words" }));
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/App/data"),
		launch.workingDirectory);
	CPPUNIT_ASSERT(launch.environment == scheme.environment);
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


// The variable objects of a whole session, replayed from the fixture
// tests/fixtures/debug/variables-session.mi: the complete output of gdb 17.2
// on Haiku (hrev60299, x86_64, 2026-11-03), run in synchronous MI mode on
// the program of VariableTreeTest stopped at a breakpoint before
// "point.x = 11;" in main(), fed the commands this session sends (and the
// IDE's -stack-list-frames, -stack-list-variables, -exec-next and so on),
// in this order: create the locals, expand shape and point, step twice,
// step into Area(), select main's frame again, continue to the end.
void
DebugSessionTest::TestVariableObjects()
{
	std::string text = ReadTextFile(SourcePath(
		"tests/fixtures/debug/variables-session.mi"));
	CPPUNIT_ASSERT(!text.empty());

	DebugSession session;
	std::vector<std::string> commands;
	std::vector<std::vector<Variable>> snapshots;
	std::string kinds;
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		for (const DebugEvent& event : session.HandleLine(
				text.substr(start, end - start))) {
			if (event.kind == DebugEvent::Kind::Command)
				commands.push_back(event.text);
			else if (event.kind == DebugEvent::Kind::Error)
				kinds += " Error(" + event.text + ")";
			else if (event.kind == DebugEvent::Kind::Exited)
				kinds += " Exited";
			if (event.kind != DebugEvent::Kind::Variables)
				continue;

			kinds += " Variables";
			snapshots.push_back(event.variables);
			// What the user did once the pane showed the rows.
			std::vector<std::string> more;
			if (snapshots.size() == 1)
				more = session.ExpandVariable("var4", true);
			else if (snapshots.size() == 2)
				more = session.ExpandVariable("var1", true);
			else if (snapshots.size() == 6)
				session.SelectFrame(1);
			commands.insert(commands.end(), more.begin(), more.end());
		}
		start = end + 1;
	}

	const std::vector<std::string> expected = {
		"1-var-create - * point", "2-var-create - * rect",
		"3-var-create - * circle", "4-var-create - * shape",
		"5-var-create - * pointer", "6-var-create - * numbers",
		"7-var-create - * text", "8-var-create - * bstring",
		"9-var-create - * area",
		"10-var-list-children --all-values var4",
		"11-var-list-children --all-values var4.public",
		"12-var-list-children --all-values var4.protected",
		"13-var-list-children --all-values var1",
		"14-var-list-children --all-values var1.public",
		"15-var-update --all-values *",
		"16-var-update --all-values *",
		"17-var-delete var1", "18-var-delete var2", "19-var-delete var3",
		"20-var-delete var4", "21-var-delete var5", "22-var-delete var6",
		"23-var-delete var7", "24-var-delete var8", "25-var-delete var9",
		"26-var-create - * rect", "27-var-create - * area",
		"28-var-delete var10", "29-var-delete var11",
		"30-var-create - * point", "31-var-create - * rect",
		"32-var-create - * circle", "33-var-create - * shape",
		"34-var-create - * pointer", "35-var-create - * numbers",
		"36-var-create - * text", "37-var-create - * bstring",
		"38-var-create - * area",
		"39-var-list-children --all-values var12",
		"40-var-list-children --all-values var15",
		"41-var-list-children --all-values var12.public",
		"42-var-list-children --all-values var15.public",
		"43-var-list-children --all-values var15.protected",
		"44-var-delete var12", "45-var-delete var13", "46-var-delete var14",
		"47-var-delete var15", "48-var-delete var16", "49-var-delete var17",
		"50-var-delete var18", "51-var-delete var19", "52-var-delete var20"
	};
	CPPUNIT_ASSERT_EQUAL(expected.size(), commands.size());
	for (size_t i = 0; i < expected.size(); i++)
		CPPUNIT_ASSERT_EQUAL(expected[i], commands[i]);
	CPPUNIT_ASSERT_EQUAL(std::string(" Variables Variables Variables "
		"Variables Variables Variables Variables Exited Variables"), kinds);
	CPPUNIT_ASSERT_EQUAL(DebugState::Exited, session.State());

	const std::string locals = "point = {...} +?\nrect = {...} +?\n"
		"circle = {...} +?\nshape = 0x7f00040830e0 +?\n"
		"pointer = 0x7f0004083124 +?\nnumbers = [3] +?\n"
		"text = {...} +?\nbstring = {...} +?\narea = 115125334\n";
	CPPUNIT_ASSERT_EQUAL(locals, VariableRows(snapshots[0]));
	CPPUNIT_ASSERT_EQUAL(std::string("Shape *"), snapshots[0][3].type);
	CPPUNIT_ASSERT_EQUAL(std::string("var4"), snapshots[0][3].object);

	const std::string expanded = "point = {...} -\n  x = 1\n  y = 2\n"
		"rect = {...} +?\ncircle = {...} +?\nshape = 0x7f00040830e0 -\n"
		"  fName = 0x601e61 \"circle\" +?\n  fId = 7\n"
		"pointer = 0x7f0004083124 +?\nnumbers = [3] +?\n"
		"text = {...} +?\nbstring = {...} +?\narea = 115125334\n";
	CPPUNIT_ASSERT_EQUAL(expanded, VariableRows(snapshots[2]));

	// Stepped over "point.x = 11;": the value changed, the rows stayed
	// expanded.
	std::string changed = expanded;
	changed.replace(changed.find("x = 1\n"), 6, "x = 11\n");
	CPPUNIT_ASSERT_EQUAL(changed, VariableRows(snapshots[3]));
	CPPUNIT_ASSERT_EQUAL(changed, VariableRows(snapshots[4]));

	// Area()'s locals, then main's again, expanded as they were.
	CPPUNIT_ASSERT_EQUAL(std::string("rect = {...} +?\narea = 32512\n"),
		VariableRows(snapshots[5]));
	CPPUNIT_ASSERT_EQUAL(changed, VariableRows(snapshots[6]));
	CPPUNIT_ASSERT_EQUAL(std::string("var12.public.x"),
		snapshots[6][1].object);
	CPPUNIT_ASSERT(snapshots[7].empty());
	CPPUNIT_ASSERT(session.Variables().empty());
}


static std::vector<std::string>
CommandsOf(const std::vector<DebugEvent>& events)
{
	std::vector<std::string> commands;
	for (const DebugEvent& event : events) {
		if (event.kind == DebugEvent::Kind::Command)
			commands.push_back(event.text);
	}
	return commands;
}


// Watch expressions get objects with the locals, share their -var-update,
// are marked as failed without an Error event and are tried again at the
// next stop; removing one while stopped deletes its object.
void
DebugSessionTest::TestWatches()
{
	DebugSession session;
	CPPUNIT_ASSERT(session.SetWatches({ "total", "count * 2", "nosuch" })
		.empty());

	std::vector<DebugEvent> events = Feed(session, {
		"*stopped,reason=\"breakpoint-hit\",frame={func=\"main\","
			"file=\"a.c\",fullname=\"/x/a.c\",line=\"6\"},"
			"thread-id=\"1\",stopped-threads=\"all\"",
		"^done,stack=[frame={level=\"0\",func=\"main\",file=\"a.c\","
			"fullname=\"/x/a.c\",line=\"6\"}]",
		"^done,variables=[{name=\"total\",type=\"int\",value=\"21\"}]"
	});
	CPPUNIT_ASSERT(CommandsOf(events) == (std::vector<std::string>{
		"1-var-create - * total", "2-var-create - * total",
		"3-var-create - * \"count * 2\"", "4-var-create - * nosuch" }));

	events = Feed(session, {
		"1^done,name=\"var1\",numchild=\"0\",value=\"21\",type=\"int\","
			"thread-id=\"1\",has_more=\"0\"",
		"2^done,name=\"var2\",numchild=\"0\",value=\"21\",type=\"int\","
			"thread-id=\"1\",has_more=\"0\"",
		"3^done,name=\"var3\",numchild=\"0\",value=\"14\",type=\"int\","
			"thread-id=\"1\",has_more=\"0\"",
		"4^error,msg=\"-var-create: unable to create variable object\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Variables Watches"),
		Kinds(events, false));
	CPPUNIT_ASSERT_EQUAL(std::string("total = 21\n"),
		VariableRows(session.Variables()));
	const std::string failed = "nosuch = \n";
	CPPUNIT_ASSERT_EQUAL("total = 21\ncount * 2 = 14\n" + failed,
		VariableRows(session.Watches()));
	CPPUNIT_ASSERT_EQUAL(std::string("var3"), session.Watches()[1].object);
	CPPUNIT_ASSERT(session.Watches()[2].failed);
	CPPUNIT_ASSERT(!session.Watches()[1].failed);
	CPPUNIT_ASSERT_EQUAL(std::string("int"), session.Watches()[1].type);

	// A step in the same frame: one update for both trees, and the failed
	// watch is tried again.
	events = Feed(session, {
		"*running,thread-id=\"all\"",
		"*stopped,reason=\"end-stepping-range\",frame={func=\"main\","
			"file=\"a.c\",fullname=\"/x/a.c\",line=\"7\"},"
			"thread-id=\"1\",stopped-threads=\"all\"",
		"^done,stack=[frame={level=\"0\",func=\"main\",file=\"a.c\","
			"fullname=\"/x/a.c\",line=\"7\"}]",
		"^done,variables=[{name=\"total\",type=\"int\",value=\"28\"}]"
	});
	CPPUNIT_ASSERT(CommandsOf(events) == (std::vector<std::string>{
		"5-var-update --all-values *", "6-var-create - * nosuch" }));
	events = Feed(session, {
		"5^done,changelist=[{name=\"var1\",value=\"28\",in_scope=\"true\","
			"type_changed=\"false\",has_more=\"0\"},{name=\"var2\","
			"value=\"28\",in_scope=\"true\",type_changed=\"false\","
			"has_more=\"0\"},{name=\"var3\",value=\"16\",in_scope=\"true\","
			"type_changed=\"false\",has_more=\"0\"}]",
		"6^error,msg=\"-var-create: unable to create variable object\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Variables Watches"),
		Kinds(events, false));
	CPPUNIT_ASSERT_EQUAL(std::string("total = 28\n"),
		VariableRows(session.Variables()));
	CPPUNIT_ASSERT_EQUAL("total = 28\ncount * 2 = 16\n" + failed,
		VariableRows(session.Watches()));

	// Removed while stopped: the failed watch had no object to delete.
	CPPUNIT_ASSERT(session.SetWatches({ "count * 2" })
		== (std::vector<std::string>{ "7-var-delete var2" }));
	events = Feed(session, { "7^done" });
	CPPUNIT_ASSERT_EQUAL(std::string("Variables Watches"),
		Kinds(events, false));
	CPPUNIT_ASSERT_EQUAL(std::string("count * 2 = 16\n"),
		VariableRows(session.Watches()));

	CPPUNIT_ASSERT(session.SetWatches({})
		== (std::vector<std::string>{ "8-var-delete var3" }));
	events = Feed(session, { "8^done" });
	CPPUNIT_ASSERT_EQUAL(std::string("Variables Watches"),
		Kinds(events, false));
	CPPUNIT_ASSERT(session.Watches().empty());
	// With no watches and no rows left, Watches is not sent any more.
	CPPUNIT_ASSERT(session.SetWatches({}).empty());
	events = Feed(session, {
		"^done,variables=[{name=\"total\",type=\"int\",value=\"28\"}]",
		"9^done,changelist=[]"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Command Variables"),
		Kinds(events, false));
}


// The reply of gdb 17.2 to -var-list-children of var1 from to (the form
// seen on Haiku on 2026-11-08 for an int array).
static std::string
ChildrenReply(const std::string& token, int32_t from, int32_t to,
	bool hasMore)
{
	std::string reply = token + "^done,numchild=\""
		+ std::to_string(to - from) + "\",children=[";
	for (int32_t i = from; i < to; i++) {
		if (i > from)
			reply += ",";
		reply += "child={name=\"var1." + std::to_string(i) + "\",exp=\""
			+ std::to_string(i) + "\",numchild=\"0\",value=\""
			+ std::to_string(i) + "\",type=\"int\",thread-id=\"1\"}";
	}
	return reply + "],has_more=\"" + (hasMore ? "1" : "0") + "\"";
}


// A large array is listed 100 children at a time.
void
DebugSessionTest::TestPagedChildren()
{
	DebugSession session;
	Feed(session, {
		"*stopped,reason=\"breakpoint-hit\",frame={func=\"main\","
			"file=\"big.c\",fullname=\"/x/big.c\",line=\"10\"},"
			"thread-id=\"1\",stopped-threads=\"all\"",
		"^done,stack=[frame={level=\"0\",func=\"main\",file=\"big.c\","
			"fullname=\"/x/big.c\",line=\"10\"}]",
		"^done,variables=[{name=\"numbers\",type=\"int [100000]\"}]",
		"1^done,name=\"var1\",numchild=\"100000\",value=\"[100000]\","
			"type=\"int [100000]\",thread-id=\"1\",has_more=\"0\""
	});

	CPPUNIT_ASSERT(session.ExpandVariable("var1", true)
		== (std::vector<std::string>{
			"2-var-list-children --all-values var1 0 100" }));
	std::vector<DebugEvent> events = Feed(session, {
		ChildrenReply("2", 0, 100, true) });
	CPPUNIT_ASSERT_EQUAL(std::string("Variables"), Kinds(events, false));
	const std::vector<Variable>& rows = session.Variables();
	CPPUNIT_ASSERT_EQUAL(size_t(102), rows.size());
	CPPUNIT_ASSERT(rows[101].more);
	CPPUNIT_ASSERT_EQUAL((int32_t)100, rows[101].shownChildren);
	CPPUNIT_ASSERT_EQUAL((int32_t)100000, rows[101].childCount);

	CPPUNIT_ASSERT(session.ShowMoreChildren("var1")
		== (std::vector<std::string>{
			"3-var-list-children --all-values var1 100 200" }));
	// Asked for once only.
	CPPUNIT_ASSERT(session.ShowMoreChildren("var1").empty());
	events = Feed(session, { ChildrenReply("3", 100, 200, true) });
	CPPUNIT_ASSERT_EQUAL(std::string("Variables"), Kinds(events, false));
	CPPUNIT_ASSERT_EQUAL(size_t(202), session.Variables().size());
	CPPUNIT_ASSERT_EQUAL(std::string("[199]"), session.Variables()[200].name);
	CPPUNIT_ASSERT(session.Variables()[201].more);
	// An object of no tree, such as one that is gone, asks for nothing.
	CPPUNIT_ASSERT(session.ShowMoreChildren("var9").empty());
}


// The replies of gdb 17.2 on Haiku (hrev60299, x86_64, 2026-11-06) to
// -thread-info and -thread-select on a program with a second thread,
// stopped at a breakpoint in main().
void
DebugSessionTest::TestThreads()
{
	DebugSession session;
	std::vector<DebugEvent> events = Feed(session, {
		"*stopped,reason=\"breakpoint-hit\",disp=\"keep\",bkptno=\"1\","
			"frame={addr=\"0x000000000060075c\",func=\"main\",args=[],"
			"file=\"dbgprobe.c\",fullname=\"/tmp/dbgprobe.c\",line=\"11\","
			"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"",
		"^done,threads=[{id=\"1\",target-id=\"team 1110956 (dbgprobe) "
			"thread 1110956 (dbgprobe)\",name=\"dbgprobe\",frame={level=\"0\","
			"addr=\"0x000000000060075c\",func=\"main\",args=[],"
			"file=\"dbgprobe.c\",fullname=\"/tmp/dbgprobe.c\",line=\"11\","
			"arch=\"i386:x86-64\"},state=\"stopped\"},{id=\"2\","
			"target-id=\"team 1110956 (dbgprobe) thread 1110959 (dbgprobe "
			"pthread)\",name=\"dbgprobe pthread\",frame={level=\"0\","
			"addr=\"0x000000000063ffec\",func=\"_kern_snooze_etc\",args=[],"
			"from=\"/boot/system/lib/libroot.so\",arch=\"i386:x86-64\"},"
			"state=\"stopped\"}],current-thread-id=\"1\""
	});
	CPPUNIT_ASSERT_EQUAL(std::string("StoppedAt Threads"),
		Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(std::string("1"), session.CurrentThreadId());

	const std::vector<DebugThread>& threads = events[1].threads;
	CPPUNIT_ASSERT_EQUAL(size_t(2), threads.size());
	CPPUNIT_ASSERT_EQUAL(std::string("1"), threads[0].id);
	CPPUNIT_ASSERT_EQUAL(std::string("dbgprobe"), threads[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("stopped"), threads[0].state);
	CPPUNIT_ASSERT_EQUAL(std::string("main"), threads[0].frame.function);
	CPPUNIT_ASSERT_EQUAL(std::string("/tmp/dbgprobe.c"),
		threads[0].frame.file);
	CPPUNIT_ASSERT_EQUAL(11, threads[0].frame.line);
	CPPUNIT_ASSERT(threads[0].current);
	CPPUNIT_ASSERT_EQUAL(std::string("2"), threads[1].id);
	CPPUNIT_ASSERT_EQUAL(std::string("team 1110956 (dbgprobe) thread "
		"1110959 (dbgprobe pthread)"), threads[1].targetId);
	CPPUNIT_ASSERT_EQUAL(std::string("_kern_snooze_etc"),
		threads[1].frame.function);
	CPPUNIT_ASSERT_EQUAL(std::string(""), threads[1].frame.file);
	CPPUNIT_ASSERT(!threads[1].current);

	events = Feed(session, {
		"^done,new-thread-id=\"2\",frame={level=\"0\","
			"addr=\"0x000000000063ffec\",func=\"_kern_snooze_etc\",args=[],"
			"from=\"/boot/system/lib/libroot.so\",arch=\"i386:x86-64\"}"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("ThreadSelected"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(std::string("2"), events[0].text);
	CPPUNIT_ASSERT_EQUAL(std::string("_kern_snooze_etc"),
		events[0].frame.function);
	CPPUNIT_ASSERT_EQUAL(std::string("2"), session.CurrentThreadId());
	CPPUNIT_ASSERT(!session.Threads()[0].current);
	CPPUNIT_ASSERT(session.Threads()[1].current);

	// The same function at the same depth in another thread is another
	// frame: its locals get objects of their own.
	DebugSession locals;
	events = Feed(locals, {
		"*stopped,reason=\"breakpoint-hit\",frame={func=\"worker\"},"
			"thread-id=\"2\"",
		"^done,stack=[frame={level=\"0\",func=\"worker\"}]",
		"^done,variables=[{name=\"i\",type=\"int\",value=\"1\"}]",
		"1^done,name=\"var1\",numchild=\"0\",value=\"1\",type=\"int\"",
		"*stopped,reason=\"breakpoint-hit\",frame={func=\"worker\"},"
			"thread-id=\"3\"",
		"^done,stack=[frame={level=\"0\",func=\"worker\"}]",
		"^done,variables=[{name=\"i\",type=\"int\",value=\"2\"}]"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("2-var-delete var1"),
		events[events.size() - 2].text);
	CPPUNIT_ASSERT_EQUAL(std::string("3-var-create - * i"),
		events.back().text);
}


// The register names come once, the values at each stop; the replies are
// gdb 17.2's of the same session as TestThreads(), shortened.
void
DebugSessionTest::TestRegisters()
{
	DebugSession session;
	CPPUNIT_ASSERT(session.RegisterCommands() == (std::vector<std::string>{
		"-data-list-register-names",
		"-data-list-register-values --skip-unavailable x" }));

	std::vector<DebugEvent> events = Feed(session, {
		"^done,register-names=[\"rax\",\"rbx\",\"\",\"rip\"]",
		"^done,register-values=[{number=\"0\",value=\"0x112233be\"},"
			"{number=\"1\",value=\"0x7f0004084648\"},"
			"{number=\"2\",value=\"0x5\"},"
			"{number=\"3\",value=\"0x60075c\"},"
			"{number=\"9\",value=\"0x1\"}]"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Registers"), Kinds(events, true));
	CPPUNIT_ASSERT(session.RegisterCommands() == (std::vector<std::string>{
		"-data-list-register-values --skip-unavailable x" }));

	// The unnamed number 2 and the unknown number 9 are left out.
	const std::vector<Register>& registers = events[0].registers;
	CPPUNIT_ASSERT_EQUAL(size_t(3), registers.size());
	CPPUNIT_ASSERT_EQUAL(std::string("rax"), registers[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("0x112233be"), registers[0].value);
	CPPUNIT_ASSERT_EQUAL(std::string("rip"), registers[2].name);
	CPPUNIT_ASSERT_EQUAL(std::string("0x60075c"), registers[2].value);
	for (const Register& value : registers)
		CPPUNIT_ASSERT(!value.changed);

	events = Feed(session, {
		"^done,register-values=[{number=\"0\",value=\"0x112233bf\"},"
			"{number=\"1\",value=\"0x7f0004084648\"},"
			"{number=\"3\",value=\"0x600761\"}]"
	});
	CPPUNIT_ASSERT_EQUAL(size_t(3), session.Registers().size());
	CPPUNIT_ASSERT(session.Registers()[0].changed);
	CPPUNIT_ASSERT(!session.Registers()[1].changed);
	CPPUNIT_ASSERT(session.Registers()[2].changed);
}


// gdb 17.2's replies to reading a char array and address 0, from the same
// session as TestThreads().
void
DebugSessionTest::TestMemory()
{
	DebugSession session;
	CPPUNIT_ASSERT_EQUAL(std::string("1-data-read-memory-bytes &text 32"),
		session.ReadMemoryCommand("&text", 32));
	std::vector<DebugEvent> events = Feed(session, {
		"1^done,memory=[{begin=\"0x00007f0004082ffa\","
			"offset=\"0x0000000000000000\",end=\"0x00007f000408301a\","
			"contents=\"48656c6c6f2c206d656d6f72790000b07e00000000004030"
			"0804007f0000ce06\"}]"
	});
	CPPUNIT_ASSERT_EQUAL(std::string("Memory"), Kinds(events, true));
	const MemoryBlock& block = events[0].memory;
	CPPUNIT_ASSERT_EQUAL(std::string("&text"), block.expression);
	CPPUNIT_ASSERT(block.address == 0x00007f0004082ffaULL);
	CPPUNIT_ASSERT_EQUAL(size_t(32), block.bytes.size());
	CPPUNIT_ASSERT_EQUAL(0x48, (int)block.bytes[0]);
	CPPUNIT_ASSERT_EQUAL(0x06, (int)block.bytes[31]);
	CPPUNIT_ASSERT(block.error.empty());

	const std::vector<std::string> lines = MemoryDumpLines(block);
	CPPUNIT_ASSERT_EQUAL(size_t(2), lines.size());
	CPPUNIT_ASSERT_EQUAL(std::string("00007f0004082ffa  48 65 6c 6c 6f 2c 20 6d "
		" 65 6d 6f 72 79 00 00 b0  Hello, memory..."), lines[0]);
	CPPUNIT_ASSERT_EQUAL(std::string("00007f000408300a  7e 00 00 00 00 00 40 30 "
		" 08 04 00 7f 00 00 ce 06  ~.....@0........"), lines[1]);

	// A failed read is the memory's error, not a gdb error.
	CPPUNIT_ASSERT_EQUAL(std::string("2-data-read-memory-bytes "
		"\"buffer + 4\" 16"), session.ReadMemoryCommand("buffer + 4", 16));
	events = Feed(session, { "2^error,msg=\"Unable to read memory.\"" });
	CPPUNIT_ASSERT_EQUAL(std::string("Memory"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(std::string("Unable to read memory."),
		events[0].memory.error);
	CPPUNIT_ASSERT(events[0].memory.bytes.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("buffer + 4"),
		session.Memory().expression);

	// A read that a later one replaced is not reported.
	session.ReadMemoryCommand("a", 4);
	session.ReadMemoryCommand("b", 4);
	events = Feed(session, { "3^error,msg=\"No symbol \\\"a\\\".\"",
		"4^done,memory=[{begin=\"0x10\",contents=\"01020304\"}]" });
	CPPUNIT_ASSERT_EQUAL(std::string("Error Memory"), Kinds(events, true));
	CPPUNIT_ASSERT_EQUAL(std::string("b"), events[1].memory.expression);

	// A short last row is padded so that its text lines up.
	const std::vector<std::string> short_ = MemoryDumpLines(
		events[1].memory);
	CPPUNIT_ASSERT_EQUAL(size_t(1), short_.size());
	CPPUNIT_ASSERT_EQUAL(lines[0].size() - 12, short_[0].size());
	CPPUNIT_ASSERT_EQUAL(std::string("0000000000000010  01 02 03 04 "),
		short_[0].substr(0, 30));
	CPPUNIT_ASSERT_EQUAL(std::string("...."),
		short_[0].substr(short_[0].size() - 4));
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
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"BreakpointConditions",
		&DebugSessionTest::TestBreakpointConditions));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("Commands",
		&DebugSessionTest::TestCommands));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"LaunchesSchemeProgram",
		&DebugSessionTest::TestLaunchesSchemeProgram));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("InferiorPid",
		&DebugSessionTest::TestInferiorPid));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"VariableObjects", &DebugSessionTest::TestVariableObjects));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("Watches",
		&DebugSessionTest::TestWatches));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"PagedChildren", &DebugSessionTest::TestPagedChildren));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("Threads",
		&DebugSessionTest::TestThreads));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("Registers",
		&DebugSessionTest::TestRegisters));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("Memory",
		&DebugSessionTest::TestMemory));
	return suite;
}
