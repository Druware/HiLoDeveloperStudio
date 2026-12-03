/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SESSION_H
#define CHAT_SESSION_H


#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "ChatEndpoint.h"
#include "ChatProtocol.h"
#include "Json.h"


namespace HiLo {


// The largest size of the conversation, in tokens, from which it is
// compacted at the end of a turn, and the limit when the model's context
// window is not known.
static const int64_t kCompactionTokens = 400000;


// The size from which a conversation with a model of that context window
// is compacted, when its replies may take up to maxReplyTokens (0 when
// that is not known): three quarters of what the window leaves for the
// conversation besides a reply, so that a turn's tool calls have room to
// grow, but at most kCompactionTokens. The room is at least half the
// window, for a reply limit that would leave less. kCompactionTokens for a
// window of 0.
int64_t			ChatCompactionLimit(int64_t contextTokens,
					int64_t maxReplyTokens);


// A tool_use block of the last assistant message that waits for its
// result.
struct ChatToolCall {
	std::string		id;
	std::string		name;
	// The parsed input, an object; null when inputInvalid.
	JsonValue		input;
	// The input's JSON text did not parse; the host answers the call with
	// an error result without running the tool.
	bool			inputInvalid = false;
	std::string		inputJson;
};


// The strings of the transcript, translated by the UI.
struct ChatTranscriptLabels {
	// "You".
	std::string		user;
	// "Claude".
	std::string		assistant;
	// "Calling %tool%…"; %tool% is replaced by the tool's name.
	std::string		calling;
	// "Claude declined this request (%category%)."; %category% is replaced
	// by the refusal's category.
	std::string		declined;
	// "Claude declined this request.", for a refusal without a category.
	std::string		declinedNoCategory;
	// "The reply was cut off at the token limit."
	std::string		cutOff;
	// "The request failed: %error%"; %error% is replaced by the error.
	std::string		failed;
};


// The state of one conversation with Claude: the messages of the Messages
// API, the tool calls that wait for results, and what the transcript shows
// besides the messages.
//
// The messages are append-only: no earlier message is ever changed, so
// that thinking blocks and the prompt cache stay valid. The one exception
// is the last message while it is a user message that has no reply yet:
// a new user text is appended to it, after its tool results, so that user
// and assistant messages alternate. Every tool_use block is answered by a
// tool_result in the next user message, all of them in one message in the
// order of the tool_use blocks; a call that is not run gets an error
// result, as the API rejects a conversation with an unanswered tool_use.
class ChatSession {
public:
								ChatSession();

			// kDefaultChatModel until set.
			void				SetModel(const std::string& model);
			const std::string&	Model() const;
			// The endpoint the conversation is with: the id of a configured
			// endpoint (ChatEndpoint), or empty, the default, for the
			// Anthropic Messages API. Like the model it is meant to stay
			// for a conversation, and it is saved with it.
			void				SetEndpoint(const std::string& id);
			const std::string&	Endpoint() const;
			void				SetSystemPrompt(const std::string& prompt);
			// A JSON array of tool objects, as BuildMessagesRequest() takes
			// it.
			void				SetTools(const JsonValue& tools);

			const std::vector<ChatMessage>& Messages() const;

			// Adds the user's text: as a new user message, or as a text
			// block appended to the last message when that is a user
			// message (complete tool results, a cancelled turn or a failed
			// request). Calls that still wait for results are cancelled
			// first. A context, a text for the model that the transcript
			// does not show (the note of the chat's mode), goes before the
			// text as a block of its own, but only when it is not empty
			// and differs from the context last added since the
			// conversation started, so that it is sent once per change.
			// Afterwards NeedsRequest() is true.
			void				AddUserMessage(const std::string& text,
									const std::string& context
										= std::string());

			// The body of the next request: the model, the system prompt,
			// the tools and the messages, with effort "high" and fallbacks
			// when the model takes them.
			std::string			BuildRequest() const;
			// The body of the next request to a configured endpoint, the
			// one Endpoint() names: Chat Completions with the model, the
			// system prompt, the tools and the messages
			// (BuildChatCompletionsRequest()).
			std::string			BuildCompletionsRequest(
									const ChatEndpoint& endpoint) const;

			// Adds the reply of a completed stream. With the stop reason
			// "tool_use" its tool_use blocks wait for results, a block
			// whose input is invalid too, so that the host answers it with
			// an error. With any other stop reason ("max_tokens", when the
			// input may be cut off, or "refusal") no tool is run: every
			// tool_use block gets an error result at once. A reply without
			// any blocks is not added, as the API rejects an empty message
			// before the last one; its refusal or cut-off is still shown in
			// the transcript. A tool_use block whose id is empty or used
			// before in the conversation gets a new one ("toolu_hc_<n>"),
			// as some Chat Completions servers repeat ids such as
			// "call_1" in every reply. Afterwards NeedsRequest() is false.
			void				AddAssistantMessage(
									const ChatMessage& message);

			// Notes a request that failed before its reply completed, for
			// the transcript, after the messages so far; the messages do
			// not change. Afterwards NeedsRequest() is false: a new user
			// text, which is appended to the unanswered user message, asks
			// again.
			void				AddFailure(const std::string& error);

			// Notes text for the transcript, after the messages so far, as
			// a failure is noted but without the failure's label. Neither
			// the messages nor NeedsRequest() change.
			void				AddNote(const std::string& text);

			// The calls of the last assistant message that have no result
			// yet, in the order of their tool_use blocks.
			std::vector<ChatToolCall> PendingToolCalls() const;
			bool				HasPendingToolCalls() const;
			// Answers a waiting call; an unknown or already answered id is
			// ignored. When the last waiting call is answered, the results
			// become one user message, in tool_use order, and NeedsRequest()
			// is true.
			void				AddToolResult(const std::string& id,
									const std::string& content,
									bool isError);
			// Answers every waiting call with an error result that gives
			// reason; NeedsRequest() is false afterwards.
			void				CancelPendingToolCalls(
									const std::string& reason);

			// The conversation ends with a user message that waits to be
			// sent.
			bool				NeedsRequest() const;

			// Notes the usage of the last completed reply, which tells how
			// large the conversation is: for the Messages API the input,
			// cache read, cache creation and output tokens, for Chat
			// Completions (completions true, where the prompt tokens hold
			// the cached ones) the prompt and completion tokens.
			void				SetUsage(const ChatUsage& usage,
									bool completions);
			// The size of the conversation in tokens: the last usage, or,
			// when there is none (no reply since the conversation started,
			// was opened or compacted, or a server that sends no usage), an
			// estimate of a byte in four of the next request.
			int64_t				ContextTokens() const;

			// Compaction replaces the messages sent so far by a summary the
			// model writes of them: later requests send the summary, as a
			// context block before the first message after it, and the
			// messages that came since. The transcript and the saved
			// conversation keep every message.
			//
			// Whether the conversation can be compacted now: between turns,
			// with nothing waiting, when it ends with an assistant message
			// that came after the last compaction.
			bool				CanCompact() const;
			// The size from which ShouldCompact() is true;
			// kCompactionTokens until set (ChatCompactionLimit()). Like the
			// model it stays for the conversation, Clear() included.
			void				SetCompactionLimit(int64_t tokens);
			int64_t				CompactionLimit() const;
			// CanCompact() and ContextTokens() reached CompactionLimit().
			bool				ShouldCompact() const;
			// The body of the request that asks for the summary: the next
			// request's, with a user message after the messages that asks
			// for a summary of the conversation, including an earlier
			// summary, and for no tool call. The tools stay, so that the
			// prompt cache holds.
			std::string			BuildCompactionRequest() const;
			std::string			BuildCompactionCompletionsRequest(
									const ChatEndpoint& endpoint) const;
			// Compacts the conversation with the reply to the compaction
			// request, whose text blocks are the summary; its tool calls
			// are ignored. Every message so far is compacted, the usage is
			// forgotten and the next context is added again, as the one
			// sent before is compacted. False, with the conversation
			// unchanged and the reason in error, when CanCompact() is false
			// or the reply was cut off, declined or holds no text.
			bool				Compact(const ChatMessage& reply,
									std::string& error);
			// The number of leading messages that are no longer sent, and
			// the summary sent in their place; 0 and empty before the
			// first compaction.
			size_t				CompactedCount() const;
			const std::string&	Summary() const;

			// What the host did for a tool call, shown in the transcript in
			// place of the "Calling …" line.
			void				SetToolNote(const std::string& id,
									const std::string& note);

			// Starts a new conversation; the model, the endpoint, the
			// system prompt and the tools stay, and the next context is
			// added again.
			void				Clear();

			// The conversation for saving: the model, the endpoint when it
			// is not the Anthropic one, the messages (with the
			// stop reasons and the context blocks, which the wire form leaves
			// out), the transcript's notes and tool notes, the last
			// context and, once it was compacted, the number of compacted
			// messages and the summary (not the usage). Calls that still wait are left out, so it is meant
			// for the time between turns.
			JsonValue			ToJson() const;
			// Restores a conversation that ToJson() made, in place of the
			// current one, with its endpoint (the Anthropic one when the
			// JSON names none); the system prompt and the tools stay as
			// set.
			// Afterwards nothing waits and NeedsRequest() is false: an
			// unanswered user message is asked again by the next text, as
			// after a failure. False, with the session unchanged and the
			// reason in error, for JSON that does not fit.
			bool				FromJson(const JsonValue& json,
									std::string& error);

			// The first text the user wrote, on one line and cut to about
			// maxLength bytes at a UTF-8 boundary with an ellipsis; empty
			// when there is none.
			std::string			Title(size_t maxLength = 60) const;

			// The conversation as Markdown, a paragraph per text and per
			// note, each followed by a blank line: "### <user>" and the
			// texts of a user message (tool results show nothing), the
			// texts of an assistant message and an italic line per
			// tool_use block (its note, or the calling line), then the
			// declined line after a refusal (the one without a category
			// when it has none) or the cut-off line after a reply that hit
			// the token limit; a failure or a note as an italic line where
			// it happened, after the user text it followed; and when
			// streamingText is not empty, that text. "### <assistant>"
			// comes before an assistant message, before the refusal or
			// cut-off of a reply without blocks and before the streaming
			// text, unless the section before is the assistant's already:
			// a user text ends that section, tool results do not, so that
			// the replies of a turn that calls tools share one heading.
			std::string			TranscriptMarkdown(
									const std::string& streamingText,
									const ChatTranscriptLabels& labels)
									const;

private:
	struct PendingCall {
		ChatToolCall	call;
		bool			answered = false;
		std::string		content;
		bool			isError = false;
	};

	enum class NoteKind {
		Failure,
		Plain,
		Declined,
		CutOff
	};

	// A transcript line that is not part of a message: a failure, a plain
	// note, or the refusal or cut-off of a reply without blocks. It is
	// shown where it happened, when there were messageCount messages and
	// the last one had blockCount blocks, so that a text appended to that
	// message later comes after it.
	struct TranscriptNote {
		size_t			messageCount;
		size_t			blockCount;
		NoteKind		kind;
		// The error of a failure, the text of a plain note, the category
		// of a refusal.
		std::string		text;
	};

			void				_AddNote(NoteKind kind,
									const std::string& text);
			std::vector<ChatMessage> _WireMessages() const;
			std::vector<ChatMessage> _CompactionMessages() const;
			void				_AnswerPendingCalls(
									const std::string& reason);
			void				_AppendMessage(std::string& markdown,
									size_t index, bool& assistantSection,
									const ChatTranscriptLabels& labels)
									const;
			void				_AppendNotes(std::string& markdown,
									size_t messageCount, size_t blockCount,
									bool& assistantSection,
									const ChatTranscriptLabels& labels)
									const;

			std::string			fModel;
			std::string			fEndpoint;
			std::string			fSystemPrompt;
			JsonValue			fTools;
			std::vector<ChatMessage> fMessages;
			std::vector<PendingCall> fPendingCalls;
				// Every call of the last assistant message until all of
				// them are answered.
			std::map<std::string, std::string> fToolNotes;
			std::vector<TranscriptNote> fNotes;
			std::string			fLastContext;
			bool				fNeedsRequest;
			int64_t				fContextTokens;
				// Of the last usage; 0 when there is none.
			int64_t				fCompactionLimit;
			size_t				fCompactedCount;
			std::string			fSummary;
};


} // namespace HiLo


#endif // CHAT_SESSION_H
