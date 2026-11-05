/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatCompletionsTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatCompletions.h"
#include "ChatFixtures.h"
#include "ChatSession.h"
#include "ChatTools.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


typedef ChatReplyAssembler::Change Change;


static const char* const kFirstToolCall
	= "{\"id\":\"call_read\",\"type\":\"function\",\"function\":"
		"{\"name\":\"read_file\",\"arguments\":"
		"\"{\\\"path\\\":\\\"src/main.cpp\\\"}\"}}";


static ChatEndpoint
SampleEndpoint()
{
	ChatEndpoint endpoint;
	endpoint.id = "mock";
	endpoint.name = "Mock";
	endpoint.baseUrl = "http://127.0.0.1:8765/v1";
	endpoint.auth = ChatEndpointAuth::None;
	endpoint.models = { "mock-model" };
	return endpoint;
}


static SseEvent
Data(const std::string& data, const std::string& name = std::string())
{
	SseEvent event;
	event.event = name;
	event.data = data;
	return event;
}


// A chunk whose first choice has delta, and finish when it is not empty.
static SseEvent
Chunk(const std::string& delta, const std::string& finish = std::string())
{
	return Data("{\"choices\":[{\"index\":0,\"delta\":" + delta
		+ ",\"finish_reason\":"
		+ (finish.empty() ? std::string("null") : "\"" + finish + "\"")
		+ "}]}");
}


static const char*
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


// Feeds every event of the fixture name to assembler and describes the
// changes, as in "Started TextDelta:0 Completed"; the text deltas go to
// textDeltas.
static std::string
Assemble(const std::string& name, ChatCompletionsAssembler& assembler,
	std::vector<std::string>* textDeltas = nullptr)
{
	std::string changes;
	for (const SseEvent& event : ChatFixtureEvents(name)) {
		assembler.HandleEvent(event);
		Change change = assembler.LastChange();
		if (!changes.empty())
			changes += " ";
		changes += ChangeName(change);
		if (change == Change::TextDelta || change == Change::BlockStarted)
			changes += ":" + std::to_string(assembler.LastBlockIndex());
		if (textDeltas != nullptr && change == Change::TextDelta)
			textDeltas->push_back(assembler.LastTextDelta());
	}
	return changes;
}


static ChatContentBlock
TextBlock(const std::string& text, bool context = false)
{
	ChatContentBlock block;
	block.type = "text";
	block.text = text;
	block.context = context;
	return block;
}


static ChatContentBlock
ToolUse(const std::string& id, const std::string& name,
	const std::string& inputJson)
{
	ChatContentBlock block;
	block.type = "tool_use";
	block.id = id;
	block.name = name;
	block.inputJson = inputJson;
	std::string error;
	block.inputInvalid = !ParseJson(inputJson, block.input, error);
	return block;
}


static ChatContentBlock
ToolResult(const std::string& id, const std::string& content, bool isError)
{
	ChatContentBlock block;
	block.type = "tool_result";
	block.toolUseId = id;
	block.content = content;
	block.isError = isError;
	return block;
}


ChatCompletionsTest::ChatCompletionsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatCompletionsTest::TestTools()
{
	const JsonValue tools = ChatToolDefinitions();
	const JsonValue converted = ChatCompletionsTools(tools);
	CPPUNIT_ASSERT(tools.Size() > 0);
	CPPUNIT_ASSERT_EQUAL(tools.Size(), converted.Size());
	for (size_t i = 0; i < tools.Size(); i++) {
		const JsonValue& entry = converted.At(i);
		CPPUNIT_ASSERT_EQUAL(std::string("function"), entry.StringAt("type"));
		const JsonValue* function = entry.Find("function");
		CPPUNIT_ASSERT(function != nullptr);
		CPPUNIT_ASSERT_EQUAL(tools.At(i).StringAt("name"),
			function->StringAt("name"));
		CPPUNIT_ASSERT_EQUAL(tools.At(i).StringAt("description"),
			function->StringAt("description"));
		CPPUNIT_ASSERT_EQUAL(tools.At(i).Find("input_schema")->Serialize(),
			function->Find("parameters")->Serialize());
		CPPUNIT_ASSERT_EQUAL((size_t)2, entry.Size());
		CPPUNIT_ASSERT_EQUAL((size_t)3, function->Size());
	}

	JsonValue tool = JsonValue::Object();
	tool.Set("name", JsonValue::String("t"));
	JsonValue list = JsonValue::Array();
	list.Append(tool);
	list.Append(JsonValue::String("not a tool"));
	CPPUNIT_ASSERT_EQUAL(std::string("[{\"type\":\"function\",\"function\":"
		"{\"name\":\"t\",\"description\":\"\",\"parameters\":{}}}]"),
		ChatCompletionsTools(list).Serialize());
}


void
ChatCompletionsTest::TestMessages()
{
	std::vector<ChatMessage> messages(4);
	messages[0].role = "user";
	messages[0].blocks = { TextBlock("[HaikuCode] Mode note", true),
		TextBlock("Read main.cpp") };

	ChatContentBlock thinking;
	thinking.type = "thinking";
	thinking.signature = "sig";
	messages[1].role = "assistant";
	messages[1].blocks = { thinking, TextBlock("I'll read it."),
		ToolUse("call_read", "read_file", "{\"path\":\"src/main.cpp\"}"),
		ToolUse("call_build", "build", "{\"action\":") };

	messages[2].role = "user";
	messages[2].blocks = { ToolResult("call_read", "int main() {}", false),
		ToolResult("call_build", "bad input", true), TextBlock("Thanks") };

	messages[3].role = "assistant";
	messages[3].blocks = { ToolUse("call_issues", "build_issues", "{}") };

	CPPUNIT_ASSERT_EQUAL(std::string("["
		"{\"role\":\"system\",\"content\":\"Prompt\"},"
		"{\"role\":\"user\",\"content\":"
			"\"[HaikuCode] Mode note\\n\\nRead main.cpp\"},"
		"{\"role\":\"assistant\",\"content\":\"I'll read it.\","
			"\"tool_calls\":[") + kFirstToolCall + ","
			"{\"id\":\"call_build\",\"type\":\"function\",\"function\":"
				"{\"name\":\"build\",\"arguments\":\"{}\"}}]},"
		"{\"role\":\"tool\",\"tool_call_id\":\"call_read\","
			"\"content\":\"int main() {}\"},"
		"{\"role\":\"tool\",\"tool_call_id\":\"call_build\","
			"\"content\":\"Error: bad input\"},"
		"{\"role\":\"user\",\"content\":\"Thanks\"},"
		"{\"role\":\"assistant\",\"content\":null,\"tool_calls\":["
			"{\"id\":\"call_issues\",\"type\":\"function\",\"function\":"
				"{\"name\":\"build_issues\",\"arguments\":\"{}\"}}]}"
		"]", ChatCompletionsMessages("Prompt", messages).Serialize());

	// Without a system prompt there is no system message.
	std::vector<ChatMessage> first(messages.begin(), messages.begin() + 1);
	CPPUNIT_ASSERT_EQUAL(std::string("[{\"role\":\"user\",\"content\":"
		"\"[HaikuCode] Mode note\\n\\nRead main.cpp\"}]"),
		ChatCompletionsMessages("", first).Serialize());
}


void
ChatCompletionsTest::TestBuildRequest()
{
	std::vector<ChatMessage> messages(1);
	messages[0].role = "user";
	messages[0].blocks = { TextBlock("Hi") };
	ChatEndpoint endpoint = SampleEndpoint();

	CPPUNIT_ASSERT_EQUAL(std::string("{\"model\":\"mock-model\","
		"\"stream\":true,\"messages\":[{\"role\":\"user\","
		"\"content\":\"Hi\"}]}"), BuildChatCompletionsRequest(endpoint,
		"mock-model", "", JsonValue::Array(), messages));

	endpoint.maxTokens = 2048;
	CPPUNIT_ASSERT_EQUAL(std::string("{\"model\":\"m\",\"stream\":true,"
		"\"max_tokens\":2048,\"messages\":[{\"role\":\"system\","
		"\"content\":\"S\"},{\"role\":\"user\",\"content\":\"Hi\"}]}"),
		BuildChatCompletionsRequest(endpoint, "m", "S", JsonValue(),
			messages));

	endpoint.maxCompletionTokens = true;
	JsonValue body;
	std::string error;
	CPPUNIT_ASSERT(ParseJson(BuildChatCompletionsRequest(endpoint, "m", "S",
		ChatToolDefinitions(), messages), body, error));
	std::vector<std::string> keys;
	for (const JsonMember& member : body.Members())
		keys.push_back(member.key);
	CPPUNIT_ASSERT(keys == std::vector<std::string>({ "model", "stream",
		"max_completion_tokens", "messages", "tools" }));
	CPPUNIT_ASSERT_EQUAL(ChatToolDefinitions().Size(),
		body.Find("tools")->Size());
}


void
ChatCompletionsTest::TestAssembleTextReply()
{
	ChatCompletionsAssembler assembler;
	std::vector<std::string> deltas;
	CPPUNIT_ASSERT_EQUAL(std::string("Started TextDelta:0 TextDelta:0 None "
		"None Completed"), Assemble("openai-text-reply.sse", assembler,
		&deltas));
	CPPUNIT_ASSERT(deltas == std::vector<std::string>(
		{ "Hello", " from the endpoint." }));
	CPPUNIT_ASSERT(assembler.IsComplete());
	CPPUNIT_ASSERT(!assembler.IsFailed());

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL(std::string("assistant"), message.role);
	CPPUNIT_ASSERT_EQUAL((size_t)1, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("text"), message.blocks[0].type);
	CPPUNIT_ASSERT_EQUAL(std::string("Hello from the endpoint."),
		message.blocks[0].text);
	CPPUNIT_ASSERT_EQUAL(std::string("end_turn"), message.stopReason);
	CPPUNIT_ASSERT_EQUAL(std::string("mock-model"), assembler.Model());
	CPPUNIT_ASSERT_EQUAL((int64_t)120, assembler.Usage().inputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)6, assembler.Usage().outputTokens);
	CPPUNIT_ASSERT_EQUAL((int64_t)64,
		assembler.Usage().cacheReadInputTokens);

	// Events after [DONE] are ignored.
	CPPUNIT_ASSERT(assembler.HandleEvent(Chunk("{\"content\":\"late\"}")));
	CPPUNIT_ASSERT(assembler.LastChange() == Change::None);
	CPPUNIT_ASSERT_EQUAL(std::string("Hello from the endpoint."),
		assembler.Message().blocks[0].text);
}


void
ChatCompletionsTest::TestAssembleToolCalls()
{
	ChatCompletionsAssembler assembler;
	CPPUNIT_ASSERT_EQUAL(std::string("Started BlockStarted:1 None None "
		"BlockStarted:2 None None Completed"),
		Assemble("openai-tool-calls.sse", assembler));

	const ChatMessage& message = assembler.Message();
	CPPUNIT_ASSERT_EQUAL((size_t)3, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("I'll look."), message.blocks[0].text);

	const ChatContentBlock& read = message.blocks[1];
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), read.type);
	CPPUNIT_ASSERT_EQUAL(std::string("call_read"), read.id);
	CPPUNIT_ASSERT_EQUAL(std::string("read_file"), read.name);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"path\": \"src/main.cpp\"}"),
		read.inputJson);
	CPPUNIT_ASSERT(!read.inputInvalid);
	CPPUNIT_ASSERT_EQUAL(std::string("src/main.cpp"),
		read.input.StringAt("path"));

	const ChatContentBlock& search = message.blocks[2];
	CPPUNIT_ASSERT_EQUAL(std::string("call_search"), search.id);
	CPPUNIT_ASSERT_EQUAL(std::string("search_project"), search.name);
	CPPUNIT_ASSERT_EQUAL(std::string("BApplication"),
		search.input.StringAt("query"));
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), message.stopReason);

	// The fixture helper agrees.
	CPPUNIT_ASSERT_EQUAL((size_t)3, ChatCompletionsFixtureMessage(
		"openai-tool-calls.sse").blocks.size());
}


void
ChatCompletionsTest::TestLenientToolCalls()
{
	// Calls without an index follow their id, a repeated name is not
	// added again, arguments may be an object, and a stream that ends
	// after its finish reason without [DONE] completes in Finish(); "stop"
	// after tool calls counts as tool use.
	ChatCompletionsAssembler byId;
	byId.HandleEvent(Chunk("{\"tool_calls\":[{\"id\":\"call_x\","
		"\"function\":{\"name\":\"read_file\",\"arguments\":"
		"\"{\\\"path\\\"\"}}]}"));
	CPPUNIT_ASSERT(byId.LastChange() == Change::Started);
	byId.HandleEvent(Chunk("{\"tool_calls\":[{\"id\":\"call_x\","
		"\"function\":{\"name\":\"read_file\",\"arguments\":"
		"\":\\\"a.cpp\\\"}\"}}]}"));
	CPPUNIT_ASSERT(byId.LastChange() == Change::None);
	byId.HandleEvent(Chunk("{\"tool_calls\":[{\"id\":\"call_y\","
		"\"function\":{\"name\":\"list_files\",\"arguments\":{}}}]}"));
	CPPUNIT_ASSERT(byId.LastChange() == Change::BlockStarted);
	CPPUNIT_ASSERT_EQUAL((size_t)1, byId.LastBlockIndex());
	byId.HandleEvent(Chunk("{}", "stop"));
	CPPUNIT_ASSERT(!byId.IsComplete());
	byId.Finish();
	CPPUNIT_ASSERT(byId.IsComplete());
	const ChatMessage& message = byId.Message();
	CPPUNIT_ASSERT_EQUAL((size_t)2, message.blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("read_file"), message.blocks[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("a.cpp"),
		message.blocks[0].input.StringAt("path"));
	CPPUNIT_ASSERT_EQUAL(std::string("list_files"), message.blocks[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("{}"), message.blocks[1].inputJson);
	CPPUNIT_ASSERT(!message.blocks[1].inputInvalid);
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"), message.stopReason);

	// Without an index or an id a fragment continues the last call; the
	// call gets an id, and no arguments at all are {}.
	ChatCompletionsAssembler anonymous;
	anonymous.HandleEvent(Chunk("{\"role\":\"assistant\"}"));
	anonymous.HandleEvent(Chunk("{\"tool_calls\":[{\"function\":"
		"{\"name\":\"build_issues\"}}]}"));
	CPPUNIT_ASSERT(anonymous.LastChange() == Change::BlockStarted);
	anonymous.HandleEvent(Chunk("{\"tool_calls\":[{\"function\":"
		"{\"arguments\":\"\"}}]}"));
	anonymous.HandleEvent(Data("[DONE]"));
	CPPUNIT_ASSERT(anonymous.LastChange() == Change::Completed);
	CPPUNIT_ASSERT_EQUAL((size_t)1, anonymous.Message().blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("call_1"),
		anonymous.Message().blocks[0].id);
	CPPUNIT_ASSERT_EQUAL(std::string("{}"),
		anonymous.Message().blocks[0].inputJson);
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"),
		anonymous.Message().stopReason);

	// The older function_call.
	ChatCompletionsAssembler legacy;
	legacy.HandleEvent(Chunk("{\"function_call\":{\"name\":\"build\","
		"\"arguments\":\"{\\\"action\\\":\\\"build\\\"}\"}}",
		"function_call"));
	legacy.HandleEvent(Data("[DONE]"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, legacy.Message().blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("build"),
		legacy.Message().blocks[0].input.StringAt("action"));
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"),
		legacy.Message().stopReason);

	// A stream cut off before its finish reason does not complete.
	ChatCompletionsAssembler cut;
	cut.HandleEvent(Chunk("{\"content\":\"Half\"}"));
	cut.Finish();
	CPPUNIT_ASSERT(!cut.IsComplete());
	CPPUNIT_ASSERT(!cut.IsFailed());
}


void
ChatCompletionsTest::TestFinishReasons()
{
	ChatCompletionsAssembler length;
	length.HandleEvent(Chunk("{\"tool_calls\":[{\"index\":0,\"id\":\"c\","
		"\"function\":{\"name\":\"read_file\",\"arguments\":"
		"\"{\\\"path\\\":\"}}]}", "length"));
	length.HandleEvent(Data("[DONE]"));
	CPPUNIT_ASSERT_EQUAL(std::string("max_tokens"),
		length.Message().stopReason);
	CPPUNIT_ASSERT(length.Message().blocks[0].inputInvalid);
	CPPUNIT_ASSERT(length.Message().blocks[0].input.IsNull());
	CPPUNIT_ASSERT_EQUAL(std::string("{\"path\":"),
		length.Message().blocks[0].inputJson);

	ChatCompletionsAssembler filtered;
	filtered.HandleEvent(Chunk("{}", "content_filter"));
	filtered.HandleEvent(Data("[DONE]"));
	CPPUNIT_ASSERT_EQUAL(std::string("refusal"),
		filtered.Message().stopReason);
	CPPUNIT_ASSERT(filtered.Message().blocks.empty());

	ChatCompletionsAssembler calls;
	calls.HandleEvent(Chunk("{\"content\":\"Done.\"}", "stop"));
	calls.HandleEvent(Data("[DONE]"));
	CPPUNIT_ASSERT_EQUAL(std::string("end_turn"), calls.Message().stopReason);
}


void
ChatCompletionsTest::TestErrors()
{
	ChatCompletionsAssembler limited;
	limited.HandleEvent(Chunk("{\"content\":\"Hi\"}"));
	CPPUNIT_ASSERT(!limited.HandleEvent(Data("{\"error\":{\"message\":"
		"\"Rate limit reached\",\"type\":\"rate_limit_error\","
		"\"code\":\"rate_limit\"}}")));
	CPPUNIT_ASSERT(limited.LastChange() == Change::Failed);
	CPPUNIT_ASSERT(limited.IsFailed());
	CPPUNIT_ASSERT_EQUAL(std::string("rate_limit_error: Rate limit reached"),
		limited.Error());
	CPPUNIT_ASSERT(!limited.HandleEvent(Data("[DONE]")));
	CPPUNIT_ASSERT(!limited.IsComplete());

	ChatCompletionsAssembler coded;
	coded.HandleEvent(Data("{\"error\":{\"code\":\"unauthorized\","
		"\"message\":\"Bad credentials\"}}"));
	CPPUNIT_ASSERT_EQUAL(std::string("unauthorized: Bad credentials"),
		coded.Error());

	ChatCompletionsAssembler named;
	named.HandleEvent(Data("{\"message\":\"overloaded\"}", "error"));
	CPPUNIT_ASSERT_EQUAL(std::string("overloaded"), named.Error());

	ChatCompletionsAssembler garbage;
	CPPUNIT_ASSERT(!garbage.HandleEvent(Data("garbage")));
	CPPUNIT_ASSERT_MESSAGE(garbage.Error(),
		Contains(garbage.Error(), "not JSON"));

	ChatCompletionsAssembler array;
	CPPUNIT_ASSERT(!array.HandleEvent(Data("[1,2]")));
	CPPUNIT_ASSERT_MESSAGE(array.Error(),
		Contains(array.Error(), "not a JSON object"));

	// A null error is no error.
	ChatCompletionsAssembler fine;
	CPPUNIT_ASSERT(fine.HandleEvent(Data("{\"error\":null,\"choices\":[]}")));
	CPPUNIT_ASSERT(!fine.IsFailed());
}


void
ChatCompletionsTest::TestSessionConversation()
{
	ChatSession session;
	session.SetModel("mock-model");
	session.SetEndpoint("mock");
	session.SetSystemPrompt("Prompt");
	session.SetTools(ChatToolDefinitions());
	session.AddUserMessage("Look at main");
	session.AddAssistantMessage(
		ChatCompletionsFixtureMessage("openai-tool-calls.sse"));

	std::vector<ChatToolCall> calls = session.PendingToolCalls();
	CPPUNIT_ASSERT_EQUAL((size_t)2, calls.size());
	CPPUNIT_ASSERT_EQUAL(std::string("call_read"), calls[0].id);
	CPPUNIT_ASSERT_EQUAL(std::string("call_search"), calls[1].id);
	session.AddToolResult("call_read", "int main() {}", false);
	session.AddToolResult("call_search", "No matches.", false);
	CPPUNIT_ASSERT(session.NeedsRequest());

	JsonValue body;
	std::string error;
	CPPUNIT_ASSERT(ParseJson(session.BuildCompletionsRequest(
		SampleEndpoint()), body, error));
	CPPUNIT_ASSERT_EQUAL(std::string("mock-model"), body.StringAt("model"));
	const JsonValue* messages = body.Find("messages");
	CPPUNIT_ASSERT_EQUAL((size_t)5, messages->Size());
	CPPUNIT_ASSERT_EQUAL(std::string("system"),
		messages->At(0).StringAt("role"));
	CPPUNIT_ASSERT_EQUAL(std::string("Look at main"),
		messages->At(1).StringAt("content"));
	CPPUNIT_ASSERT_EQUAL(std::string("I'll look."),
		messages->At(2).StringAt("content"));
	CPPUNIT_ASSERT_EQUAL((size_t)2,
		messages->At(2).Find("tool_calls")->Size());
	CPPUNIT_ASSERT_EQUAL(std::string(kFirstToolCall),
		messages->At(2).Find("tool_calls")->At(0).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("call_search"),
		messages->At(4).StringAt("tool_call_id"));
	CPPUNIT_ASSERT_EQUAL(std::string("No matches."),
		messages->At(4).StringAt("content"));

	// A server that repeats its ids gets new ones for the later calls, so
	// that each tool call of the conversation keeps its own note.
	session.AddAssistantMessage(
		ChatCompletionsFixtureMessage("openai-tool-calls.sse"));
	calls = session.PendingToolCalls();
	CPPUNIT_ASSERT_EQUAL((size_t)2, calls.size());
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_hc_1"), calls[0].id);
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_hc_2"), calls[1].id);
	CPPUNIT_ASSERT_EQUAL(std::string("toolu_hc_1"),
		session.Messages().back().blocks[1].id);

	// The endpoint is saved with the conversation, and a conversation
	// saved without one is the Anthropic API's.
	session.CancelPendingToolCalls("stopped");
	JsonValue saved = session.ToJson();
	CPPUNIT_ASSERT_EQUAL(std::string("mock"), saved.StringAt("endpoint"));
	ChatSession restored;
	CPPUNIT_ASSERT_MESSAGE(error, restored.FromJson(saved, error));
	CPPUNIT_ASSERT_EQUAL(std::string("mock"), restored.Endpoint());
	CPPUNIT_ASSERT_EQUAL(std::string("mock-model"), restored.Model());

	ChatSession anthropic;
	JsonValue plain = anthropic.ToJson();
	CPPUNIT_ASSERT(plain.Find("endpoint") == nullptr);
	CPPUNIT_ASSERT_MESSAGE(error, restored.FromJson(plain, error));
	CPPUNIT_ASSERT_EQUAL(std::string(), restored.Endpoint());
}


CppUnit::Test*
ChatCompletionsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatCompletionsTest");
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>("Tools",
		&ChatCompletionsTest::TestTools));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>("Messages",
		&ChatCompletionsTest::TestMessages));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>(
		"BuildRequest", &ChatCompletionsTest::TestBuildRequest));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>(
		"AssembleTextReply", &ChatCompletionsTest::TestAssembleTextReply));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>(
		"AssembleToolCalls", &ChatCompletionsTest::TestAssembleToolCalls));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>(
		"LenientToolCalls", &ChatCompletionsTest::TestLenientToolCalls));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>(
		"FinishReasons", &ChatCompletionsTest::TestFinishReasons));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>("Errors",
		&ChatCompletionsTest::TestErrors));
	suite->addTest(new CppUnit::TestCaller<ChatCompletionsTest>(
		"SessionConversation", &ChatCompletionsTest::TestSessionConversation));
	return suite;
}
