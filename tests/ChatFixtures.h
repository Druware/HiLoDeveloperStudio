/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_FIXTURES_H
#define CHAT_FIXTURES_H


#include <string>
#include <vector>

#include <cppunit/TestAssert.h>

#include "ChatCompletions.h"
#include "ChatProtocol.h"
#include "SseParser.h"
#include "TestUtilities.h"


// The recorded Messages API streams in tests/fixtures/chat, for the chat
// tests, and the Chat Completions streams there (openai-*.sse).


namespace HiLoTest {


// The events of the fixture tests/fixtures/chat/<name>, fed line by line
// through an SseParser, as the transport feeds curl's output. The fixture
// must exist and hold nothing but events.
inline std::vector<HiLo::SseEvent>
ChatFixtureEvents(const std::string& name)
{
	std::string text = ReadTextFile(SourcePath("tests/fixtures/chat/"
		+ name));
	CPPUNIT_ASSERT_MESSAGE(name + " is missing or empty", !text.empty());

	HiLo::SseParser parser;
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		parser.AddLine(text.substr(start, end - start));
		start = end + 1;
	}
	parser.Finish();
	CPPUNIT_ASSERT_MESSAGE(name + " has stray lines",
		parser.StrayLines().empty());

	std::vector<HiLo::SseEvent> events;
	HiLo::SseEvent event;
	while (parser.NextEvent(event))
		events.push_back(event);
	return events;
}


// The message assembled from every event of the fixture, which must not
// fail.
inline HiLo::ChatMessage
ChatFixtureMessage(const std::string& name)
{
	HiLo::ChatStreamAssembler assembler;
	for (const HiLo::SseEvent& event : ChatFixtureEvents(name))
		assembler.HandleEvent(event);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(name, std::string(), assembler.Error());
	CPPUNIT_ASSERT_MESSAGE(name, assembler.IsComplete());
	return assembler.Message();
}


// The same for a Chat Completions fixture.
inline HiLo::ChatMessage
ChatCompletionsFixtureMessage(const std::string& name)
{
	HiLo::ChatCompletionsAssembler assembler;
	for (const HiLo::SseEvent& event : ChatFixtureEvents(name))
		assembler.HandleEvent(event);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(name, std::string(), assembler.Error());
	CPPUNIT_ASSERT_MESSAGE(name, assembler.IsComplete());
	return assembler.Message();
}


} // namespace HiLoTest


#endif // CHAT_FIXTURES_H
