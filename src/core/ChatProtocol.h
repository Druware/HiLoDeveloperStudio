/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_PROTOCOL_H
#define CHAT_PROTOCOL_H


#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "Json.h"
#include "SseParser.h"


namespace HiLo {


// One content block of a message of the Anthropic Messages API. Which
// members are used depends on the type; a block of a type not listed here,
// such as "redacted_thinking" or "fallback", is kept whole in raw and
// replayed as it came.
struct ChatContentBlock {
	// "text", "thinking", "tool_use", "tool_result" or another type.
	std::string		type;
	// text: the text; thinking: the thinking text, which is usually empty.
	std::string		text;
	// text: a text the IDE added for the model, such as the note of the
	// chat's mode, which the transcript does not show. Not serialized.
	bool			context = false;
	// thinking: the signature, which the API checks when the block is
	// replayed.
	std::string		signature;
	// tool_use.
	std::string		id;
	std::string		name;
	// tool_use: the parsed input, an object; null when inputInvalid. While
	// the block streams it holds the input of its content_block_start.
	JsonValue		input;
	// tool_use: the input's JSON text as it was received.
	std::string		inputJson;
	// tool_use: inputJson is not the text of a JSON object.
	bool			inputInvalid = false;
	// tool_result.
	std::string		toolUseId;
	std::string		content;
	bool			isError = false;
	// A block of another type, as it came.
	JsonValue		raw;

			// The wire form. A thinking block is written as it came, with
			// its signature; a tool_use block with its parsed input, or {}
			// when that is invalid; a tool_result block with "is_error"
			// only when it is true; a block of another type as raw.
			JsonValue			ToJson() const;
};


struct ChatMessage {
	// "user" or "assistant".
	std::string		role;
	std::vector<ChatContentBlock> blocks;
	// An assistant message: the stop_reason that ended it, such as
	// "end_turn", "tool_use", "max_tokens" or "refusal". Not serialized.
	std::string		stopReason;
	// An assistant message ended by a refusal: the category of its
	// stop_details, such as "cyber"; empty when none was given. Not
	// serialized.
	std::string		stopCategory;

			// {"role": ..., "content": [blocks]}.
			JsonValue			ToJson() const;
};


// A model the chat offers. The label is the product name, which is not
// translated. fallbacks says whether the model takes the server-side
// "fallbacks" parameter, with which the API answers a declined request
// with another model. contextTokens is the model's context window, the
// most tokens a request may hold with its reply.
struct ChatModelInfo {
	const char*		id;
	const char*		label;
	bool			fallbacks;
	int64_t			contextTokens;
};


// The models in the order the chat lists them; the first is the default.
const std::vector<ChatModelInfo>& ChatModels();
extern const char* const kDefaultChatModel;
// False for a model that is not in ChatModels().
bool			ChatModelSupportsFallbacks(const std::string& model);
// The context window of a model of ChatModels(); 0 for another model.
int64_t			ChatModelContextTokens(const std::string& model);


struct ChatRequestOptions {
	std::string		model;
	// Left out of the request when empty.
	std::string		systemPrompt;
	int32_t			maxTokens = 64000;
	// output_config.effort; output_config is left out when this is empty.
	std::string		effort = "high";
	// Sends "fallbacks": "default", which needs the beta header
	// "anthropic-beta: server-side-fallback-2026-07-01" (the transport's
	// business).
	bool			fallbacks = true;
};


// The JSON body of a streaming POST /v1/messages request, compact and with
// its keys in a fixed order, so that the prompt cache sees the same prefix
// on every turn: model, max_tokens, stream, system, output_config, tools,
// messages, fallbacks and cache_control (automatic prompt caching). tools
// is a JSON array of tool objects ({"name", "description",
// "input_schema"}); each is sent with "eager_input_streaming": true, and
// the key is left out when there are none. There is never a "thinking" key
// (thinking is on by default), a sampling parameter or an assistant
// prefill.
std::string		BuildMessagesRequest(const ChatRequestOptions& options,
					const JsonValue& tools,
					const std::vector<ChatMessage>& messages);


struct ChatUsage {
	int64_t			inputTokens = 0;
	int64_t			outputTokens = 0;
	int64_t			cacheReadInputTokens = 0;
	int64_t			cacheCreationInputTokens = 0;
};


// What the chat needs from the assembler of a streamed reply, whatever the
// protocol of the stream: the Messages API (ChatStreamAssembler) or Chat
// Completions (ChatCompletionsAssembler). Each builds the assistant message
// in the form of the Messages API.
class ChatReplyAssembler {
public:
	enum class Change {
		None,
		Started,
		TextDelta,
		BlockStarted,
		BlockEnded,
		Completed,
		Failed
	};

	virtual						~ChatReplyAssembler();

			// Handles one event; false when the assembler has failed, with
			// this event or an earlier one.
	virtual	bool				HandleEvent(const SseEvent& event) = 0;
			// The stream ended; an assembler may complete a reply whose
			// stream lacks its final marker. Nothing by default.
	virtual	void				Finish();

	virtual	Change				LastChange() const = 0;
	virtual	const std::string&	LastTextDelta() const = 0;
	virtual	size_t				LastBlockIndex() const = 0;
	virtual	bool				IsComplete() const = 0;
	virtual	bool				IsFailed() const = 0;
	virtual	const std::string&	Error() const = 0;
	virtual	const ChatMessage&	Message() const = 0;
};


// Builds the assistant message of a streamed response from its events, as
// SseParser delivers them: message_start, content_block_start,
// content_block_delta (text_delta, thinking_delta, signature_delta and
// input_json_delta), content_block_stop, message_delta, message_stop and
// error. ping and events of unknown types are ignored, as are deltas of
// unknown types. The event type is the SSE event name, or the data's
// "type" when the event has no name.
//
// A tool_use block's input fragments are joined and parsed strictly when
// the block stops (or, should its stop be missing, at message_stop): with
// eager input streaming they may be invalid or cut off, and such an input
// is marked inputInvalid rather than repaired. No fragments at all give
// the input of the block's content_block_start, which is {}.
//
// An error event or malformed data (data that is not a JSON object, a
// block index that is missing, unknown or used twice, a delta that does
// not fit its block, an event other than message_start before it) fails
// the assembler; later events are then ignored.
class ChatStreamAssembler : public ChatReplyAssembler {
public:
								ChatStreamAssembler();

			// Handles one event; false when the assembler has failed, with
			// this event or an earlier one.
	virtual	bool				HandleEvent(const SseEvent& event);

			// What the last HandleEvent() call changed: Started for
			// message_start, TextDelta for a text_delta, BlockStarted and
			// BlockEnded for content_block_start and content_block_stop,
			// Completed for message_stop, Failed when that call failed the
			// assembler, and None for anything else, including the events
			// ignored after completion or failure.
	virtual	Change				LastChange() const;
			// The text of the last TextDelta.
	virtual	const std::string&	LastTextDelta() const;
			// The position in Message().blocks of the block of the last
			// BlockStarted, TextDelta or BlockEnded.
	virtual	size_t				LastBlockIndex() const;

			// message_stop was seen.
	virtual	bool				IsComplete() const;
	virtual	bool				IsFailed() const;
			// Why it failed: "<type>: <message>" of an error event, such
			// as "overloaded_error: Overloaded", or what was malformed.
	virtual	const std::string&	Error() const;

			// The message so far: role "assistant", the blocks in the
			// order of their indices, and stopReason and stopCategory from
			// message_delta.
	virtual	const ChatMessage&	Message() const;
			// The stop_details object of message_delta (only a refusal
			// has one), else null.
			const JsonValue&	StopDetails() const;
			// The model and the message id of message_start; empty before
			// it.
			const std::string&	Model() const;
			const std::string&	MessageId() const;
			// From message_start, updated by the counts message_delta
			// gives.
			ChatUsage			Usage() const;

private:
			bool				_Fail(const std::string& error);
			void				_ReadUsage(const JsonValue& usage);
			bool				_FindBlock(const JsonValue& data,
									const std::string& type,
									size_t& position);
			bool				_HandleBlockStart(const JsonValue& data);
			bool				_HandleBlockDelta(const JsonValue& data);
			bool				_HandleBlockStop(const JsonValue& data);
			void				_FinishBlock(size_t position);

			ChatMessage			fMessage;
			std::map<int64_t, size_t> fPositions;
				// The position in fMessage.blocks of each event index.
			std::vector<bool>	fOpen;
				// Per block: content_block_stop has not come yet.
			JsonValue			fStopDetails;
			std::string			fModel;
			std::string			fMessageId;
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


#endif // CHAT_PROTOCOL_H
