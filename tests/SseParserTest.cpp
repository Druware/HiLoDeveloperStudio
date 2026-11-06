/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SseParserTest.h"

#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "SseParser.h"


using namespace HiLo;


// The data of a stream recorded from "curl -N" against the Messages API
// with "stream": true, one constant per event.
static const std::string kMessageStart =
	"{\"type\":\"message_start\",\"message\":{\"id\":"
	"\"msg_01VWzBQ9qHYmLHvDbZ7pXk3N\",\"type\":\"message\",\"role\":"
	"\"assistant\",\"model\":\"claude-opus-5-5\",\"content\":[],"
	"\"stop_reason\":null,\"stop_sequence\":null,\"usage\":"
	"{\"input_tokens\":21,\"cache_creation_input_tokens\":0,"
	"\"cache_read_input_tokens\":0,\"output_tokens\":3}}}";
static const std::string kContentBlockStart =
	"{\"type\":\"content_block_start\",\"index\":0,\"content_block\":"
	"{\"type\":\"text\",\"text\":\"\"}}";
static const std::string kPing = "{\"type\": \"ping\"}";
static const std::string kFirstDelta =
	"{\"type\":\"content_block_delta\",\"index\":0,\"delta\":"
	"{\"type\":\"text_delta\",\"text\":\"Hello\"}}";
static const std::string kSecondDelta =
	"{\"type\":\"content_block_delta\",\"index\":0,\"delta\":"
	"{\"type\":\"text_delta\",\"text\":\", world: \\\"data: x\\\"\\n\"}}";
static const std::string kContentBlockStop =
	"{\"type\":\"content_block_stop\",\"index\":0}";
static const std::string kMessageDelta =
	"{\"type\":\"message_delta\",\"delta\":{\"stop_reason\":\"end_turn\","
	"\"stop_sequence\":null},\"usage\":{\"output_tokens\":12}}";
static const std::string kMessageStop = "{\"type\":\"message_stop\"}";


// Feeds text line by line, as ProcessRunner hands it over: split at '\n'
// with the line ends removed. Returns how many lines made an event ready.
static int32_t
Feed(SseParser& parser, const std::string& text)
{
	int32_t ready = 0;
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		if (parser.AddLine(text.substr(start, end - start)))
			ready++;
		start = end + 1;
	}
	return ready;
}


// Takes every ready event and describes it as "<event>|<data>", one per
// line, so failures print readably.
static std::string
TakeEvents(SseParser& parser)
{
	std::string description;
	SseEvent event;
	while (parser.NextEvent(event))
		description += event.event + "|" + event.data + "\n";
	return description;
}


static std::string
Join(const std::vector<std::string>& lines)
{
	std::string text;
	for (const std::string& line : lines)
		text += line + "\n";
	return text;
}


SseParserTest::SseParserTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
SseParserTest::TestSingleEvent()
{
	SseParser parser;
	SseEvent event;
	CPPUNIT_ASSERT(!parser.NextEvent(event));

	CPPUNIT_ASSERT(!parser.AddLine("event: message_stop"));
	CPPUNIT_ASSERT(!parser.AddLine("data: {\"type\":\"message_stop\"}"));
	CPPUNIT_ASSERT(!parser.NextEvent(event));
	CPPUNIT_ASSERT(parser.AddLine(""));

	CPPUNIT_ASSERT(parser.NextEvent(event));
	CPPUNIT_ASSERT_EQUAL(std::string("message_stop"), event.event);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"message_stop\"}"),
		event.data);
	CPPUNIT_ASSERT(!parser.NextEvent(event));
	CPPUNIT_ASSERT(parser.StrayLines().empty());

	// A later event type replaces an earlier one.
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser,
		"event: first\nevent: second\ndata: x\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("second|x\n"), TakeEvents(parser));
}


void
SseParserTest::TestMultiLineData()
{
	// One space after the colon is removed, no more; "data:" alone is an
	// empty data line.
	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser,
		"data: first\n"
		"data:second\n"
		"data:  indented\n"
		"data:\n"
		"data: \n"
		"data: last: with a colon\n"
		"\n"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("|first\nsecond\n indented\n\n\nlast: with a colon\n"),
		TakeEvents(parser));
	CPPUNIT_ASSERT(parser.StrayLines().empty());
}


void
SseParserTest::TestEventWithoutType()
{
	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser, "data: alone\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("|alone\n"), TakeEvents(parser));

	// The type does not carry over to the next event, and "event:" alone
	// gives an empty one.
	CPPUNIT_ASSERT_EQUAL(3, Feed(parser,
		"event: typed\ndata: 1\n\n"
		"data: 2\n\n"
		"event:\ndata: 3\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("typed|1\n|2\n|3\n"),
		TakeEvents(parser));
}


void
SseParserTest::TestComments()
{
	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser,
		": keep-alive\n"
		":\n"
		"event: e\n"
		"data: x\n"
		":data: not data\n"
		"data: y\n"
		"\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("e|x\ny\n"), TakeEvents(parser));

	// A comment alone does not make an event.
	CPPUNIT_ASSERT_EQUAL(0, Feed(parser, ": ping\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string(), TakeEvents(parser));
	CPPUNIT_ASSERT(parser.StrayLines().empty());
}


void
SseParserTest::TestIgnoredFields()
{
	// "id" and "retry" are part of the protocol and ignored here; unknown
	// field names (field names are case-sensitive) are ignored for the
	// events but reported as stray lines.
	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser,
		"id: 7\n"
		"retry: 3000\n"
		"event: e\n"
		"x-custom: value\n"
		"Data: not data\n"
		"data: d\n"
		"id\n"
		"\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("e|d\n"), TakeEvents(parser));
	CPPUNIT_ASSERT_EQUAL(std::string("x-custom: value\nData: not data\nid\n"),
		Join(parser.StrayLines()));

	// Fields that are ignored do not make an event either.
	CPPUNIT_ASSERT_EQUAL(0, Feed(parser, "id: 8\nretry: 10\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string(), TakeEvents(parser));
}


void
SseParserTest::TestCarriageReturn()
{
	SseParser parser;
	CPPUNIT_ASSERT(!parser.AddLine("event: ping\r"));
	CPPUNIT_ASSERT(!parser.AddLine("data: {}\r"));
	CPPUNIT_ASSERT(parser.AddLine("\r"));
	CPPUNIT_ASSERT_EQUAL(std::string("ping|{}\n"), TakeEvents(parser));

	// Only one is stripped, and stray lines lose theirs too.
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser,
		"data: a\r\r\n"
		"oops\r\n"
		"\r\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("|a\r\n"), TakeEvents(parser));
	CPPUNIT_ASSERT_EQUAL(std::string("oops\n"), Join(parser.StrayLines()));
}


void
SseParserTest::TestFinishCompletesPending()
{
	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser,
		"event: one\ndata: 1\n\n"
		"event: message_stop\ndata: {\"type\":\"message_stop\"}\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("one|1\n"), TakeEvents(parser));

	parser.Finish();
	CPPUNIT_ASSERT_EQUAL(
		std::string("message_stop|{\"type\":\"message_stop\"}\n"),
		TakeEvents(parser));

	// Nothing is pending any more.
	parser.Finish();
	CPPUNIT_ASSERT_EQUAL(std::string(), TakeEvents(parser));

	// An event already ready is still there after Finish().
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser, "data: ready\n\ndata: pending\n"));
	parser.Finish();
	CPPUNIT_ASSERT_EQUAL(std::string("|ready\n|pending\n"),
		TakeEvents(parser));
}


void
SseParserTest::TestEmptyEventDropped()
{
	SseParser parser;
	CPPUNIT_ASSERT(!parser.AddLine("event: lonely"));
	CPPUNIT_ASSERT(!parser.AddLine(""));
	CPPUNIT_ASSERT_EQUAL(std::string(), TakeEvents(parser));

	// Its type is dropped with it.
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser, "data: x\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("|x\n"), TakeEvents(parser));

	// Blank lines alone, and Finish() with only a type pending, make none.
	CPPUNIT_ASSERT_EQUAL(0, Feed(parser, "\n\n\n"));
	CPPUNIT_ASSERT(!parser.AddLine("event: unfinished"));
	parser.Finish();
	CPPUNIT_ASSERT_EQUAL(std::string(), TakeEvents(parser));

	// An empty data line is data: that event is not dropped.
	CPPUNIT_ASSERT_EQUAL(1, Feed(parser, "event: empty\ndata:\n\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("empty|\n"), TakeEvents(parser));
}


void
SseParserTest::TestStrayLines()
{
	// What curl prints for a 401 response and for a host it cannot
	// resolve, between and around events.
	const std::string errorBody = "{\"type\":\"error\",\"error\":{\"type\":"
		"\"authentication_error\",\"message\":\"invalid x-api-key\"}}";
	const std::string curlError
		= "curl: (6) Could not resolve host: api.anthropic.com";
	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(2, Feed(parser,
		errorBody + "\n"
		"event: e\n"
		+ curlError + "\n"
		"data: kept\n"
		"\n"
		"  \"type\": \"error\",\n"
		"}\n"
		"Warning: Failed to open the file out.txt\n"
		"data: after\n"
		"\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("e|kept\n|after\n"), TakeEvents(parser));
	CPPUNIT_ASSERT_EQUAL(errorBody + "\n" + curlError + "\n"
		"  \"type\": \"error\",\n"
		"}\n"
		"Warning: Failed to open the file out.txt\n",
		Join(parser.StrayLines()));

	// A stray line does not end the pending event.
	CPPUNIT_ASSERT_EQUAL(0, Feed(parser, "data: one\nnoise\ndata: two\n"));
	parser.Finish();
	CPPUNIT_ASSERT_EQUAL(std::string("|one\ntwo\n"), TakeEvents(parser));
	CPPUNIT_ASSERT_EQUAL((size_t)6, parser.StrayLines().size());
	CPPUNIT_ASSERT_EQUAL(std::string("noise"), parser.StrayLines().back());
}


void
SseParserTest::TestAnthropicSample()
{
	const std::string stream =
		"event: message_start\n"
		"data: " + kMessageStart + "\n"
		"\n"
		"event: content_block_start\n"
		"data: " + kContentBlockStart + "\n"
		"\n"
		"event: ping\n"
		"data: " + kPing + "\n"
		"\n"
		"event: content_block_delta\n"
		"data: " + kFirstDelta + "\n"
		"\n"
		"event: content_block_delta\n"
		"data: " + kSecondDelta + "\n"
		"\n"
		"event: content_block_stop\n"
		"data: " + kContentBlockStop + "\n"
		"\n"
		"event: message_delta\n"
		"data: " + kMessageDelta + "\n"
		"\n"
		"event: message_stop\n"
		"data: " + kMessageStop + "\n"
		"\n";

	SseParser parser;
	CPPUNIT_ASSERT_EQUAL(8, Feed(parser, stream));
	parser.Finish();

	const std::vector<SseEvent> expected = {
		{ "message_start", kMessageStart },
		{ "content_block_start", kContentBlockStart },
		{ "ping", kPing },
		{ "content_block_delta", kFirstDelta },
		{ "content_block_delta", kSecondDelta },
		{ "content_block_stop", kContentBlockStop },
		{ "message_delta", kMessageDelta },
		{ "message_stop", kMessageStop }
	};
	for (const SseEvent& want : expected) {
		SseEvent event;
		CPPUNIT_ASSERT_MESSAGE(want.event, parser.NextEvent(event));
		CPPUNIT_ASSERT_EQUAL(want.event, event.event);
		CPPUNIT_ASSERT_EQUAL(want.data, event.data);
	}
	SseEvent event;
	CPPUNIT_ASSERT(!parser.NextEvent(event));
	CPPUNIT_ASSERT(parser.StrayLines().empty());
}


CppUnit::Test*
SseParserTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("SseParserTest");
	suite->addTest(new CppUnit::TestCaller<SseParserTest>("SingleEvent",
		&SseParserTest::TestSingleEvent));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>("MultiLineData",
		&SseParserTest::TestMultiLineData));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>(
		"EventWithoutType", &SseParserTest::TestEventWithoutType));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>("Comments",
		&SseParserTest::TestComments));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>("IgnoredFields",
		&SseParserTest::TestIgnoredFields));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>(
		"CarriageReturn", &SseParserTest::TestCarriageReturn));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>(
		"FinishCompletesPending",
		&SseParserTest::TestFinishCompletesPending));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>(
		"EmptyEventDropped", &SseParserTest::TestEmptyEventDropped));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>("StrayLines",
		&SseParserTest::TestStrayLines));
	suite->addTest(new CppUnit::TestCaller<SseParserTest>(
		"AnthropicSample", &SseParserTest::TestAnthropicSample));
	return suite;
}
