/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <iostream>
#include <string>
#include <vector>

#include "GdbMi.h"
#include "TestHarness.h"


using namespace HaikuCode;


static MiRecord
Parse(const std::string& line)
{
	MiRecord record;
	EXPECT_TRUE(ParseMiLine(line, record));
	return record;
}


static bool
IsKind(const MiRecord& record, MiRecord::Kind kind)
{
	return record.kind == kind;
}


TEST(GdbMiBreakpointResult)
{
	MiRecord record = Parse("^done,bkpt={number=\"1\",type=\"breakpoint\","
		"disp=\"keep\",enabled=\"y\",addr=\"0x0000000000000879\","
		"func=\"main()\",file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"thread-groups=[\"i1\"],times=\"0\",original-location=\"main\"}\n");
	EXPECT_TRUE(IsKind(record, MiRecord::Kind::Result));
	EXPECT_EQ(record.token, "");
	EXPECT_EQ(record.className, "done");
	EXPECT_TRUE(record.results.type == MiValue::Type::Tuple);
	EXPECT_EQ(record.results.results.size(), 1u);

	const MiValue* breakpoint = record.results.Find("bkpt");
	EXPECT_TRUE(breakpoint != nullptr);
	if (breakpoint == nullptr)
		return;
	EXPECT_TRUE(breakpoint->type == MiValue::Type::Tuple);
	EXPECT_EQ(breakpoint->results.size(), 12u);
	EXPECT_EQ(breakpoint->String("number"), "1");
	EXPECT_EQ(breakpoint->String("func"), "main()");
	EXPECT_EQ(breakpoint->String("fullname"),
		"/boot/home/Sources/stubborn/src/main.cpp");
	EXPECT_EQ(breakpoint->String("line"), "8");
	EXPECT_EQ(breakpoint->String("original-location"), "main");
	EXPECT_EQ(breakpoint->String("missing", "fallback"), "fallback");
	EXPECT_EQ(breakpoint->String("thread-groups", "list"), "list");

	const MiValue* groups = breakpoint->Find("thread-groups");
	EXPECT_TRUE(groups != nullptr);
	if (groups != nullptr) {
		EXPECT_TRUE(groups->type == MiValue::Type::List);
		EXPECT_EQ(groups->values.size(), 1u);
		EXPECT_TRUE(groups->results.empty());
		if (groups->values.size() == 1)
			EXPECT_EQ(groups->values[0].string, "i1");
	}
}


TEST(GdbMiNotifyAndExecRecords)
{
	MiRecord started = Parse("=thread-group-started,id=\"i1\","
		"pid=\"256353\"");
	EXPECT_TRUE(IsKind(started, MiRecord::Kind::Notify));
	EXPECT_EQ(started.className, "thread-group-started");
	EXPECT_EQ(started.results.String("id"), "i1");
	EXPECT_EQ(started.results.String("pid"), "256353");

	MiRecord running = Parse("*running,thread-id=\"all\"");
	EXPECT_TRUE(IsKind(running, MiRecord::Kind::Exec));
	EXPECT_EQ(running.className, "running");
	EXPECT_EQ(running.results.String("thread-id"), "all");

	MiRecord library = Parse("=library-loaded,id=\"commpage\","
		"target-name=\"commpage\",host-name=\"commpage\","
		"symbols-loaded=\"0\",thread-group=\"i1\","
		"ranges=[{from=\"0x00007ffffd7f2000\",to=\"0x00007ffffd7fa000\"}]");
	EXPECT_TRUE(IsKind(library, MiRecord::Kind::Notify));
	EXPECT_EQ(library.className, "library-loaded");
	EXPECT_EQ(library.results.results.size(), 6u);
	const MiValue* ranges = library.results.Find("ranges");
	EXPECT_TRUE(ranges != nullptr && ranges->type == MiValue::Type::List);
	if (ranges != nullptr && ranges->values.size() == 1) {
		EXPECT_TRUE(ranges->values[0].type == MiValue::Type::Tuple);
		EXPECT_EQ(ranges->values[0].String("to"), "0x00007ffffd7fa000");
	}

	MiRecord status = Parse("+download,section=\".text\"");
	EXPECT_TRUE(IsKind(status, MiRecord::Kind::Status));
	EXPECT_EQ(status.className, "download");

	MiRecord withToken = Parse("42^running");
	EXPECT_TRUE(IsKind(withToken, MiRecord::Kind::Result));
	EXPECT_EQ(withToken.token, "42");
	EXPECT_EQ(withToken.className, "running");
	EXPECT_TRUE(withToken.results.type == MiValue::Type::Tuple);
	EXPECT_TRUE(withToken.results.results.empty());
}


TEST(GdbMiStoppedRecords)
{
	MiRecord hit = Parse("*stopped,reason=\"breakpoint-hit\",disp=\"keep\","
		"bkptno=\"1\",frame={addr=\"0x0000000000600879\",func=\"main\","
		"args=[],file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"");
	EXPECT_TRUE(IsKind(hit, MiRecord::Kind::Exec));
	EXPECT_EQ(hit.className, "stopped");
	EXPECT_EQ(hit.results.String("reason"), "breakpoint-hit");
	EXPECT_EQ(hit.results.String("stopped-threads"), "all");
	const MiValue* frame = hit.results.Find("frame");
	EXPECT_TRUE(frame != nullptr);
	if (frame != nullptr) {
		EXPECT_EQ(frame->String("func"), "main");
		EXPECT_EQ(frame->String("line"), "8");
		const MiValue* args = frame->Find("args");
		EXPECT_TRUE(args != nullptr && args->type == MiValue::Type::List
			&& args->values.empty() && args->results.empty());
	}

	MiRecord step = Parse("*stopped,reason=\"end-stepping-range\","
		"frame={addr=\"0x000000000060087e\",func=\"main\",args=[],"
		"file=\"main.cpp\",fullname=\"/boot/home/main.cpp\",line=\"9\","
		"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"");
	EXPECT_EQ(step.results.String("reason"), "end-stepping-range");
	EXPECT_TRUE(step.results.Find("frame") != nullptr);
}


TEST(GdbMiListsOfResultsAndValues)
{
	MiRecord stack = Parse("^done,stack=[frame={level=\"0\","
		"addr=\"0x0000000000600879\",func=\"main\","
		"file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"arch=\"i386:x86-64\"},frame={level=\"1\",addr=\"0x1\","
		"func=\"_start\",arch=\"i386:x86-64\"}]");
	const MiValue* frames = stack.results.Find("stack");
	EXPECT_TRUE(frames != nullptr);
	if (frames != nullptr) {
		EXPECT_TRUE(frames->type == MiValue::Type::List);
		EXPECT_TRUE(frames->values.empty());
		EXPECT_EQ(frames->results.size(), 2u);
		if (frames->results.size() == 2) {
			EXPECT_EQ(frames->results[0].name, "frame");
			EXPECT_EQ(frames->results[0].value.String("level"), "0");
			EXPECT_EQ(frames->results[1].value.String("func"), "_start");
			EXPECT_EQ(frames->results[1].value.String("file", "none"),
				"none");
		}
	}

	MiRecord variables = Parse("^done,variables=[{name=\"x\",type=\"int\","
		"value=\"1\"},{name=\"p\",type=\"char *\",value=\"0x0\"}]");
	const MiValue* list = variables.results.Find("variables");
	EXPECT_TRUE(list != nullptr);
	if (list != nullptr) {
		EXPECT_TRUE(list->results.empty());
		EXPECT_EQ(list->values.size(), 2u);
		if (list->values.size() == 2) {
			EXPECT_EQ(list->values[0].String("name"), "x");
			EXPECT_EQ(list->values[0].String("value"), "1");
			EXPECT_EQ(list->values[1].String("type"), "char *");
			EXPECT_EQ(list->values[1].String("value"), "0x0");
		}
	}
}


TEST(GdbMiStreamsAndEscapes)
{
	MiRecord console = Parse("~\"Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\\n\"");
	EXPECT_TRUE(IsKind(console, MiRecord::Kind::Console));
	EXPECT_EQ(console.text, "Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\n");
	EXPECT_TRUE(console.results.type == MiValue::Type::Tuple);

	MiRecord target = Parse("@\"tab\\there\\\\ \\\"quoted\\\" \\101\\0102\"");
	EXPECT_TRUE(IsKind(target, MiRecord::Kind::Target));
	EXPECT_EQ(target.text, "tab\there\\ \"quoted\" A\b2");

	MiRecord log = Parse("&\"-exec-run\\n\"\r\n");
	EXPECT_TRUE(IsKind(log, MiRecord::Kind::Log));
	EXPECT_EQ(log.text, "-exec-run\n");

	MiRecord error = Parse("^error,msg=\"No symbol \\\"foo\\\" in current "
		"context.\"");
	EXPECT_TRUE(IsKind(error, MiRecord::Kind::Result));
	EXPECT_EQ(error.className, "error");
	EXPECT_EQ(error.results.String("msg"),
		"No symbol \"foo\" in current context.");
}


TEST(GdbMiPromptExitAndOtherLines)
{
	EXPECT_TRUE(IsKind(Parse("(gdb) "), MiRecord::Kind::Prompt));
	EXPECT_TRUE(IsKind(Parse("(gdb)"), MiRecord::Kind::Prompt));

	MiRecord exit = Parse("^exit");
	EXPECT_TRUE(IsKind(exit, MiRecord::Kind::Result));
	EXPECT_EQ(exit.className, "exit");
	EXPECT_TRUE(exit.results.results.empty());

	const char* otherLines[] = {
		"stubborn: ignoring SIGTERM",
		"",
		"(gdb) x",
		"~not a string",
		"~\"unterminated",
		"~\"trailing\" text",
		"^",
		"^done,",
		"^done,broken",
		"^done,a=\"1\"junk",
		"^done,a={b=\"1\"",
		"12~\"token on a stream\"",
		"12 apples"
	};
	for (const char* line : otherLines) {
		MiRecord record = Parse(line);
		EXPECT_TRUE(IsKind(record, MiRecord::Kind::Other));
		EXPECT_EQ(record.text, line);
		EXPECT_TRUE(record.results.results.empty());
		if (!IsKind(record, MiRecord::Kind::Other))
			std::cout << "      line: " << line << std::endl;
	}
}
