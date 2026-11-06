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
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"LaunchesSchemeProgram",
		&DebugSessionTest::TestLaunchesSchemeProgram));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>("InferiorPid",
		&DebugSessionTest::TestInferiorPid));
	suite->addTest(new CppUnit::TestCaller<DebugSessionTest>(
		"VariableObjects", &DebugSessionTest::TestVariableObjects));
	return suite;
}
