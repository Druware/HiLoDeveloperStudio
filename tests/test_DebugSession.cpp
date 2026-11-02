/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <string>
#include <vector>

#include "DebugSession.h"
#include "TestHarness.h"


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


TEST(DebugSessionRecordedTranscript)
{
	DebugSession session;
	EXPECT_TRUE(session.State() == DebugState::Idle);
	std::vector<DebugEvent> events = Feed(session, std::vector<std::string>(
		std::begin(kTranscript), std::end(kTranscript)));

	EXPECT_EQ(Kinds(events, false), "BreakpointSet StateChanged StoppedAt "
		"Frames Variables StateChanged StoppedAt Exited");
	EXPECT_EQ(Kinds(events, true), "BreakpointSet StateChanged Console "
		"Console StoppedAt Frames Variables StateChanged TargetOutput "
		"StoppedAt Exited");
	EXPECT_TRUE(session.State() == DebugState::Exited);
	if (events.size() != 11)
		return;

	EXPECT_EQ(events[0].breakpoint.number, 1);
	EXPECT_EQ(events[0].breakpoint.file, kMainFile);
	EXPECT_EQ(events[0].breakpoint.line, 8);
	EXPECT_TRUE(events[1].state == DebugState::Running);
	EXPECT_EQ(events[3].text, "Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\n");
	EXPECT_EQ(events[4].reason, "breakpoint-hit");
	EXPECT_EQ(events[4].frame.function, "main");
	EXPECT_EQ(events[4].frame.file, kMainFile);
	EXPECT_EQ(events[4].frame.line, 8);
	EXPECT_EQ(events[4].frame.address, "0x0000000000600879");
	EXPECT_EQ(events[5].frames.size(), 1u);
	if (events[5].frames.size() == 1) {
		EXPECT_EQ(events[5].frames[0].level, 0);
		EXPECT_EQ(events[5].frames[0].function, "main");
		EXPECT_EQ(events[5].frames[0].line, 8);
	}
	EXPECT_TRUE(events[6].variables.empty());
	EXPECT_TRUE(events[7].state == DebugState::Running);
	EXPECT_EQ(events[8].text, "stubborn: ignoring SIGTERM");
	EXPECT_EQ(events[9].reason, "end-stepping-range");
	EXPECT_EQ(events[9].frame.line, 9);
	EXPECT_EQ(events[10].exitCode, 0);

	EXPECT_EQ(session.Breakpoints().size(), 1u);
	EXPECT_EQ(session.Frames().size(), 1u);
	EXPECT_TRUE(session.Variables().empty());
}


TEST(DebugSessionStatesFramesAndVariables)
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
	EXPECT_EQ(Kinds(events, true), "StateChanged StoppedAt Frames Variables");
	EXPECT_TRUE(session.State() == DebugState::Stopped);
	if (events.size() != 4)
		return;

	EXPECT_EQ(events[1].reason, "signal-received");
	EXPECT_EQ(events[1].text, "SIGSEGV");
	EXPECT_EQ(events[1].frame.function, "??");
	EXPECT_EQ(events[1].frame.file, "");
	EXPECT_EQ(events[1].frame.line, 0);

	const std::vector<StackFrame>& frames = session.Frames();
	EXPECT_EQ(frames.size(), 2u);
	if (frames.size() == 2) {
		EXPECT_EQ(frames[0].file, "/x/main.cpp");
		EXPECT_EQ(frames[1].level, 1);
		EXPECT_EQ(frames[1].function, "_start");
		EXPECT_EQ(frames[1].file, "");
		EXPECT_EQ(frames[1].address, "0x1");
	}

	const std::vector<Variable>& variables = session.Variables();
	EXPECT_EQ(variables.size(), 3u);
	if (variables.size() == 3) {
		EXPECT_EQ(variables[0].name, "x");
		EXPECT_EQ(variables[0].value, "1");
		EXPECT_EQ(variables[1].type, "char *");
		EXPECT_EQ(variables[2].type, "Settings");
		EXPECT_EQ(variables[2].value, "");
	}
}


TEST(DebugSessionExitsAndErrors)
{
	DebugSession session;
	std::vector<DebugEvent> events = Feed(session, {
		"^running",
		"*stopped,reason=\"exited\",exit-code=\"011\"",
		"=thread-group-exited,id=\"i1\",exit-code=\"011\"",
		"^error,msg=\"No symbol \\\"foo\\\" in current context.\"",
		"^exit"
	});
	EXPECT_EQ(Kinds(events, true), "StateChanged Exited Error");
	EXPECT_TRUE(session.State() == DebugState::Exited);
	if (events.size() == 3) {
		EXPECT_EQ(events[1].exitCode, 9);
		EXPECT_EQ(events[2].text, "No symbol \"foo\" in current context.");
	}

	DebugSession signalled;
	events = Feed(signalled, {
		"*running,thread-id=\"all\"",
		"*stopped,reason=\"exited-signalled\",signal-name=\"SIGKILL\""
	});
	EXPECT_EQ(Kinds(events, true), "StateChanged Exited");
	if (events.size() == 2) {
		EXPECT_EQ(events[1].exitCode, -1);
		EXPECT_EQ(events[1].text, "SIGKILL");
	}

	DebugSession groupExit;
	events = Feed(groupExit, {
		"=thread-group-exited,id=\"i1\",exit-code=\"0377\"",
		"=thread-group-exited,id=\"i1\""
	});
	EXPECT_EQ(Kinds(events, true), "Exited");
	if (events.size() == 1)
		EXPECT_EQ(events[0].exitCode, 255);

	// A new run reports its own exit.
	events = Feed(groupExit, { "^running",
		"*stopped,reason=\"exited-normally\"", "^exit" });
	EXPECT_EQ(Kinds(events, true), "StateChanged Exited");
}


TEST(DebugSessionBreakpointNotifications)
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
	EXPECT_EQ(Kinds(events, true), "BreakpointSet BreakpointSet "
		"BreakpointDeleted BreakpointDeleted");
	if (events.size() == 4) {
		EXPECT_EQ(events[0].breakpoint.file, "/x/a.cpp");
		EXPECT_EQ(events[1].breakpoint.file, "b.cpp");
		EXPECT_EQ(events[2].breakpoint.number, 3);
		EXPECT_EQ(events[2].breakpoint.line, 7);
		EXPECT_EQ(events[3].breakpoint.number, 9);
	}

	const std::vector<Breakpoint>& breakpoints = session.Breakpoints();
	EXPECT_EQ(breakpoints.size(), 1u);
	if (breakpoints.size() == 1) {
		EXPECT_EQ(breakpoints[0].number, 2);
		EXPECT_EQ(breakpoints[0].line, 4);
	}
}


TEST(DebugSessionCommands)
{
	Command launch = DebugSession::LaunchCommand("/bin/gdb",
		"/x/build/App-Debug/App", { "--flag", "two words" }, "/x");
	EXPECT_EQ(launch.workingDirectory, "/x");
	EXPECT_TRUE(launch.arguments == (std::vector<std::string>{ "/bin/gdb",
		"--interpreter=mi2", "-q", "--args", "/x/build/App-Debug/App",
		"--flag", "two words" }));

	EXPECT_TRUE(DebugSession::SetupCommands() == (std::vector<std::string>{
		"-gdb-set mi-async off", "-gdb-set confirm off" }));
	EXPECT_EQ(DebugSession::BreakInsertCommand("/x/src/main.cpp", 12),
		"-break-insert /x/src/main.cpp:12");
	EXPECT_EQ(DebugSession::BreakInsertCommand("/x/My App/main.cpp", 3),
		"-break-insert \"/x/My App/main.cpp:3\"");
	EXPECT_EQ(DebugSession::BreakDeleteCommand(4), "-break-delete 4");
	EXPECT_STREQ(DebugSession::RunCommand(), "-exec-run");
	EXPECT_STREQ(DebugSession::ContinueCommand(), "-exec-continue");
	EXPECT_STREQ(DebugSession::StepOverCommand(), "-exec-next");
	EXPECT_STREQ(DebugSession::StepIntoCommand(), "-exec-step");
	EXPECT_STREQ(DebugSession::StepOutCommand(), "-exec-finish");
	EXPECT_STREQ(DebugSession::InterruptCommand(), "-exec-interrupt");
	EXPECT_STREQ(DebugSession::FramesCommand(), "-stack-list-frames");
	EXPECT_STREQ(DebugSession::VariablesCommand(),
		"-stack-list-variables --simple-values");
	EXPECT_EQ(DebugSession::SelectFrameCommand(2), "-stack-select-frame 2");
	EXPECT_STREQ(DebugSession::ExitCommand(), "-gdb-exit");
}


TEST(DebugSessionInferiorPid)
{
	DebugSession session;
	EXPECT_EQ(session.InferiorPid(), 0);
	Feed(session, { "=thread-group-added,id=\"i1\"",
		"=thread-group-started,id=\"i1\",pid=\"256353\"",
		"*running,thread-id=\"all\"" });
	EXPECT_EQ(session.InferiorPid(), 256353);

	std::vector<DebugEvent> events = Feed(session, {
		"*stopped,reason=\"signal-received\",signal-name=\"SIGINT\","
			"frame={addr=\"0x1\",func=\"read\",args=[]},thread-id=\"1\"" });
	EXPECT_EQ(Kinds(events, true), "StoppedAt");
	if (events.size() == 1)
		EXPECT_EQ(events[0].text, "SIGINT");
	EXPECT_EQ(session.InferiorPid(), 256353);

	Feed(session, { "*running,thread-id=\"all\"",
		"*stopped,reason=\"exited-normally\"" });
	EXPECT_EQ(session.InferiorPid(), 0);

	Feed(session, { "=thread-group-started,id=\"i1\",pid=\"7\"" });
	EXPECT_EQ(session.InferiorPid(), 7);
	Feed(session, { "^exit" });
	EXPECT_EQ(session.InferiorPid(), 0);
}
