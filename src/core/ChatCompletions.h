/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_COMPLETIONS_H
#define CHAT_COMPLETIONS_H


#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "ChatEndpoint.h"
#include "ChatProtocol.h"
#include "Json.h"
#include "SseParser.h"


namespace HiLo {


// The OpenAI Chat Completions API, which the chat speaks with every
// configured endpoint (ChatEndpoint). The conversation stays in the form of
// the Messages API (ChatMessage); it is converted for each request, and the
// streamed reply is assembled back into that form, so that the session, the
// tools and the transcript work alike for both protocols.


// The tools in the form of Chat Completions: each tool object of the
// Messages API ({"name", "description", "input_schema"}) becomes
// {"type": "function", "function": {"name", "description",
// "parameters"}}.
JsonValue		ChatCompletionsTools(const JsonValue& tools);

// The messages in the form of Chat Completions: the system prompt as a
// "system" message, when there is one; a user message's tool results as
// one "tool" message each, in order (an error result's content prefixed
// with "Error: ", as the API has no error flag), followed by its texts
// joined with blank lines as one "user" message, when it has any; an
// assistant message's texts joined the same way as "content" (null when
// it has none but tool calls) and its tool_use blocks as "tool_calls",
// the arguments being the input's JSON text, or {} when it was invalid.
// Thinking blocks and blocks of other types are left out, as no Chat
// Completions server takes them back.
JsonValue		ChatCompletionsMessages(const std::string& systemPrompt,
					const std::vector<ChatMessage>& messages);

// The JSON body of a streaming POST <baseUrl>/chat/completions, compact
// and with its keys in a fixed order: model, stream, the endpoint's token
// limit as "max_tokens" or "max_completion_tokens" when it has one,
// messages and tools (left out when there are none).
std::string		BuildChatCompletionsRequest(const ChatEndpoint& endpoint,
					const std::string& model,
					const std::string& systemPrompt, const JsonValue& tools,
					const std::vector<ChatMessage>& messages);


// Builds the assistant message of a streamed Chat Completions response
// from its events, as SseParser delivers them: "data:" lines of
// chat.completion.chunk objects and the final "data: [DONE]". Only the
// first choice is read. Its delta's "content" becomes a text block and its
// "tool_calls" tool_use blocks, whose "arguments" fragments are joined and
// parsed strictly when the reply completes; reasoning texts and unknown
// members are ignored.
//
// Servers differ, so the assembler is lenient where that is safe: a tool
// call without an "index" continues the call with the same "id", or else
// the last one; a call without an id gets one ("call_<n>"); arguments that
// come as an object rather than a string are taken whole; and a stream
// that ends without [DONE] after a "finish_reason" completes in Finish().
// The finish reason becomes the stop reason of the Messages API:
// "tool_calls" (and "function_call") "tool_use", "length" "max_tokens",
// "content_filter" "refusal" and any other "end_turn", except that a
// reply with tool calls that ends with "stop" or none counts as
// "tool_use", as some servers say "stop" there.
//
// An event with an "error" member, or named "error", fails the assembler
// with "<type or code>: <message>", and so does data that is neither
// [DONE] nor a JSON object; later events are then ignored.
class ChatCompletionsAssembler : public ChatReplyAssembler {
public:
								ChatCompletionsAssembler();

	virtual	bool				HandleEvent(const SseEvent& event);
	virtual	void				Finish();

			// Started for the first chunk, BlockStarted for a chunk that
			// starts a tool call, TextDelta for one that adds text,
			// Completed for [DONE], Failed when the event failed the
			// assembler and None for anything else; a chunk that does
			// several of these reports the first of them in that order.
	virtual	Change				LastChange() const;
	virtual	const std::string&	LastTextDelta() const;
	virtual	size_t				LastBlockIndex() const;
	virtual	bool				IsComplete() const;
	virtual	bool				IsFailed() const;
	virtual	const std::string&	Error() const;
	virtual	const ChatMessage&	Message() const;

			// The "model" the last chunk that had one named; empty when
			// none did.
			const std::string&	Model() const;
			// prompt_tokens, completion_tokens and
			// prompt_tokens_details.cached_tokens, as far as the server
			// sent them.
			ChatUsage			Usage() const;

private:
			bool				_Fail(const std::string& error);
			bool				_HandleToolCall(const JsonValue& call);
			void				_Complete();

			ChatMessage			fMessage;
			std::map<int64_t, size_t> fToolPositions;
				// The position in fMessage.blocks of each tool call index.
			size_t				fTextPosition;
			bool				fHasText;
			size_t				fLastToolPosition;
			bool				fHasTool;
			size_t				fToolCount;
			std::string			fFinishReason;
			std::string			fModel;
			ChatUsage			fUsage;
			Change				fLastChange;
			std::string			fLastTextDelta;
			size_t				fLastBlockIndex;
			bool				fStarted;
			bool				fComplete;
			bool				fFailed;
			std::string			fError;
};


} // namespace HiLo


#endif // CHAT_COMPLETIONS_H
