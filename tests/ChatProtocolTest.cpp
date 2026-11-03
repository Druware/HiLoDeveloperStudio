/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatProtocolTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatFixtures.h"
#include "ChatProtocol.h"
#include "Json.h"
#include "SseParser.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


typedef ChatStreamAssembler::Change Change;


static const char* const kTools =
	"[{\"name\":\"read_file\",\"description\":\"Reads a file of the "
	"project.\",\"input_schema\":{\"type\":\"object\",\"properties\":"
	"{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}},"
	"{\"name\":\"search_project\",\"description\":\"Searches the project's "
	"files.\",\"input_schema\":{\"type\":\"object\",\"properties\":"
	"{\"query\":{\"type\":\"string\"}},\"required\":[\"query\"]}}]";


// Parses text, which must be valid JSON.
static JsonValue
Parsed(const std::string& text)
{
	JsonValue value;
	std::string error;
	bool parsed = ParseJson(text, value, error);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(text, std::string(), error);
	CPPUNIT_ASSERT(parsed);
	return value;
}


// The keys of an object, each followed by a space.
static std::string
Keys(const JsonValue& object)
{
	std::string keys;
	for (const JsonMember& member : object.Members())
		keys += member.key + " ";
	return keys;
}


static ChatMessage
TextMessage(const std::string& role, const std::string& text)
{
	ChatContentBlock block;
	block.type = "text";
	block.text = text;
	ChatMessage message;
	message.role = role;
	message.blocks.push_back(block);
	return message;
}


static std::string
ChangeName(Change change)
{
	switch (change) {
		case Change::None:
			return "None";
		case Change::Started:
			return "Started";
		case Change::TextDelta:
			return "TextDelta";
		case Change::BlockStarted:
			return "BlockStarted";
		case Change::BlockEnded:
			return "BlockEnded";
		case Change::Completed:
			return "Completed";
		case Change::Failed:
			return "Failed";
	}
	return "?";
}


// Feeds event to assembler and describes the change it made, with the
// block for the block changes, as in "BlockStarted:2" or "TextDelta:1".
static std::string
Handle(ChatStreamAssembler& assembler, const SseEvent& event)
{
	assembler.HandleEvent(event);
	Change change = assembler.LastChange();
	std::string description = ChangeName(change);
	if (change == Change::TextDelta || change == Change::BlockStarted
		|| change == Change::BlockEnded)
		description += ":" + std::to_string(assembler.LastBlockIndex());
	return description;
}


// Feeds every event of the fixture name to assembler and returns the
// descriptions of the changes, separated by spaces. The text deltas are
// collected in textDeltas.
static std::string
Assemble(const std::string& name, ChatStreamAssembler& assembler,
	std::vector<std::string>* textDeltas = nullptr)
{
	std::string changes;
	for (const SseEvent& event : ChatFixtureEvents(name)) {
		if (!changes.empty())
			changes += " ";
		changes += Handle(assembler, event);
		if (textDeltas != nullptr
			&& assembler.LastChange() == Change::TextDelta)
			textDeltas->push_back(assembler.LastTextDelta());
	}
	return changes;
}


ChatProtocolTest::ChatProtocolTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatProtocolTest::TestBuildRequestShape()
{
	ChatRequestOptions options;
	options.model = "claude-opus-5-5";
	options.systemPrompt = "You are the assistant of HaikuCode.";
	std::vector<ChatMessage> messages = {
		TextMessage("user", "What does main.cpp do?"),
		TextMessage("assistant", "It starts the app."),
		TextMessage("user", "Thanks.")
	};
	std::string body = BuildMessagesRequest(options, Parsed(kTools),
		messages);

	// Compact, and the same text when parsed and written again.
	JsonValue request = Parsed(body);
	CPPUNIT_ASSERT_EQUAL(request.Serialize(), body);
	CPPUNIT_ASSERT(body.find('\n') == std::string::npos);

	CPPUNIT_ASSERT_EQUAL(std::string("model max_tokens stream system "
		"output_config tools messages fallbacks cache_control "),
		Keys(request));
	CPPUNIT_ASSERT_EQUAL(std::string("claude-opus-5-5"),
		request.StringAt("model"));
	CPPUNIT_ASSERT_EQUAL(64000.0, request.NumberAt("max_tokens"));
	CPPUNIT_ASSERT(request.Find("stream")->IsBool());
	CPPUNIT_ASSERT(request.BoolAt("stream"));

	const JsonValue* system = request.Find("system");
	CPPUNIT_ASSERT(system->IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)1, system->Size());
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"text\",\"text\":"
		"\"You are the assistant of HaikuCode.\"}"),
		system->At(0).Serialize());

	CPPUNIT_ASSERT_EQUAL(std::string("{\"effort\":\"high\"}"),
		request.Find("output_config")->Serialize());

	// Each tool as given, with eager_input_streaming added at the end.
	const JsonValue* tools = request.Find("tools");
	CPPUNIT_ASSERT(tools->IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)2, tools->Size());
	JsonValue given = Parsed(kTools);
	for (size_t i = 0; i < 2; i++) {
		const JsonValue& tool = tools->At(i);
		CPPUNIT_ASSERT_EQUAL(std::string("name description input_schema "
			"eager_input_streaming "), Keys(tool));
		CPPUNIT_ASSERT(tool.Find("eager_input_streaming")->IsBool());
		CPPUNIT_ASSERT(tool.BoolAt("eager_input_streaming"));
		CPPUNIT_ASSERT_EQUAL(given.At(i).Find("input_schema")->Serialize(),
			tool.Find("input_schema")->Serialize());
		CPPUNIT_ASSERT_EQUAL(given.At(i).StringAt("name"),
			tool.StringAt("name"));
	}

	const JsonValue* list = request.Find("messages");
	CPPUNIT_ASSERT(list->IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)3, list->Size());
	CPPUNIT_ASSERT_EQUAL(std::string("{\"role\":\"user\",\"content\":"
		"[{\"type\":\"text\",\"text\":\"What does main.cpp do?\"}]}"),
		list->At(0).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("assistant"),
		list->At(1).StringAt("role"));
	CPPUNIT_ASSERT_EQUAL(std::string("user"), list->At(2).StringAt("role"));

	CPPUNIT_ASSERT_EQUAL(std::string("default"),
		request.StringAt("fallbacks"));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"ephemeral\"}"),
		request.Find("cache_control")->Serialize());

	// Never thinking, sampling parameters or other keys.
	CPPUNIT_ASSERT(request.Find("thinking") == nullptr);
	CPPUNIT_ASSERT(request.Find("temperature") == nullptr);
	CPPUNIT_ASSERT(request.Find("top_p") == nullptr);
	CPPUNIT_ASSERT(request.Find("top_k") == nullptr);
}


void
ChatProtocolTest::TestBuildRequestOmissions()
{
	ChatRequestOptions options;
	options.model = "claude-haiku-5-5";
	options.effort = "";
	options.fallbacks = false;
	std::vector<ChatMessage> messages = { TextMessage("user", "Hi") };

	JsonValue request = Parsed(BuildMessagesRequest(options,
		JsonValue::Array(), messages));
	CPPUNIT_ASSERT_EQUAL(std::string("model max_tokens stream messages "
		"cache_control "), Keys(request));
	CPPUNIT_ASSERT_EQUAL(std::string("claude-haiku-5-5"),
		request.StringAt("model"));

	// No tools at all, and another maximum.
	options.maxTokens = 1024;
	request = Parsed(BuildMessagesRequest(options, JsonValue(), messages));
	CPPUNIT_ASSERT_EQUAL(std::string("model max_tokens stream messages "
		"cache_control "), Keys(request));
	CPPUNIT_ASSERT_EQUAL(1024.0, request.NumberAt("max_tokens"));

	// The options alone bring back what they ask for.
	options.effort = "low";
	request = Parsed(BuildMessagesRequest(options, JsonValue(), messages));
	CPPUNIT_ASSERT_EQUAL(std::string("model max_tokens stream "
		"output_config messages cache_control "), Keys(request));
	options.fallbacks = true;
	options.systemPrompt = "Be brief.";
	request = Parsed(BuildMessagesRequest(options, JsonValue(), messages));
	CPPUNIT_ASSERT_EQUAL(std::string("model max_tokens stream system "
		"output_config messages fallbacks cache_control "), Keys(request));
}


void
ChatProtocolTest::TestBlocksToJson()
{
	ChatContentBlock text;
	text.type = "text";
	text.text = "Say \"hi\"\n";
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"text\",\"text\":"
		"\"Say \\\"hi\\\"\\n\"}"), text.ToJson().Serialize());

	ChatContentBlock thinking;
	thinking.type = "thinking";
	thinking.signature = "EqQBCkgIARABGAIiQL+/v8=";
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"thinking\",\"thinking\":"
		"\"\",\"signature\":\"EqQBCkgIARABGAIiQL+/v8=\"}"),
		thinking.ToJson().Serialize());

	ChatContentBlock toolUse;
	toolUse.type = "tool_use";
	toolUse.id = "toolu_01VbN7xKq2Rm4TjW8sYzLp3D";
	toolUse.name = "read_file";
	toolUse.inputJson = "{\"path\": \"src/main.cpp\"}";
	toolUse.input = Parsed(toolUse.inputJson);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"tool_use\",\"id\":"
		"\"toolu_01VbN7xKq2Rm4TjW8sYzLp3D\",\"name\":\"read_file\","
		"\"input\":{\"path\":\"src/main.cpp\"}}"),
		toolUse.ToJson().Serialize());

	// An invalid input is sent as {}.
	toolUse.inputJson = "{\"path\": \"src/ma";
	toolUse.input = JsonValue();
	toolUse.inputInvalid = true;
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"tool_use\",\"id\":"
		"\"toolu_01VbN7xKq2Rm4TjW8sYzLp3D\",\"name\":\"read_file\","
		"\"input\":{}}"), toolUse.ToJson().Serialize());

	ChatContentBlock result;
	result.type = "tool_result";
	result.toolUseId = "toolu_01VbN7xKq2Rm4TjW8sYzLp3D";
	result.content = "int main() {}";
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"tool_result\","
		"\"tool_use_id\":\"toolu_01VbN7xKq2Rm4TjW8sYzLp3D\",\"content\":"
		"\"int main() {}\"}"), result.ToJson().Serialize());
	result.content = "No such file.";
	result.isError = true;
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"tool_result\","
		"\"tool_use_id\":\"toolu_01VbN7xKq2Rm4TjW8sYzLp3D\",\"content\":"
		"\"No such file.\",\"is_error\":true}"),
		result.ToJson().Serialize());

	// A block of another type is replayed as it came.
	std::string redacted = "{\"type\":\"redacted_thinking\",\"data\":"
		"\"EmwKAhgBEgy3va3pzix/LafPsn4aDFIT2Xlxh0L5L8rLVyIwxtE3rAFBa8cr\"}";
	ChatContentBlock other;
	other.type = "redacted_thinking";
	other.raw = Parsed(redacted);
	CPPUNIT_ASSERT_EQUAL(redacted, other.ToJson().Serialize());

	ChatMessage message;
	message.role = "assistant";
	message.stopReason = "tool_use";
	message.blocks = { thinking, text, other };
	CPPUNIT_ASSERT_EQUAL("{\"role\":\"assistant\",\"content\":["
		+ thinking.ToJson().Serialize() + "," + text.ToJson().Serialize()
		+ "," + redacted + "]}", message.ToJson().Serialize());
}


void
ChatProtocolTest::TestAssembleTextReply()
{
	ChatStreamAssembler assembler;
	std::vector<std::string> deltas;
	CPPUNIT_ASSERT_EQUAL(std::string("Started BlockStarted:0 None "
		"TextDelta:0 TextDelta:0 BlockEnded:0 None Completed"),
		Assemble("text-reply.sse", assembler, &deltas));
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT(!assembler.IsFailed());
	CPPUNIT_ASSERT_EQUAL(std::string(), assembler.Error());

	CPPUNIT_ASSERT_EQUAL((size_t)2, deltas.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Hello! I can read, search and"),
		deltas[0]);
	CPPUNIT_ASSERT_EQUAL(std::string(" edit the files of this project."),
		deltas[1]);

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("assistant"), message.role);
	CPPUNIT_ASSERT_EQUAL(std::string("end_turn"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL(std::string(), message.stopCategory);
	CPPUNIT_ASSERT_EQUAL((size_t)1, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("text"), message.blocks[0].type);
	CPPUNIT_ASSERT_EQUAL(std::string("Hello! I can read, search and edit "
		"the files of this project."), message.blocks[0].text);
	CPPUNIT_ASSERT(assembler.StopDetails().IsNull());

	CPPUNIT_ASSERT_EQUAL(std::string("claude-opus-5-5"), assembler.Model());
	CPPUNIT_ASSERT_EQUAL(std::string("msg_01HCq7nXbQ2kVJtW5rY8LmPz"),
		assembler.MessageId());
	ChatUsage usage = assembler.Usage();
	CPPUNIT_ASSERT_EQUAL((int64_t)1874, usage.inputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)17, usage.outputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)0, usage.cacheReadInputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)1536, usage.cacheCreationInputTokens);
}


void
ChatProtocolTest::TestAssembleToolUse()
{
	ChatStreamAssembler assembler;
	std::vector<std::string> deltas;
	CPPUNIT_ASSERT_EQUAL(std::string("Started BlockStarted:0 None None "
		"BlockEnded:0 BlockStarted:1 TextDelta:1 BlockEnded:1 "
		"BlockStarted:2 None None None BlockEnded:2 None Completed"),
		Assemble("tool-use-reply.sse", assembler, &deltas));
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT_EQUAL((size_t)1, deltas.size());
	CPPUNIT_ASSERT_EQUAL(std::string("I'll read the file."), deltas[0]);

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL((size_t)3, message.blocks.size());

	const ChatContentBlock& thinking = message.blocks[0];
	CPPUNIT_ASSERT_EQUAL(std::string("thinking"), thinking.type);
	CPPUNIT_ASSERT_EQUAL(std::string(), thinking.text);
	CPPUNIT_ASSERT_EQUAL(std::string("EuYBCkQIChgCKkC7xq2Vb9Rk1Z+0aT4mW8e3y"
		"LqP5dJr6hN2sGcXf/Ov1uIwKjYtB9nEa0pZ3HmQ7lVcD4rS8gU6wFhxEgxAbCdEf"
		"GhIjKlMnOpQ=="), thinking.signature);

	CPPUNIT_ASSERT_EQUAL(std::string("text"), message.blocks[1].type);
	CPPUNIT_ASSERT_EQUAL(std::string("I'll read the file."),
		message.blocks[1].text);

	const ChatContentBlock& toolUse = message.blocks[2];
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), toolUse.type);
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_01VbN7xKq2Rm4TjW8sYzLp3D"),
		toolUse.id);
	CPPUNIT_ASSERT_EQUAL(std::string("read_file"), toolUse.name);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"path\": \"src/main.cpp\"}"),
		toolUse.inputJson);
	CPPUNIT_ASSERT(!toolUse.inputInvalid);
	CPPUNIT_ASSERT(toolUse.input.IsObject());
	CPPUNIT_ASSERT_EQUAL((size_t)1, toolUse.input.Size());
	CPPUNIT_ASSERT_EQUAL(std::string("src/main.cpp"),
		toolUse.input.StringAt("path"));

	ChatUsage usage = assembler.Usage();
	CPPUNIT_ASSERT_EQUAL((int64_t)2950, usage.inputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)68, usage.outputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)2816, usage.cacheReadInputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)0, usage.cacheCreationInputTokens);
	CPPUNIT_ASSERT_EQUAL(std::string("msg_01Tq4Wm8ZcRbN3vKx7LdYhGe"),
		assembler.MessageId());
}


void
ChatProtocolTest::TestAssembleTwoToolUses()
{
	ChatStreamAssembler assembler;
	CPPUNIT_ASSERT_EQUAL(std::string("Started BlockStarted:0 None "
		"TextDelta:0 BlockEnded:0 BlockStarted:1 None None BlockEnded:1 "
		"BlockStarted:2 None BlockEnded:2 None Completed"),
		Assemble("two-tool-uses.sse", assembler));

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL((size_t)3, message.blocks.size());

	const ChatContentBlock& search = message.blocks[1];
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), search.type);
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_01QzR4mWx9KpL2vNc7TbYh5S"),
		search.id);
	CPPUNIT_ASSERT_EQUAL(std::string("search_project"), search.name);
	CPPUNIT_ASSERT(!search.inputInvalid);
	CPPUNIT_ASSERT_EQUAL(std::string("AddUserMessage"),
		search.input.StringAt("query"));

	const ChatContentBlock& read = message.blocks[2];
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_01HmX7cVb3NqT8wZr2LkPy6D"),
		read.id);
	CPPUNIT_ASSERT_EQUAL(std::string("read_file"), read.name);
	CPPUNIT_ASSERT(!read.inputInvalid);
	CPPUNIT_ASSERT_EQUAL(std::string("src/app/main.cpp"),
		read.input.StringAt("path"));
}


void
ChatProtocolTest::TestAssembleThinkingReplay()
{
	// What the stream says the thinking block is, from its deltas.
	std::string thinking;
	std::string signature;
	ChatStreamAssembler assembler;
	for (const SseEvent& event : ChatFixtureEvents("thinking-reply.sse")) {
		CPPUNIT_ASSERT(assembler.HandleEvent(event));
		if (event.event != "content_block_delta")
			continue;
		JsonValue data = Parsed(event.data);
		const JsonValue* delta = data.Find("delta");
		CPPUNIT_ASSERT(delta != nullptr);
		if (delta->StringAt("type") == "thinking_delta")
			thinking += delta->StringAt("thinking");
		else if (delta->StringAt("type") == "signature_delta")
			signature += delta->StringAt("signature");
	}
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT_EQUAL(std::string("The user asks what \"main.cpp\" does; "
		"the file was read above.\nIt starts the app \xe2\x80\x94 nothing "
		"else."), thinking);

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("end_turn"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL((size_t)2, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("thinking"), message.blocks[0].type);
	CPPUNIT_ASSERT_EQUAL(thinking, message.blocks[0].text);
	CPPUNIT_ASSERT_EQUAL(signature, message.blocks[0].signature);
	CPPUNIT_ASSERT_EQUAL(std::string("It creates the application object "
		"and runs it."), message.blocks[1].text);

	// The replayed message holds the thinking block unchanged, first.
	JsonValue replayed = message.ToJson();
	const JsonValue* content = replayed.Find("content");
	CPPUNIT_ASSERT(content != nullptr);
	CPPUNIT_ASSERT_EQUAL((size_t)2, content->Size());
	const JsonValue& block = content->At(0);
	CPPUNIT_ASSERT_EQUAL(std::string("type thinking signature "),
		Keys(block));
	CPPUNIT_ASSERT_EQUAL(std::string("thinking"), block.StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(thinking, block.StringAt("thinking"));
	CPPUNIT_ASSERT_EQUAL(signature, block.StringAt("signature"));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"thinking\",\"thinking\":"
		"\"The user asks what \\\"main.cpp\\\" does; the file was read "
		"above.\\nIt starts the app \xe2\x80\x94 nothing else.\","
		"\"signature\":\"" + signature + "\"}"), block.Serialize());
}


void
ChatProtocolTest::TestAssembleInvalidToolInput()
{
	ChatStreamAssembler assembler;
	CPPUNIT_ASSERT_EQUAL(std::string("Started BlockStarted:0 None None "
		"None BlockEnded:0 None Completed"),
		Assemble("invalid-tool-input.sse", assembler));
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT(!assembler.IsFailed());

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL((size_t)1, message.blocks.size());
	const ChatContentBlock& toolUse = message.blocks[0];
	CPPUNIT_ASSERT_EQUAL(std::string("write_file"), toolUse.name);
	CPPUNIT_ASSERT(toolUse.inputInvalid);
	CPPUNIT_ASSERT(toolUse.input.IsNull());
	CPPUNIT_ASSERT_EQUAL(std::string("{\"path\": \"notes.txt\", "
		"\"contents\": \"He said \"hi\" to me\"}"), toolUse.inputJson);
	CPPUNIT_ASSERT_EQUAL(std::string("{}"),
		toolUse.ToJson().Find("input")->Serialize());
}


void
ChatProtocolTest::TestAssembleMaxTokens()
{
	ChatStreamAssembler assembler;
	Assemble("max-tokens-tool-use.sse", assembler);
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT(!assembler.IsFailed());

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("max_tokens"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL((size_t)2, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("I'll write the new README."),
		message.blocks[0].text);
	const ChatContentBlock& toolUse = message.blocks[1];
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), toolUse.type);
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_01XsP4nTc8WqM2zKv6RbLy9G"),
		toolUse.id);
	CPPUNIT_ASSERT(toolUse.inputInvalid);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"path\": \"README.md\", "
		"\"contents\": \"# HaikuCode\\n\\nA native IDE for Haiku, modeled "
		"on"), toolUse.inputJson);
	CPPUNIT_ASSERT_EQUAL((int64_t)64000, assembler.Usage().outputTokens);
	CPPUNIT_ASSERT(assembler.StopDetails().IsNull());
}


void
ChatProtocolTest::TestAssembleRefusal()
{
	ChatStreamAssembler assembler;
	Assemble("refusal.sse", assembler);
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT(!assembler.IsFailed());

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("refusal"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL(std::string("cyber"), message.stopCategory);
	CPPUNIT_ASSERT_EQUAL((size_t)2, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("run_command"), message.blocks[1].name);
	CPPUNIT_ASSERT(message.blocks[1].inputInvalid);

	const JsonValue& details = assembler.StopDetails();
	CPPUNIT_ASSERT(details.IsObject());
	CPPUNIT_ASSERT_EQUAL(std::string("refusal"), details.StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(std::string("cyber"), details.StringAt("category"));
	CPPUNIT_ASSERT(!details.StringAt("explanation").empty());
}


void
ChatProtocolTest::TestAssembleErrorEvent()
{
	ChatStreamAssembler assembler;
	CPPUNIT_ASSERT_EQUAL(std::string("Started None Failed"),
		Assemble("error-event.sse", assembler));
	CPPUNIT_ASSERT(assembler.IsFailed());
	CPPUNIT_ASSERT(!assembler.IsComplete());
	CPPUNIT_ASSERT_EQUAL(std::string("overloaded_error: Overloaded"),
		assembler.Error());

	// Later events are ignored.
	CPPUNIT_ASSERT(!assembler.HandleEvent({ "content_block_start",
		"{\"type\":\"content_block_start\",\"index\":0,\"content_block\":"
		"{\"type\":\"text\",\"text\":\"\"}}" }));
	CPPUNIT_ASSERT(assembler.LastChange() == Change::None);
	CPPUNIT_ASSERT(!assembler.HandleEvent({ "message_stop",
		"{\"type\":\"message_stop\"}" }));
	CPPUNIT_ASSERT(!assembler.IsComplete());
	CPPUNIT_ASSERT(assembler.Message().blocks.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("overloaded_error: Overloaded"),
		assembler.Error());

	// Malformed data fails the assembler too.
	const SseEvent start = { "message_start", "{\"type\":\"message_start\","
		"\"message\":{\"id\":\"msg_01\",\"model\":\"claude-opus-5-5\"}}" };
	ChatStreamAssembler notJson;
	CPPUNIT_ASSERT(notJson.HandleEvent(start));
	CPPUNIT_ASSERT(!notJson.HandleEvent({ "content_block_delta",
		"{\"type\":\"content_block_delta\",\"index\":0," }));
	CPPUNIT_ASSERT(notJson.LastChange() == Change::Failed);
	CPPUNIT_ASSERT(notJson.IsFailed());
	CPPUNIT_ASSERT(Contains(notJson.Error(), "not JSON"));

	ChatStreamAssembler unknownBlock;
	CPPUNIT_ASSERT(unknownBlock.HandleEvent(start));
	CPPUNIT_ASSERT(!unknownBlock.HandleEvent({ "content_block_delta",
		"{\"type\":\"content_block_delta\",\"index\":3,\"delta\":"
		"{\"type\":\"text_delta\",\"text\":\"x\"}}" }));
	CPPUNIT_ASSERT(Contains(unknownBlock.Error(), "unknown block 3"));

	ChatStreamAssembler wrongDelta;
	CPPUNIT_ASSERT(wrongDelta.HandleEvent(start));
	CPPUNIT_ASSERT(wrongDelta.HandleEvent({ "content_block_start",
		"{\"type\":\"content_block_start\",\"index\":0,\"content_block\":"
		"{\"type\":\"text\",\"text\":\"\"}}" }));
	CPPUNIT_ASSERT(!wrongDelta.HandleEvent({ "content_block_delta",
		"{\"type\":\"content_block_delta\",\"index\":0,\"delta\":"
		"{\"type\":\"input_json_delta\",\"partial_json\":\"{\"}}" }));
	CPPUNIT_ASSERT(wrongDelta.IsFailed());

	ChatStreamAssembler notStarted;
	CPPUNIT_ASSERT(!notStarted.HandleEvent({ "message_stop",
		"{\"type\":\"message_stop\"}" }));
	CPPUNIT_ASSERT(Contains(notStarted.Error(), "before message_start"));
}


void
ChatProtocolTest::TestUnknownEventsIgnored()
{
	ChatStreamAssembler assembler;
	std::string fallback = "{\"type\":\"fallback\",\"from\":{\"model\":"
		"\"claude-opus-5-5\"},\"to\":{\"model\":\"claude-opus-5\"}}";
	const std::vector<SseEvent> events = {
		{ "message_start", "{\"type\":\"message_start\",\"message\":"
			"{\"id\":\"msg_01\",\"model\":\"claude-opus-5-5\"}}" },
		// An unknown event is not even parsed.
		{ "content_block_annotation", "{not JSON" },
		{ "", "{\"type\":\"future_event\",\"index\":9}" },
		{ "ping", "{\"type\": \"ping\"}" },
		{ "content_block_start", "{\"type\":\"content_block_start\","
			"\"index\":0,\"content_block\":{\"type\":\"text\",\"text\":"
			"\"\"}}" },
		// A delta of an unknown type changes nothing.
		{ "content_block_delta", "{\"type\":\"content_block_delta\","
			"\"index\":0,\"delta\":{\"type\":\"citations_delta\","
			"\"citation\":{}}}" },
		{ "content_block_delta", "{\"type\":\"content_block_delta\","
			"\"index\":0,\"delta\":{\"type\":\"text_delta\",\"text\":"
			"\"Hi\"}}" },
		{ "content_block_stop", "{\"type\":\"content_block_stop\","
			"\"index\":0}" },
		// A block of an unknown type is kept as it came.
		{ "content_block_start", "{\"type\":\"content_block_start\","
			"\"index\":1,\"content_block\":" + fallback + "}" },
		{ "content_block_stop", "{\"type\":\"content_block_stop\","
			"\"index\":1}" },
		{ "message_delta", "{\"type\":\"message_delta\",\"delta\":"
			"{\"stop_reason\":\"end_turn\"},\"usage\":"
			"{\"output_tokens\":5}}" },
		// Without an event name the data's type counts.
		{ "", "{\"type\":\"message_stop\"}" }
	};
	std::string changes;
	for (const SseEvent& event : events) {
		changes += Handle(assembler, event) + " ";
		CPPUNIT_ASSERT_MESSAGE(event.data, !assembler.IsFailed());
	}
	CPPUNIT_ASSERT_EQUAL(std::string("Started None None None "
		"BlockStarted:0 None TextDelta:0 BlockEnded:0 BlockStarted:1 "
		"BlockEnded:1 None Completed "), changes);
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT(!assembler.IsFailed());

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL((size_t)2, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Hi"), message.blocks[0].text);
	CPPUNIT_ASSERT_EQUAL(std::string("fallback"), message.blocks[1].type);
	CPPUNIT_ASSERT_EQUAL(fallback, message.blocks[1].ToJson().Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("end_turn"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL((int64_t)5, assembler.Usage().outputTokens);

	// After message_stop every event is ignored.
	CPPUNIT_ASSERT(assembler.HandleEvent(events[0]));
	CPPUNIT_ASSERT(assembler.LastChange() == Change::None);
	CPPUNIT_ASSERT(assembler.HandleEvent(events[4]));
	CPPUNIT_ASSERT(assembler.LastChange() == Change::None);
	CPPUNIT_ASSERT_EQUAL((size_t)2, assembler.Message().blocks.size());
}


void
ChatProtocolTest::TestModels()
{
	const std::vector<ChatModelInfo>& models = ChatModels();
	CPPUNIT_ASSERT_EQUAL((size_t)4, models.size());
	CPPUNIT_ASSERT_EQUAL(std::string("claude-opus-5-5"),
		std::string(kDefaultChatModel));
	CPPUNIT_ASSERT_EQUAL(std::string(kDefaultChatModel),
		std::string(models[0].id));

	std::string description;
	for (const ChatModelInfo& model : models) {
		description += std::string(model.id) + "|" + model.label + "|"
			+ (model.fallbacks ? "fallbacks" : "none") + "\n";
	}
	CPPUNIT_ASSERT_EQUAL(std::string(
		"claude-opus-5-5|Claude Opus 5.5|fallbacks\n"
		"claude-sonnet-5-5|Claude Sonnet 5.5|fallbacks\n"
		"claude-haiku-5-5|Claude Haiku 5.5|none\n"
		"claude-fable-5-1|Claude Fable 5.1|fallbacks\n"), description);

	CPPUNIT_ASSERT(ChatModelSupportsFallbacks("claude-opus-5-5"));
	CPPUNIT_ASSERT(ChatModelSupportsFallbacks("claude-sonnet-5-5"));
	CPPUNIT_ASSERT(!ChatModelSupportsFallbacks("claude-haiku-5-5"));
	CPPUNIT_ASSERT(ChatModelSupportsFallbacks("claude-fable-5-1"));
	CPPUNIT_ASSERT(!ChatModelSupportsFallbacks("claude-opus-4-1"));
	CPPUNIT_ASSERT(!ChatModelSupportsFallbacks(""));
}


CppUnit::Test*
ChatProtocolTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatProtocolTest");
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"BuildRequestShape", &ChatProtocolTest::TestBuildRequestShape));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"BuildRequestOmissions",
		&ChatProtocolTest::TestBuildRequestOmissions));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>("BlocksToJson",
		&ChatProtocolTest::TestBlocksToJson));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleTextReply", &ChatProtocolTest::TestAssembleTextReply));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleToolUse", &ChatProtocolTest::TestAssembleToolUse));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleTwoToolUses", &ChatProtocolTest::TestAssembleTwoToolUses));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleThinkingReplay",
		&ChatProtocolTest::TestAssembleThinkingReplay));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleInvalidToolInput",
		&ChatProtocolTest::TestAssembleInvalidToolInput));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleMaxTokens", &ChatProtocolTest::TestAssembleMaxTokens));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleRefusal", &ChatProtocolTest::TestAssembleRefusal));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"AssembleErrorEvent", &ChatProtocolTest::TestAssembleErrorEvent));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>(
		"UnknownEventsIgnored", &ChatProtocolTest::TestUnknownEventsIgnored));
	suite->addTest(new CppUnit::TestCaller<ChatProtocolTest>("Models",
		&ChatProtocolTest::TestModels));
	return suite;
}
