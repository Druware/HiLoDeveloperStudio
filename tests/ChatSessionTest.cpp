/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSessionTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatEndpoint.h"
#include "ChatFixtures.h"
#include "ChatHistory.h"
#include "ChatProtocol.h"
#include "ChatSession.h"
#include "Json.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


// The ids of the tool_use blocks in the fixtures.
static const char* const kReadId = "toolu_01VbN7xKq2Rm4TjW8sYzLp3D";
	// tool-use-reply.sse: read_file.
static const char* const kSearchId = "toolu_01QzR4mWx9KpL2vNc7TbYh5S";
	// two-tool-uses.sse: search_project.
static const char* const kReadMainId = "toolu_01HmX7cVb3NqT8wZr2LkPy6D";
	// two-tool-uses.sse: read_file.
static const char* const kInvalidId = "toolu_01RcM3wZq7VnK5xT9bLhYp2F";
	// invalid-tool-input.sse: write_file.
static const char* const kCutOffId = "toolu_01XsP4nTc8WqM2zKv6RbLy9G";
	// max-tokens-tool-use.sse: write_file.
static const char* const kRefusedId = "toolu_01FkW6pNz3TqR8vLx5McYb2J";
	// refusal.sse: run_command.

static const char* const kTools =
	"[{\"name\":\"read_file\",\"description\":\"Reads a file of the "
	"project.\",\"input_schema\":{\"type\":\"object\",\"properties\":"
	"{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}}]";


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


static ChatTranscriptLabels
Labels()
{
	ChatTranscriptLabels labels;
	labels.user = "You";
	labels.assistant = "Claude";
	labels.calling = "Calling %tool%\xe2\x80\xa6";
	labels.declined = "Claude declined this request (%category%).";
	labels.declinedNoCategory = "Claude declined this request.";
	labels.cutOff = "The reply was cut off at the token limit.";
	labels.failed = "The request failed: %error%";
	return labels;
}


// "<role>:<type>,<type> " per message, so failures print readably.
static std::string
Describe(const std::vector<ChatMessage>& messages)
{
	std::string description;
	for (const ChatMessage& message : messages) {
		description += message.role + ":";
		for (size_t i = 0; i < message.blocks.size(); i++) {
			if (i > 0)
				description += ",";
			description += message.blocks[i].type;
		}
		description += " ";
	}
	return description;
}


// Checks that the request body is one the API accepts: the messages
// alternate from a user message on, and every tool_use block of an
// assistant message is answered by a tool_result at the start of the next
// message, in order.
static void
CheckConversation(const std::string& body)
{
	JsonValue request = Parsed(body);
	const JsonValue* messages = request.Find("messages");
	CPPUNIT_ASSERT(messages != nullptr && messages->IsArray());
	for (size_t i = 0; i < messages->Size(); i++) {
		const JsonValue& message = messages->At(i);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(body,
			std::string(i % 2 == 0 ? "user" : "assistant"),
			message.StringAt("role"));
		const JsonValue* content = message.Find("content");
		CPPUNIT_ASSERT(content != nullptr && content->Size() > 0);

		std::vector<std::string> ids;
		for (size_t j = 0; j < content->Size(); j++) {
			if (content->At(j).StringAt("type") == "tool_use")
				ids.push_back(content->At(j).StringAt("id"));
		}
		if (ids.empty())
			continue;
		CPPUNIT_ASSERT_MESSAGE(body, i + 1 < messages->Size());
		const JsonValue* answers = messages->At(i + 1).Find("content");
		CPPUNIT_ASSERT(answers != nullptr && answers->Size() >= ids.size());
		for (size_t j = 0; j < ids.size(); j++) {
			CPPUNIT_ASSERT_EQUAL(std::string("tool_result"),
				answers->At(j).StringAt("type"));
			CPPUNIT_ASSERT_EQUAL(ids[j],
				answers->At(j).StringAt("tool_use_id"));
		}
	}
}


// An assistant message of one text block.
static ChatMessage
TextReply(const std::string& text,
	const std::string& stopReason = "end_turn")
{
	ChatMessage message;
	message.role = "assistant";
	message.stopReason = stopReason;
	ChatContentBlock block;
	block.type = "text";
	block.text = text;
	message.blocks.push_back(block);
	return message;
}


ChatSessionTest::ChatSessionTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatSessionTest::TestUserTurn()
{
	ChatSession session;
	CPPUNIT_ASSERT_EQUAL(std::string(kDefaultChatModel), session.Model());
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT(session.Messages().empty());

	session.AddUserMessage("What does main.cpp do?");
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "),
		Describe(session.Messages()));
	CPPUNIT_ASSERT_EQUAL(std::string("What does main.cpp do?"),
		session.Messages()[0].blocks[0].text);

	JsonValue request = Parsed(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("claude-opus-5-5"),
		request.StringAt("model"));
	CPPUNIT_ASSERT_EQUAL(std::string("default"),
		request.StringAt("fallbacks"));
	CPPUNIT_ASSERT_EQUAL(std::string("high"),
		request.Find("output_config")->StringAt("effort"));
	CPPUNIT_ASSERT(request.Find("system") == nullptr);
	CPPUNIT_ASSERT(request.Find("tools") == nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("[{\"role\":\"user\",\"content\":"
		"[{\"type\":\"text\",\"text\":\"What does main.cpp do?\"}]}]"),
		request.Find("messages")->Serialize());

	// The model decides about fallbacks; the prompt and the tools are sent
	// once set.
	session.SetModel("claude-haiku-5-5");
	session.SetSystemPrompt("You are the assistant of HiLo.");
	session.SetTools(Parsed(kTools));
	CPPUNIT_ASSERT_EQUAL(std::string("claude-haiku-5-5"), session.Model());
	request = Parsed(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("claude-haiku-5-5"),
		request.StringAt("model"));
	CPPUNIT_ASSERT(request.Find("fallbacks") == nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("You are the assistant of HiLo."),
		request.Find("system")->At(0).StringAt("text"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, request.Find("tools")->Size());
	CPPUNIT_ASSERT(request.Find("tools")->At(0).BoolAt(
		"eager_input_streaming"));
}


void
ChatSessionTest::TestAssistantEndsTurn()
{
	ChatSession session;
	session.AddUserMessage("Hello");
	session.AddAssistantMessage(ChatFixtureMessage("text-reply.sse"));
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT(session.PendingToolCalls().empty());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text assistant:text "),
		Describe(session.Messages()));
	CPPUNIT_ASSERT_EQUAL(std::string("end_turn"),
		session.Messages()[1].stopReason);

	// The next text starts a new user message.
	session.AddUserMessage("Read main.cpp.");
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text assistant:text user:text "),
		Describe(session.Messages()));
	CheckConversation(session.BuildRequest());
}


void
ChatSessionTest::TestPendingToolCalls()
{
	ChatSession session;
	session.AddUserMessage("Where is AddUserMessage used?");
	session.AddAssistantMessage(ChatFixtureMessage("two-tool-uses.sse"));
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT(session.HasPendingToolCalls());

	std::vector<ChatToolCall> calls = session.PendingToolCalls();
	CPPUNIT_ASSERT_EQUAL((size_t)2, calls.size());
	CPPUNIT_ASSERT_EQUAL(std::string(kSearchId), calls[0].id);
	CPPUNIT_ASSERT_EQUAL(std::string("search_project"), calls[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("AddUserMessage"),
		calls[0].input.StringAt("query"));
	CPPUNIT_ASSERT(!calls[0].inputInvalid);
	CPPUNIT_ASSERT_EQUAL(std::string(kReadMainId), calls[1].id);
	CPPUNIT_ASSERT_EQUAL(std::string("read_file"), calls[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"path\": \"src/app/main.cpp\"}"),
		calls[1].inputJson);

	// The results come in reverse order; the first answered call is no
	// longer pending.
	session.AddToolResult(kReadMainId, "int main() {}", false);
	CPPUNIT_ASSERT(!session.NeedsRequest());
	calls = session.PendingToolCalls();
	CPPUNIT_ASSERT_EQUAL((size_t)1, calls.size());
	CPPUNIT_ASSERT_EQUAL(std::string(kSearchId), calls[0].id);
	CPPUNIT_ASSERT_EQUAL((size_t)2, session.Messages().size());

	session.AddToolResult(kSearchId, "src/core/ChatSession.cpp:12", false);
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "
		"assistant:text,tool_use,tool_use user:tool_result,tool_result "),
		Describe(session.Messages()));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"role\":\"user\",\"content\":["
		"{\"type\":\"tool_result\",\"tool_use_id\":\"" + std::string(kSearchId)
		+ "\",\"content\":\"src/core/ChatSession.cpp:12\"},"
		"{\"type\":\"tool_result\",\"tool_use_id\":\""
		+ std::string(kReadMainId) + "\",\"content\":\"int main() {}\"}]}"),
		session.Messages()[2].ToJson().Serialize());
	CheckConversation(session.BuildRequest());
}


void
ChatSessionTest::TestToolResultError()
{
	// A call whose input did not parse is pending too, for the host to
	// answer with an error.
	ChatSession session;
	session.AddUserMessage("Write notes.txt.");
	session.AddAssistantMessage(ChatFixtureMessage("invalid-tool-input.sse"));
	std::vector<ChatToolCall> calls = session.PendingToolCalls();
	CPPUNIT_ASSERT_EQUAL((size_t)1, calls.size());
	CPPUNIT_ASSERT_EQUAL(std::string(kInvalidId), calls[0].id);
	CPPUNIT_ASSERT(calls[0].inputInvalid);
	CPPUNIT_ASSERT(calls[0].input.IsNull());
	CPPUNIT_ASSERT(Contains(calls[0].inputJson, "He said \"hi\""));

	session.AddToolResult(kInvalidId, "The input is not valid JSON.", true);
	CPPUNIT_ASSERT(session.NeedsRequest());
	const ChatMessage& results = session.Messages().back();
	CPPUNIT_ASSERT_EQUAL(std::string("user"), results.role);
	CPPUNIT_ASSERT_EQUAL((size_t)1, results.blocks.size());
	CPPUNIT_ASSERT(results.blocks[0].isError);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"tool_result\","
		"\"tool_use_id\":\"" + std::string(kInvalidId) + "\",\"content\":"
		"\"The input is not valid JSON.\",\"is_error\":true}"),
		results.blocks[0].ToJson().Serialize());

	// The tool_use block itself is replayed with {} for its input.
	JsonValue request = Parsed(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("{}"), request.Find("messages")->At(1)
		.Find("content")->At(0).Find("input")->Serialize());
	CheckConversation(session.BuildRequest());
}


void
ChatSessionTest::TestUnknownResultIgnored()
{
	ChatSession session;
	session.AddUserMessage("Read main.cpp.");
	session.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));

	session.AddToolResult("toolu_01Unknown", "text", false);
	CPPUNIT_ASSERT(session.HasPendingToolCalls());
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL((size_t)2, session.Messages().size());

	session.AddToolResult(kReadId, "int main() {}", false);
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL((size_t)3, session.Messages().size());

	// An id answered already changes nothing.
	session.AddToolResult(kReadId, "again", true);
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL((size_t)3, session.Messages().size());
	CPPUNIT_ASSERT_EQUAL((size_t)1, session.Messages()[2].blocks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("int main() {}"),
		session.Messages()[2].blocks[0].content);
	CPPUNIT_ASSERT(!session.Messages()[2].blocks[0].isError);
}


void
ChatSessionTest::TestCancel()
{
	ChatSession session;
	session.AddUserMessage("Where is AddUserMessage used?");
	session.AddAssistantMessage(ChatFixtureMessage("two-tool-uses.sse"));
	session.AddToolResult(kReadMainId, "int main() {}", false);

	session.CancelPendingToolCalls("The user stopped the reply.");
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "
		"assistant:text,tool_use,tool_use user:tool_result,tool_result "),
		Describe(session.Messages()));
	const ChatMessage& results = session.Messages()[2];
	CPPUNIT_ASSERT_EQUAL(std::string(kSearchId), results.blocks[0].toolUseId);
	CPPUNIT_ASSERT(results.blocks[0].isError);
	CPPUNIT_ASSERT_EQUAL(std::string("The user stopped the reply."),
		results.blocks[0].content);
	// The call that ran keeps its result.
	CPPUNIT_ASSERT_EQUAL(std::string(kReadMainId),
		results.blocks[1].toolUseId);
	CPPUNIT_ASSERT(!results.blocks[1].isError);
	CPPUNIT_ASSERT_EQUAL(std::string("int main() {}"),
		results.blocks[1].content);

	// Nothing more to cancel.
	session.CancelPendingToolCalls("Again.");
	CPPUNIT_ASSERT_EQUAL((size_t)3, session.Messages().size());

	// The next text joins the results' user message.
	session.AddUserMessage("Never mind.");
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "
		"assistant:text,tool_use,tool_use "
		"user:tool_result,tool_result,text "),
		Describe(session.Messages()));
	CheckConversation(session.BuildRequest());

	// A text while calls wait cancels them first.
	ChatSession waiting;
	waiting.AddUserMessage("Read main.cpp.");
	waiting.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));
	waiting.AddUserMessage("Stop, read App.cpp instead.");
	CPPUNIT_ASSERT(waiting.NeedsRequest());
	CPPUNIT_ASSERT(!waiting.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "
		"assistant:thinking,text,tool_use user:tool_result,text "),
		Describe(waiting.Messages()));
	CPPUNIT_ASSERT(waiting.Messages()[2].blocks[0].isError);
	CheckConversation(waiting.BuildRequest());
}


void
ChatSessionTest::TestMaxTokensWithToolUse()
{
	ChatSession session;
	session.AddUserMessage("Write a README.");
	session.AddAssistantMessage(ChatFixtureMessage(
		"max-tokens-tool-use.sse"));
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text assistant:text,tool_use "
		"user:tool_result "), Describe(session.Messages()));

	const ChatContentBlock& result = session.Messages()[2].blocks[0];
	CPPUNIT_ASSERT_EQUAL(std::string(kCutOffId), result.toolUseId);
	CPPUNIT_ASSERT(result.isError);
	CPPUNIT_ASSERT_EQUAL(std::string("The reply was cut off before the tool "
		"call was complete; the tool was not run."), result.content);

	std::string transcript = session.TranscriptMarkdown("", Labels());
	CPPUNIT_ASSERT(Contains(transcript,
		"_The reply was cut off at the token limit._\n\n"));

	session.AddUserMessage("Write it in two parts.");
	CPPUNIT_ASSERT(session.NeedsRequest());
	CheckConversation(session.BuildRequest());
}


void
ChatSessionTest::TestRefusal()
{
	ChatSession session;
	session.AddUserMessage("Scan the network.");
	session.AddAssistantMessage(ChatFixtureMessage("refusal.sse"));
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text assistant:text,tool_use "
		"user:tool_result "), Describe(session.Messages()));
	CPPUNIT_ASSERT_EQUAL(std::string("cyber"),
		session.Messages()[1].stopCategory);

	const ChatContentBlock& result = session.Messages()[2].blocks[0];
	CPPUNIT_ASSERT_EQUAL(std::string(kRefusedId), result.toolUseId);
	CPPUNIT_ASSERT(result.isError);
	CPPUNIT_ASSERT(Contains(result.content, "the tool was not run"));

	std::string transcript = session.TranscriptMarkdown("", Labels());
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nScan the network.\n\n"
		"### Claude\n\nI'll run the scanner.\n\n"
		"_Calling run_command\xe2\x80\xa6_\n\n"
		"_Claude declined this request (cyber)._\n\n"), transcript);

	// A refusal without any blocks is not kept, as the API rejects an
	// empty message, but the transcript shows it.
	session.AddUserMessage("Then explain what nmap does.");
	ChatMessage empty;
	empty.role = "assistant";
	empty.stopReason = "refusal";
	empty.stopCategory = "bio";
	session.AddAssistantMessage(empty);
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL((size_t)3, session.Messages().size());
	CPPUNIT_ASSERT(Contains(session.TranscriptMarkdown("", Labels()),
		"Then explain what nmap does.\n\n### Claude\n\n"
		"_Claude declined this request (bio)._\n\n"));
	CheckConversation(session.BuildRequest());

	// A refusal without a category has the line without one, for a reply
	// without blocks and for a reply with blocks.
	session.AddUserMessage("What is a port scan?");
	ChatMessage uncategorized;
	uncategorized.role = "assistant";
	uncategorized.stopReason = "refusal";
	session.AddAssistantMessage(uncategorized);
	session.AddUserMessage("Then only the word.");
	ChatContentBlock text;
	text.type = "text";
	text.text = "Sorry.";
	uncategorized.blocks.push_back(text);
	session.AddAssistantMessage(uncategorized);
	transcript = session.TranscriptMarkdown("", Labels());
	CPPUNIT_ASSERT(Contains(transcript, "What is a port scan?\n\n"
		"### Claude\n\n_Claude declined this request._\n\n"
		"Then only the word.\n\n"));
	CPPUNIT_ASSERT(Contains(transcript, "### Claude\n\nSorry.\n\n"
		"_Claude declined this request._\n\n"));
	CPPUNIT_ASSERT(!Contains(transcript, "()"));
	CheckConversation(session.BuildRequest());
}


void
ChatSessionTest::TestRequestReplaysThinking()
{
	ChatMessage reply = ChatFixtureMessage("thinking-reply.sse");
	const ChatContentBlock& thinking = reply.blocks[0];
	CPPUNIT_ASSERT_EQUAL(std::string("thinking"), thinking.type);
	CPPUNIT_ASSERT(!thinking.signature.empty());

	ChatSession session;
	session.AddUserMessage("What does main.cpp do?");
	session.AddAssistantMessage(reply);
	session.AddUserMessage("And App.cpp?");
	std::string body = session.BuildRequest();

	// The block is in the body exactly as the stream gave it.
	CPPUNIT_ASSERT(Contains(body, "{\"type\":\"thinking\",\"thinking\":"
		"\"The user asks what \\\"main.cpp\\\" does; the file was read "
		"above.\\nIt starts the app \xe2\x80\x94 nothing else.\","
		"\"signature\":\"" + thinking.signature + "\"}"));
	JsonValue replayed = Parsed(body).Find("messages")->At(1);
	CPPUNIT_ASSERT_EQUAL(std::string("assistant"),
		replayed.StringAt("role"));
	const JsonValue& block = replayed.Find("content")->At(0);
	CPPUNIT_ASSERT_EQUAL(thinking.text, block.StringAt("thinking"));
	CPPUNIT_ASSERT_EQUAL(thinking.signature, block.StringAt("signature"));
	CheckConversation(body);

	// An empty thinking block is replayed too, with its signature.
	ChatSession tools;
	tools.AddUserMessage("Read main.cpp.");
	tools.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));
	tools.AddToolResult(kReadId, "int main() {}", false);
	body = tools.BuildRequest();
	CPPUNIT_ASSERT(Contains(body, "{\"type\":\"thinking\",\"thinking\":\"\","
		"\"signature\":\"EuYBCkQIChgCKkC7xq2Vb9Rk1Z+0aT4mW8e3yLqP5dJr6hN2sG"
		"cXf/Ov1uIwKjYtB9nEa0pZ3HmQ7lVcD4rS8gU6wFhxEgxAbCdEfGhIjKlMnOpQ=="
		"\"}"));
	CheckConversation(body);
}


void
ChatSessionTest::TestFailure()
{
	ChatSession session;
	session.AddUserMessage("Hello");
	session.AddFailure("overloaded_error: Overloaded");
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "),
		Describe(session.Messages()));
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nHello\n\n"
		"_The request failed: overloaded_error: Overloaded_\n\n"),
		session.TranscriptMarkdown("", Labels()));

	// Asking again adds to the unanswered user message; the failure stays
	// where it happened.
	session.AddUserMessage("Hello again");
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text,text "),
		Describe(session.Messages()));
	CheckConversation(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nHello\n\n"
		"_The request failed: overloaded_error: Overloaded_\n\n"
		"Hello again\n\n"), session.TranscriptMarkdown("", Labels()));

	// A failure of the request that carries tool results comes after them,
	// with no heading of its own.
	ChatSession tools;
	tools.AddUserMessage("Read main.cpp.");
	tools.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));
	tools.AddToolResult(kReadId, "int main() {}", false);
	tools.AddFailure("curl: (28) Operation timed out");
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nRead main.cpp.\n\n"
		"### Claude\n\nI'll read the file.\n\n"
		"_Calling read_file\xe2\x80\xa6_\n\n"
		"_The request failed: curl: (28) Operation timed out_\n\n"),
		tools.TranscriptMarkdown("", Labels()));
}


void
ChatSessionTest::TestNote()
{
	ChatSession session;
	session.AddUserMessage("Hello");
	session.AddNote("Stopped.");
	CPPUNIT_ASSERT(session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("user:text "),
		Describe(session.Messages()));
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nHello\n\n_Stopped._\n\n"),
		session.TranscriptMarkdown("", Labels()));

	// The note stays where it was made, without the failure's label, and
	// the texts after it come after it.
	session.AddUserMessage("Hello again");
	session.AddAssistantMessage(ChatFixtureMessage("thinking-reply.sse"));
	CPPUNIT_ASSERT_EQUAL(std::string("user:text,text assistant:thinking,"
		"text "), Describe(session.Messages()));
	CheckConversation(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nHello\n\n_Stopped._\n\n"
		"Hello again\n\n"
		"### Claude\n\nIt creates the application object and runs it.\n\n"),
		session.TranscriptMarkdown("", Labels()));
}


void
ChatSessionTest::TestTranscript()
{
	ChatSession session;
	session.AddUserMessage("Read main.cpp.");
	session.AddAssistantMessage(ChatFixtureMessage("two-tool-uses.sse"));
	session.SetToolNote(kReadMainId, "Read src/app/main.cpp");
	session.AddToolResult(kSearchId, "src/core/ChatSession.cpp:12", false);
	session.AddToolResult(kReadMainId, "int main() {}", false);
	session.AddAssistantMessage(ChatFixtureMessage("thinking-reply.sse"));
	session.AddUserMessage("Write a test for it.\n");
	session.AddFailure("overloaded_error:\nOverloaded ");

	// The tool results do not end the assistant's section: one heading
	// covers the reply before them and the reply after them.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"### You\n\n"
		"Read main.cpp.\n\n"
		"### Claude\n\n"
		"I'll search for the function and read the main file.\n\n"
		"_Calling search_project\xe2\x80\xa6_\n\n"
		"_Read src/app/main.cpp_\n\n"
		"It creates the application object and runs it.\n\n"
		"### You\n\n"
		"Write a test for it.\n\n"
		"_The request failed: overloaded_error: Overloaded_\n\n"
		"### Claude\n\n"
		"Here is a test:\n\n"),
		session.TranscriptMarkdown("Here is a test:\n", Labels()));

	// Without streaming text the transcript ends after the failure.
	CPPUNIT_ASSERT(Contains(session.TranscriptMarkdown("", Labels()),
		"Overloaded_\n\n"));
	CPPUNIT_ASSERT(!Contains(session.TranscriptMarkdown("", Labels()),
		"Here is"));
}


// A turn that calls tools, as the service sends it: assistant messages
// with only a tool_use block, separated by user messages with only tool
// results. One heading covers the turn, until the next user text.
void
ChatSessionTest::TestTranscriptOneHeadingPerTurn()
{
	static const char* const kCallId = "toolu_01Tw8KcN3vRm6ZqL2xPbYh7D";

	ChatSession session;
	session.AddUserMessage("Read main.cpp.");
	ChatMessage call;
	call.role = "assistant";
	call.stopReason = "tool_use";
	ChatContentBlock use;
	use.type = "tool_use";
	use.id = kCallId;
	use.name = "read_file";
	use.inputJson = "{\"path\":\"src/main.cpp\"}";
	use.input = Parsed(use.inputJson);
	call.blocks.push_back(use);
	session.AddAssistantMessage(call);
	session.SetToolNote(kCallId, "Read src/main.cpp");
	session.AddToolResult(kCallId, "int main() {}", false);
	CPPUNIT_ASSERT_EQUAL(std::string("user:text assistant:tool_use "
		"user:tool_result "), Describe(session.Messages()));

	// The reply that streams after the results has no heading of its own
	// either.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"### You\n\nRead main.cpp.\n\n"
		"### Claude\n\n"
		"_Read src/main.cpp_\n\n"
		"It creates\n\n"),
		session.TranscriptMarkdown("It creates", Labels()));

	session.AddAssistantMessage(ChatFixtureMessage("thinking-reply.sse"));
	CPPUNIT_ASSERT_EQUAL(std::string(
		"### You\n\nRead main.cpp.\n\n"
		"### Claude\n\n"
		"_Read src/main.cpp_\n\n"
		"It creates the application object and runs it.\n\n"),
		session.TranscriptMarkdown("", Labels()));

	// The next user text ends the assistant's section: the reply to it has
	// a heading again.
	session.AddUserMessage("And App.cpp?");
	session.AddAssistantMessage(ChatFixtureMessage("text-reply.sse"));
	CheckConversation(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string(
		"### You\n\nRead main.cpp.\n\n"
		"### Claude\n\n"
		"_Read src/main.cpp_\n\n"
		"It creates the application object and runs it.\n\n"
		"### You\n\nAnd App.cpp?\n\n"
		"### Claude\n\n"
		"Hello! I can read, search and edit the files of this project.\n\n"),
		session.TranscriptMarkdown("", Labels()));
}


void
ChatSessionTest::TestClear()
{
	ChatSession session;
	session.SetModel("claude-sonnet-5-5");
	session.SetSystemPrompt("Be brief.");
	session.AddUserMessage("Read main.cpp.");
	session.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));
	session.SetToolNote(kReadId, "Read src/main.cpp");
	session.AddFailure("overloaded_error: Overloaded");
	CPPUNIT_ASSERT(session.HasPendingToolCalls());

	session.Clear();
	CPPUNIT_ASSERT(session.Messages().empty());
	CPPUNIT_ASSERT(!session.HasPendingToolCalls());
	CPPUNIT_ASSERT(session.PendingToolCalls().empty());
	CPPUNIT_ASSERT(!session.NeedsRequest());
	CPPUNIT_ASSERT_EQUAL(std::string(),
		session.TranscriptMarkdown("", Labels()));

	// The model and the prompt stay.
	CPPUNIT_ASSERT_EQUAL(std::string("claude-sonnet-5-5"), session.Model());
	session.AddUserMessage("Hi");
	JsonValue request = Parsed(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("claude-sonnet-5-5"),
		request.StringAt("model"));
	CPPUNIT_ASSERT_EQUAL(std::string("Be brief."),
		request.Find("system")->At(0).StringAt("text"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, request.Find("messages")->Size());
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nHi\n\n"),
		session.TranscriptMarkdown("", Labels()));
}


void
ChatSessionTest::TestContext()
{
	ChatSession session;
	session.AddUserMessage("Read main.cpp.", "Mode: Plan.");
	CPPUNIT_ASSERT_EQUAL(std::string("user:text,text "),
		Describe(session.Messages()));

	// The context goes to the model before the text, and the transcript
	// does not show it.
	JsonValue request = Parsed(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(std::string("[{\"role\":\"user\",\"content\":"
		"[{\"type\":\"text\",\"text\":\"Mode: Plan.\"},"
		"{\"type\":\"text\",\"text\":\"Read main.cpp.\"}]}]"),
		request.Find("messages")->Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("### You\n\nRead main.cpp.\n\n"),
		session.TranscriptMarkdown("", Labels()));

	// The same context again is not repeated.
	session.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));
	session.AddToolResult(kReadId, "int main() {}", false);
	session.AddAssistantMessage(ChatFixtureMessage("text-reply.sse"));
	session.AddUserMessage("And App.cpp?", "Mode: Plan.");
	CPPUNIT_ASSERT_EQUAL(std::string("user:text,text "
		"assistant:thinking,text,tool_use user:tool_result assistant:text "
		"user:text "),
		Describe(session.Messages()));

	// A changed context is added, after the tool results of a user
	// message that waits; a failure note stays after the text it
	// followed.
	session.AddAssistantMessage(ChatFixtureMessage("tool-use-reply.sse"));
	session.AddToolResult(kReadId, "int main() {}", false);
	session.AddFailure("overloaded_error: Overloaded");
	session.AddUserMessage("Go on.", "Mode: Auto.");
	CPPUNIT_ASSERT_EQUAL(std::string("user:text,text "
		"assistant:thinking,text,tool_use user:tool_result assistant:text "
		"user:text assistant:thinking,text,tool_use "
		"user:tool_result,text,text "), Describe(session.Messages()));
	const ChatMessage& last = session.Messages().back();
	CPPUNIT_ASSERT_EQUAL(std::string("Mode: Auto."), last.blocks[1].text);
	CPPUNIT_ASSERT_EQUAL(std::string("Go on."), last.blocks[2].text);
	CheckConversation(session.BuildRequest());
	const std::string transcript = session.TranscriptMarkdown("", Labels());
	CPPUNIT_ASSERT(transcript.find("Mode:") == std::string::npos);
	const std::string end = "_The request failed: overloaded_error: "
		"Overloaded_\n\n### You\n\nGo on.\n\n";
	CPPUNIT_ASSERT(transcript.size() >= end.size());
	CPPUNIT_ASSERT_EQUAL(end, transcript.substr(transcript.size()
		- end.size()));

	// An empty context adds nothing and forgets nothing.
	session.AddAssistantMessage(ChatFixtureMessage("text-reply.sse"));
	session.AddUserMessage("Thanks.");
	session.AddAssistantMessage(ChatFixtureMessage("text-reply.sse"));
	session.AddUserMessage("Bye.", "Mode: Auto.");
	CPPUNIT_ASSERT_EQUAL((size_t)1, session.Messages().back().blocks.size());

	// A new conversation starts with the context again.
	session.Clear();
	session.AddUserMessage("Hi", "Mode: Auto.");
	CPPUNIT_ASSERT_EQUAL(std::string("user:text,text "),
		Describe(session.Messages()));
}


// A finished turn that read a file: a context, thinking, a tool call with
// its note and result, a closing text and a note.
static void
FillSession(ChatSession& session)
{
	session.SetSystemPrompt("You help.");
	session.SetTools(Parsed(kTools));
	session.AddUserMessage("Please  read\n a.cpp", "Mode: Allow.");

	ChatContentBlock thinking;
	thinking.type = "thinking";
	thinking.signature = "c2lnbmF0dXJl";
	ChatContentBlock text;
	text.type = "text";
	text.text = "I'll read it.";
	ChatContentBlock use;
	use.type = "tool_use";
	use.id = "toolu_1";
	use.name = "read_file";
	use.inputJson = "{\"path\":\"a.cpp\"}";
	use.input = Parsed(use.inputJson);
	ChatMessage reply;
	reply.role = "assistant";
	reply.stopReason = "tool_use";
	reply.blocks = { thinking, text, use };
	session.AddAssistantMessage(reply);
	session.SetToolNote("toolu_1", "Read a.cpp");
	session.AddToolResult("toolu_1", "int x;\n", false);

	ChatContentBlock done;
	done.type = "text";
	done.text = "It declares x.";
	ChatMessage end;
	end.role = "assistant";
	end.stopReason = "end_turn";
	end.blocks = { done };
	session.AddAssistantMessage(end);
	session.AddNote("Saved.");
}


void
ChatSessionTest::TestSaveAndRestore()
{
	ChatSession session;
	FillSession(session);
	CPPUNIT_ASSERT_EQUAL(std::string("Please read a.cpp"), session.Title());
	CPPUNIT_ASSERT_EQUAL(std::string("Please\xE2\x80\xA6"),
		session.Title(7));

	// Through the JSON text, as a file holds it.
	const JsonValue saved = Parsed(session.ToJson().Serialize());
	ChatSession restored;
	restored.SetSystemPrompt("You help.");
	restored.SetTools(Parsed(kTools));
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, restored.FromJson(saved, error));
	CPPUNIT_ASSERT_EQUAL(session.BuildRequest(), restored.BuildRequest());
	CPPUNIT_ASSERT_EQUAL(session.TranscriptMarkdown("", Labels()),
		restored.TranscriptMarkdown("", Labels()));
	CPPUNIT_ASSERT_EQUAL(std::string("tool_use"),
		restored.Messages()[1].stopReason);
	CPPUNIT_ASSERT(restored.Messages()[0].blocks[0].context);
	CPPUNIT_ASSERT(!restored.NeedsRequest());
	CPPUNIT_ASSERT(!restored.HasPendingToolCalls());
	CPPUNIT_ASSERT_EQUAL(session.Title(), restored.Title());

	// The same context is not added again after the restore.
	session.AddUserMessage("And b.cpp?", "Mode: Allow.");
	restored.AddUserMessage("And b.cpp?", "Mode: Allow.");
	CPPUNIT_ASSERT_EQUAL(session.BuildRequest(), restored.BuildRequest());

	// Something else leaves the session as it was.
	const size_t count = restored.Messages().size();
	CPPUNIT_ASSERT(!restored.FromJson(Parsed("{\"version\":2}"), error));
	CPPUNIT_ASSERT(!error.empty());
	CPPUNIT_ASSERT(!restored.FromJson(Parsed("{\"version\":1,\"messages\":"
		"[{\"role\":\"system\",\"content\":[]}]}"), error));
	CPPUNIT_ASSERT_EQUAL(count, restored.Messages().size());
}


void
ChatSessionTest::TestHistoryFiles()
{
	const std::string directory = FreshDirectory("chat-history");
	CPPUNIT_ASSERT(!directory.empty());

	ChatSession session;
	FillSession(session);
	std::string error;
	const std::string first = NewConversationPath(directory, 100);
	CPPUNIT_ASSERT_EQUAL(directory + "/chat-100.json", first);
	CPPUNIT_ASSERT_MESSAGE(error, SaveConversation(first, "/boot/home/app",
		session, 100, error));
	CPPUNIT_ASSERT_EQUAL(directory + "/chat-100-2.json",
		NewConversationPath(directory, 100));

	// Another project's, a newer one of this project and a file that is no
	// conversation.
	CPPUNIT_ASSERT(SaveConversation(directory + "/chat-200.json",
		"/boot/home/other", session, 200, error));
	ChatSession empty;
	CPPUNIT_ASSERT(SaveConversation(directory + "/chat-300.json",
		"/boot/home/app", empty, 300, error));
	std::ofstream(directory + "/chat-bad.json") << "not json";

	const std::vector<SavedConversation> saved
		= ListConversations(directory, "/boot/home/app");
	CPPUNIT_ASSERT_EQUAL((size_t)2, saved.size());
	CPPUNIT_ASSERT_EQUAL((int64_t)300, saved[0].updated);
	CPPUNIT_ASSERT_EQUAL(std::string(), saved[0].title);
	CPPUNIT_ASSERT_EQUAL(first, saved[1].path);
	CPPUNIT_ASSERT_EQUAL(std::string("Please read a.cpp"), saved[1].title);

	ChatSession loaded;
	loaded.SetSystemPrompt("You help.");
	loaded.SetTools(Parsed(kTools));
	CPPUNIT_ASSERT_MESSAGE(error, LoadConversation(first, loaded, error));
	CPPUNIT_ASSERT_EQUAL(session.BuildRequest(), loaded.BuildRequest());
	CPPUNIT_ASSERT(!LoadConversation(directory + "/chat-bad.json", loaded,
		error));
	CPPUNIT_ASSERT(!LoadConversation(directory + "/missing.json", loaded,
		error));

	// A save replaces the file and leaves no temporary file.
	session.AddUserMessage("More?");
	CPPUNIT_ASSERT(SaveConversation(first, "/boot/home/app", session, 400,
		error));
	CPPUNIT_ASSERT_EQUAL((int64_t)400,
		ListConversations(directory, "/boot/home/app")[0].updated);
	for (const std::string& name : DirectoryEntries(directory))
		CPPUNIT_ASSERT_MESSAGE(name, !Contains(name, ".tmp"));
}


void
ChatSessionTest::TestContextTokens()
{
	ChatSession session;
	session.AddUserMessage("Hello");
	session.AddAssistantMessage(TextReply("Hi."));

	// Without a usage, a byte in four of the next request.
	CPPUNIT_ASSERT_EQUAL((int64_t)(session.BuildRequest().size() / 4),
		session.ContextTokens());
	CPPUNIT_ASSERT(session.CanCompact());
	CPPUNIT_ASSERT(!session.ShouldCompact());

	// The Messages API counts the cached tokens apart.
	ChatUsage usage;
	usage.inputTokens = 100;
	usage.outputTokens = 50;
	usage.cacheReadInputTokens = 300000;
	usage.cacheCreationInputTokens = 99850;
	session.SetUsage(usage, false);
	CPPUNIT_ASSERT_EQUAL(kCompactionTokens, session.ContextTokens());
	CPPUNIT_ASSERT(session.ShouldCompact());

	// Chat Completions counts them in the prompt tokens.
	session.SetUsage(usage, true);
	CPPUNIT_ASSERT_EQUAL((int64_t)150, session.ContextTokens());
	CPPUNIT_ASSERT(!session.ShouldCompact());

	// Not while a request is due.
	session.SetUsage(usage, false);
	session.AddUserMessage("More");
	CPPUNIT_ASSERT(!session.CanCompact());
	CPPUNIT_ASSERT(!session.ShouldCompact());

	session.Clear();
	CPPUNIT_ASSERT_EQUAL((int64_t)(session.BuildRequest().size() / 4),
		session.ContextTokens());
}


void
ChatSessionTest::TestCompaction()
{
	const std::string mode = "[HiLo] Allow mode.";
	ChatSession session;
	session.SetSystemPrompt("You help.");
	session.SetTools(Parsed(kTools));
	session.AddUserMessage("Fix the build.", mode);
	CPPUNIT_ASSERT(!session.CanCompact());
	std::string error;
	CPPUNIT_ASSERT(!session.Compact(TextReply("Too early."), error));
	session.AddAssistantMessage(TextReply("Fixed it."));
	CPPUNIT_ASSERT(session.CanCompact());

	// The request: the conversation, then a user message that asks for
	// the summary.
	const std::string body = session.BuildCompactionRequest();
	CheckConversation(body);
	JsonValue request = Parsed(body);
	CPPUNIT_ASSERT_EQUAL((size_t)1, request.Find("tools")->Size());
	const JsonValue& messages = *request.Find("messages");
	CPPUNIT_ASSERT_EQUAL((size_t)3, messages.Size());
	CPPUNIT_ASSERT(Contains(messages.At(2).Find("content")->At(0)
		.StringAt("text"), "Do not call any tools"));

	// A reply that is cut off, declined or without text changes nothing.
	CPPUNIT_ASSERT(!session.Compact(TextReply("Part", "max_tokens"),
		error));
	CPPUNIT_ASSERT(Contains(error, "cut off"));
	CPPUNIT_ASSERT(!session.Compact(TextReply("No", "refusal"), error));
	ChatMessage toolOnly = TextReply("");
	toolOnly.blocks[0].type = "tool_use";
	CPPUNIT_ASSERT(!session.Compact(toolOnly, error));
	CPPUNIT_ASSERT(!session.Compact(TextReply(" \n "), error));
	CPPUNIT_ASSERT_EQUAL((size_t)0, session.CompactedCount());
	CPPUNIT_ASSERT(session.Summary().empty());

	ChatUsage usage;
	usage.inputTokens = kCompactionTokens;
	session.SetUsage(usage, false);
	CPPUNIT_ASSERT(session.Compact(TextReply("\n The build is fixed. \n"),
		error));
	CPPUNIT_ASSERT_EQUAL((size_t)2, session.CompactedCount());
	CPPUNIT_ASSERT_EQUAL(std::string("The build is fixed."),
		session.Summary());
	CPPUNIT_ASSERT(!session.CanCompact());
	CPPUNIT_ASSERT(session.ContextTokens() < kCompactionTokens);

	// The transcript keeps every message.
	CPPUNIT_ASSERT_EQUAL((size_t)2, session.Messages().size());
	CPPUNIT_ASSERT(Contains(session.TranscriptMarkdown("", Labels()),
		"Fixed it."));

	// The next request sends the summary, the mode again and the new text.
	session.AddUserMessage("Now run the tests.", mode);
	CheckConversation(session.BuildRequest());
	request = Parsed(session.BuildRequest());
	CPPUNIT_ASSERT_EQUAL((size_t)1, request.Find("messages")->Size());
	const JsonValue& content = *request.Find("messages")->At(0)
		.Find("content");
	CPPUNIT_ASSERT_EQUAL((size_t)3, content.Size());
	CPPUNIT_ASSERT(Contains(content.At(0).StringAt("text"),
		"was compacted"));
	CPPUNIT_ASSERT(Contains(content.At(0).StringAt("text"),
		"The build is fixed."));
	CPPUNIT_ASSERT_EQUAL(mode, content.At(1).StringAt("text"));
	CPPUNIT_ASSERT_EQUAL(std::string("Now run the tests."),
		content.At(2).StringAt("text"));
	CPPUNIT_ASSERT(!Contains(session.TranscriptMarkdown("", Labels()),
		"was compacted"));

	// A second compaction asks with the first summary.
	session.AddAssistantMessage(TextReply("They pass."));
	CPPUNIT_ASSERT(session.CanCompact());
	CheckConversation(session.BuildCompactionRequest());
	CPPUNIT_ASSERT(Contains(session.BuildCompactionRequest(),
		"The build is fixed."));

	// The compaction is saved and restored.
	ChatSession restored;
	restored.SetSystemPrompt("You help.");
	restored.SetTools(Parsed(kTools));
	CPPUNIT_ASSERT_MESSAGE(error, restored.FromJson(session.ToJson(), error));
	CPPUNIT_ASSERT_EQUAL((size_t)2, restored.CompactedCount());
	CPPUNIT_ASSERT_EQUAL(session.Summary(), restored.Summary());
	CPPUNIT_ASSERT_EQUAL(session.BuildRequest(), restored.BuildRequest());

	JsonValue broken = session.ToJson();
	broken.Set("compacted", JsonValue::Number(9));
	CPPUNIT_ASSERT(!restored.FromJson(broken, error));
	CPPUNIT_ASSERT_EQUAL((size_t)2, restored.CompactedCount());

	session.Clear();
	CPPUNIT_ASSERT_EQUAL((size_t)0, session.CompactedCount());
	CPPUNIT_ASSERT(session.Summary().empty());
}


void
ChatSessionTest::TestCompactionLimit()
{
	// An unknown window, and a large one, give the cap.
	CPPUNIT_ASSERT_EQUAL(kCompactionTokens, ChatCompactionLimit(0, 64000));
	CPPUNIT_ASSERT_EQUAL(kCompactionTokens,
		ChatCompactionLimit(1000000, 64000));
	// Three quarters of what a reply leaves of the window.
	CPPUNIT_ASSERT_EQUAL((int64_t)102000, ChatCompactionLimit(200000, 64000));
	CPPUNIT_ASSERT_EQUAL((int64_t)24576, ChatCompactionLimit(32768, 0));
	// The room is at least half the window.
	CPPUNIT_ASSERT_EQUAL((int64_t)3072, ChatCompactionLimit(8192, 8000));

	for (const ChatModelInfo& model : ChatModels()) {
		CPPUNIT_ASSERT(model.contextTokens > 0);
		CPPUNIT_ASSERT_EQUAL(model.contextTokens,
			ChatModelContextTokens(model.id));
	}
	CPPUNIT_ASSERT_EQUAL((int64_t)0, ChatModelContextTokens("gpt-local"));

	ChatSession session;
	CPPUNIT_ASSERT_EQUAL(kCompactionTokens, session.CompactionLimit());
	session.SetCompactionLimit(1000);
	session.AddUserMessage(std::string(8000, 'x'));
	session.AddAssistantMessage(TextReply("Hi."));
	CPPUNIT_ASSERT(session.ShouldCompact());
	session.SetCompactionLimit(kCompactionTokens);
	CPPUNIT_ASSERT(!session.ShouldCompact());
	CPPUNIT_ASSERT(session.CanCompact());
	session.SetCompactionLimit(1000);
	session.Clear();
	CPPUNIT_ASSERT_EQUAL((int64_t)1000, session.CompactionLimit());
	session.SetCompactionLimit(0);
	CPPUNIT_ASSERT_EQUAL(kCompactionTokens, session.CompactionLimit());

	// An endpoint keeps its context window, and leaves it out unknown.
	ChatEndpoint endpoint;
	endpoint.id = "local";
	endpoint.name = "Local";
	endpoint.baseUrl = "http://localhost:11434/v1";
	endpoint.auth = ChatEndpointAuth::None;
	endpoint.models = { "qwen" };
	CPPUNIT_ASSERT(!Contains(ChatEndpointsToJson({ endpoint }),
		"context_tokens"));
	endpoint.contextTokens = 32768;
	std::vector<ChatEndpoint> endpoints;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ChatEndpointsFromJson(
		ChatEndpointsToJson({ endpoint }), endpoints, error));
	CPPUNIT_ASSERT_EQUAL((size_t)1, endpoints.size());
	CPPUNIT_ASSERT_EQUAL((int64_t)32768, endpoints[0].contextTokens);
	endpoint.contextTokens = -1;
	CPPUNIT_ASSERT(!ValidateChatEndpoint(endpoint, error));
	CPPUNIT_ASSERT(Contains(error, "context window"));
}


CppUnit::Test*
ChatSessionTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatSessionTest");
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("UserTurn",
		&ChatSessionTest::TestUserTurn));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"AssistantEndsTurn", &ChatSessionTest::TestAssistantEndsTurn));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"PendingToolCalls", &ChatSessionTest::TestPendingToolCalls));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"ToolResultError", &ChatSessionTest::TestToolResultError));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"UnknownResultIgnored", &ChatSessionTest::TestUnknownResultIgnored));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Cancel",
		&ChatSessionTest::TestCancel));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"MaxTokensWithToolUse", &ChatSessionTest::TestMaxTokensWithToolUse));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Refusal",
		&ChatSessionTest::TestRefusal));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"RequestReplaysThinking",
		&ChatSessionTest::TestRequestReplaysThinking));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Failure",
		&ChatSessionTest::TestFailure));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Note",
		&ChatSessionTest::TestNote));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Transcript",
		&ChatSessionTest::TestTranscript));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"TranscriptOneHeadingPerTurn",
		&ChatSessionTest::TestTranscriptOneHeadingPerTurn));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Clear",
		&ChatSessionTest::TestClear));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Context",
		&ChatSessionTest::TestContext));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"SaveAndRestore", &ChatSessionTest::TestSaveAndRestore));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("HistoryFiles",
		&ChatSessionTest::TestHistoryFiles));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"ContextTokens", &ChatSessionTest::TestContextTokens));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>("Compaction",
		&ChatSessionTest::TestCompaction));
	suite->addTest(new CppUnit::TestCaller<ChatSessionTest>(
		"CompactionLimit", &ChatSessionTest::TestCompactionLimit));
	return suite;
}
