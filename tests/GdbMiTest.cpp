/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GdbMiTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "GdbMi.h"
#include "TestPrinters.h"


using namespace HiLo;


static MiRecord
Parse(const std::string& line)
{
	MiRecord record;
	CPPUNIT_ASSERT(ParseMiLine(line, record));
	return record;
}


static bool
IsKind(const MiRecord& record, MiRecord::Kind kind)
{
	return record.kind == kind;
}


GdbMiTest::GdbMiTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
GdbMiTest::TestBreakpointResult()
{
	MiRecord record = Parse("^done,bkpt={number=\"1\",type=\"breakpoint\","
		"disp=\"keep\",enabled=\"y\",addr=\"0x0000000000000879\","
		"func=\"main()\",file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"thread-groups=[\"i1\"],times=\"0\",original-location=\"main\"}\n");
	CPPUNIT_ASSERT(IsKind(record, MiRecord::Kind::Result));
	CPPUNIT_ASSERT_EQUAL(std::string(""), record.token);
	CPPUNIT_ASSERT_EQUAL(std::string("done"), record.className);
	CPPUNIT_ASSERT_EQUAL(MiValue::Type::Tuple, record.results.type);
	CPPUNIT_ASSERT_EQUAL(size_t(1), record.results.results.size());

	const MiValue* breakpoint = record.results.Find("bkpt");
	CPPUNIT_ASSERT(breakpoint != nullptr);
	CPPUNIT_ASSERT_EQUAL(MiValue::Type::Tuple, breakpoint->type);
	CPPUNIT_ASSERT_EQUAL(size_t(12), breakpoint->results.size());
	CPPUNIT_ASSERT_EQUAL(std::string("1"), breakpoint->String("number"));
	CPPUNIT_ASSERT_EQUAL(std::string("main()"), breakpoint->String("func"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/Sources/stubborn/src/main.cpp"),
		breakpoint->String("fullname"));
	CPPUNIT_ASSERT_EQUAL(std::string("8"), breakpoint->String("line"));
	CPPUNIT_ASSERT_EQUAL(std::string("main"),
		breakpoint->String("original-location"));
	CPPUNIT_ASSERT_EQUAL(std::string("fallback"),
		breakpoint->String("missing", "fallback"));
	CPPUNIT_ASSERT_EQUAL(std::string("list"),
		breakpoint->String("thread-groups", "list"));

	const MiValue* groups = breakpoint->Find("thread-groups");
	CPPUNIT_ASSERT(groups != nullptr);
	CPPUNIT_ASSERT_EQUAL(MiValue::Type::List, groups->type);
	CPPUNIT_ASSERT_EQUAL(size_t(1), groups->values.size());
	CPPUNIT_ASSERT(groups->results.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("i1"), groups->values[0].string);
}


void
GdbMiTest::TestNotifyAndExecRecords()
{
	MiRecord started = Parse("=thread-group-started,id=\"i1\","
		"pid=\"256353\"");
	CPPUNIT_ASSERT(IsKind(started, MiRecord::Kind::Notify));
	CPPUNIT_ASSERT_EQUAL(std::string("thread-group-started"),
		started.className);
	CPPUNIT_ASSERT_EQUAL(std::string("i1"), started.results.String("id"));
	CPPUNIT_ASSERT_EQUAL(std::string("256353"), started.results.String("pid"));

	MiRecord running = Parse("*running,thread-id=\"all\"");
	CPPUNIT_ASSERT(IsKind(running, MiRecord::Kind::Exec));
	CPPUNIT_ASSERT_EQUAL(std::string("running"), running.className);
	CPPUNIT_ASSERT_EQUAL(std::string("all"),
		running.results.String("thread-id"));

	MiRecord library = Parse("=library-loaded,id=\"commpage\","
		"target-name=\"commpage\",host-name=\"commpage\","
		"symbols-loaded=\"0\",thread-group=\"i1\","
		"ranges=[{from=\"0x00007ffffd7f2000\",to=\"0x00007ffffd7fa000\"}]");
	CPPUNIT_ASSERT(IsKind(library, MiRecord::Kind::Notify));
	CPPUNIT_ASSERT_EQUAL(std::string("library-loaded"), library.className);
	CPPUNIT_ASSERT_EQUAL(size_t(6), library.results.results.size());
	const MiValue* ranges = library.results.Find("ranges");
	CPPUNIT_ASSERT(ranges != nullptr && ranges->type == MiValue::Type::List);
	if (ranges->values.size() == 1) {
		CPPUNIT_ASSERT_EQUAL(MiValue::Type::Tuple, ranges->values[0].type);
		CPPUNIT_ASSERT_EQUAL(std::string("0x00007ffffd7fa000"),
			ranges->values[0].String("to"));
	}

	MiRecord status = Parse("+download,section=\".text\"");
	CPPUNIT_ASSERT(IsKind(status, MiRecord::Kind::Status));
	CPPUNIT_ASSERT_EQUAL(std::string("download"), status.className);

	MiRecord withToken = Parse("42^running");
	CPPUNIT_ASSERT(IsKind(withToken, MiRecord::Kind::Result));
	CPPUNIT_ASSERT_EQUAL(std::string("42"), withToken.token);
	CPPUNIT_ASSERT_EQUAL(std::string("running"), withToken.className);
	CPPUNIT_ASSERT_EQUAL(MiValue::Type::Tuple, withToken.results.type);
	CPPUNIT_ASSERT(withToken.results.results.empty());
}


void
GdbMiTest::TestStoppedRecords()
{
	MiRecord hit = Parse("*stopped,reason=\"breakpoint-hit\",disp=\"keep\","
		"bkptno=\"1\",frame={addr=\"0x0000000000600879\",func=\"main\","
		"args=[],file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"");
	CPPUNIT_ASSERT(IsKind(hit, MiRecord::Kind::Exec));
	CPPUNIT_ASSERT_EQUAL(std::string("stopped"), hit.className);
	CPPUNIT_ASSERT_EQUAL(std::string("breakpoint-hit"),
		hit.results.String("reason"));
	CPPUNIT_ASSERT_EQUAL(std::string("all"),
		hit.results.String("stopped-threads"));
	const MiValue* frame = hit.results.Find("frame");
	CPPUNIT_ASSERT(frame != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("main"), frame->String("func"));
	CPPUNIT_ASSERT_EQUAL(std::string("8"), frame->String("line"));
	const MiValue* args = frame->Find("args");
	CPPUNIT_ASSERT(args != nullptr && args->type == MiValue::Type::List
		&& args->values.empty() && args->results.empty());

	MiRecord step = Parse("*stopped,reason=\"end-stepping-range\","
		"frame={addr=\"0x000000000060087e\",func=\"main\",args=[],"
		"file=\"main.cpp\",fullname=\"/boot/home/main.cpp\",line=\"9\","
		"arch=\"i386:x86-64\"},thread-id=\"1\",stopped-threads=\"all\"");
	CPPUNIT_ASSERT_EQUAL(std::string("end-stepping-range"),
		step.results.String("reason"));
	CPPUNIT_ASSERT(step.results.Find("frame") != nullptr);
}


void
GdbMiTest::TestListsOfResultsAndValues()
{
	MiRecord stack = Parse("^done,stack=[frame={level=\"0\","
		"addr=\"0x0000000000600879\",func=\"main\","
		"file=\"/boot/home/Sources/stubborn/src/main.cpp\","
		"fullname=\"/boot/home/Sources/stubborn/src/main.cpp\",line=\"8\","
		"arch=\"i386:x86-64\"},frame={level=\"1\",addr=\"0x1\","
		"func=\"_start\",arch=\"i386:x86-64\"}]");
	const MiValue* frames = stack.results.Find("stack");
	CPPUNIT_ASSERT(frames != nullptr);
	CPPUNIT_ASSERT_EQUAL(MiValue::Type::List, frames->type);
	CPPUNIT_ASSERT(frames->values.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(2), frames->results.size());
	CPPUNIT_ASSERT_EQUAL(std::string("frame"), frames->results[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("0"),
		frames->results[0].value.String("level"));
	CPPUNIT_ASSERT_EQUAL(std::string("_start"),
		frames->results[1].value.String("func"));
	CPPUNIT_ASSERT_EQUAL(std::string("none"),
		frames->results[1].value.String("file", "none"));

	MiRecord variables = Parse("^done,variables=[{name=\"x\",type=\"int\","
		"value=\"1\"},{name=\"p\",type=\"char *\",value=\"0x0\"}]");
	const MiValue* list = variables.results.Find("variables");
	CPPUNIT_ASSERT(list != nullptr);
	CPPUNIT_ASSERT(list->results.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(2), list->values.size());
	CPPUNIT_ASSERT_EQUAL(std::string("x"), list->values[0].String("name"));
	CPPUNIT_ASSERT_EQUAL(std::string("1"), list->values[0].String("value"));
	CPPUNIT_ASSERT_EQUAL(std::string("char *"), list->values[1].String("type"));
	CPPUNIT_ASSERT_EQUAL(std::string("0x0"), list->values[1].String("value"));
}


void
GdbMiTest::TestStreamsAndEscapes()
{
	MiRecord console = Parse("~\"Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\\n\"");
	CPPUNIT_ASSERT(IsKind(console, MiRecord::Kind::Console));
	CPPUNIT_ASSERT_EQUAL(std::string("Breakpoint 1, main () at "
		"/boot/home/Sources/stubborn/src/main.cpp:8\n"),
		console.text);
	CPPUNIT_ASSERT_EQUAL(MiValue::Type::Tuple, console.results.type);

	MiRecord target = Parse("@\"tab\\there\\\\ \\\"quoted\\\" \\101\\0102\"");
	CPPUNIT_ASSERT(IsKind(target, MiRecord::Kind::Target));
	CPPUNIT_ASSERT_EQUAL(std::string("tab\there\\ \"quoted\" A\b2"),
		target.text);

	MiRecord log = Parse("&\"-exec-run\\n\"\r\n");
	CPPUNIT_ASSERT(IsKind(log, MiRecord::Kind::Log));
	CPPUNIT_ASSERT_EQUAL(std::string("-exec-run\n"), log.text);

	MiRecord error = Parse("^error,msg=\"No symbol \\\"foo\\\" in current "
		"context.\"");
	CPPUNIT_ASSERT(IsKind(error, MiRecord::Kind::Result));
	CPPUNIT_ASSERT_EQUAL(std::string("error"), error.className);
	CPPUNIT_ASSERT_EQUAL(std::string("No symbol \"foo\" in current context."),
		error.results.String("msg"));
}


void
GdbMiTest::TestPromptExitAndOtherLines()
{
	CPPUNIT_ASSERT(IsKind(Parse("(gdb) "), MiRecord::Kind::Prompt));
	CPPUNIT_ASSERT(IsKind(Parse("(gdb)"), MiRecord::Kind::Prompt));

	MiRecord exit = Parse("^exit");
	CPPUNIT_ASSERT(IsKind(exit, MiRecord::Kind::Result));
	CPPUNIT_ASSERT_EQUAL(std::string("exit"), exit.className);
	CPPUNIT_ASSERT(exit.results.results.empty());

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
		CPPUNIT_ASSERT_MESSAGE(std::string("line: ") + line,
			IsKind(record, MiRecord::Kind::Other));
		CPPUNIT_ASSERT_EQUAL(std::string(line), record.text);
		CPPUNIT_ASSERT(record.results.results.empty());
	}
}


CppUnit::Test*
GdbMiTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("GdbMiTest");
	suite->addTest(new CppUnit::TestCaller<GdbMiTest>("BreakpointResult",
		&GdbMiTest::TestBreakpointResult));
	suite->addTest(new CppUnit::TestCaller<GdbMiTest>("NotifyAndExecRecords",
		&GdbMiTest::TestNotifyAndExecRecords));
	suite->addTest(new CppUnit::TestCaller<GdbMiTest>("StoppedRecords",
		&GdbMiTest::TestStoppedRecords));
	suite->addTest(new CppUnit::TestCaller<GdbMiTest>("ListsOfResultsAndValues",
		&GdbMiTest::TestListsOfResultsAndValues));
	suite->addTest(new CppUnit::TestCaller<GdbMiTest>("StreamsAndEscapes",
		&GdbMiTest::TestStreamsAndEscapes));
	suite->addTest(new CppUnit::TestCaller<GdbMiTest>("PromptExitAndOtherLines",
		&GdbMiTest::TestPromptExitAndOtherLines));
	return suite;
}
