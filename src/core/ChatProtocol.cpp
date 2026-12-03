/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatProtocol.h"

#include <cmath>


namespace HiLo {


const char* const kDefaultChatModel = "claude-opus-5-5";


// The event types the assembler handles; any other one is ignored.
static const char* const kEventTypes[] = {
	"message_start",
	"content_block_start",
	"content_block_delta",
	"content_block_stop",
	"message_delta",
	"message_stop",
	"error"
};


static bool
IsHandledEventType(const std::string& type)
{
	for (const char* handled : kEventTypes) {
		if (type == handled)
			return true;
	}
	return false;
}


// Reads the member called key into value when it is a number.
static void
ReadCount(const JsonValue& object, const char* key, int64_t& value)
{
	const JsonValue* count = object.Find(key);
	if (count != nullptr && count->IsNumber())
		value = (int64_t)count->AsNumber();
}


// Reads an event's "index", which must be a whole number from 0 to 2^31.
static bool
ReadIndex(const JsonValue& data, int64_t& index)
{
	const JsonValue* value = data.Find("index");
	if (value == nullptr || !value->IsNumber())
		return false;
	double number = value->AsNumber();
	if (number < 0 || number > 2147483648.0 || std::floor(number) != number)
		return false;
	index = (int64_t)number;
	return true;
}


static JsonValue
TypedObject(const std::string& type)
{
	JsonValue object = JsonValue::Object();
	object.Set("type", JsonValue::String(type));
	return object;
}


JsonValue
ChatContentBlock::ToJson() const
{
	if (type == "text") {
		JsonValue json = TypedObject(type);
		json.Set("text", JsonValue::String(text));
		return json;
	}
	if (type == "thinking") {
		JsonValue json = TypedObject(type);
		json.Set("thinking", JsonValue::String(text));
		json.Set("signature", JsonValue::String(signature));
		return json;
	}
	if (type == "tool_use") {
		JsonValue json = TypedObject(type);
		json.Set("id", JsonValue::String(id));
		json.Set("name", JsonValue::String(name));
		json.Set("input", input.IsObject() ? input : JsonValue::Object());
		return json;
	}
	if (type == "tool_result") {
		JsonValue json = TypedObject(type);
		json.Set("tool_use_id", JsonValue::String(toolUseId));
		json.Set("content", JsonValue::String(content));
		if (isError)
			json.Set("is_error", JsonValue::Bool(true));
		return json;
	}
	if (raw.IsObject())
		return raw;
	return TypedObject(type);
}


JsonValue
ChatMessage::ToJson() const
{
	JsonValue content = JsonValue::Array();
	for (const ChatContentBlock& block : blocks)
		content.Append(block.ToJson());

	JsonValue json = JsonValue::Object();
	json.Set("role", JsonValue::String(role));
	json.Set("content", content);
	return json;
}


const std::vector<ChatModelInfo>&
ChatModels()
{
	static const std::vector<ChatModelInfo> sModels = {
		{ "claude-opus-5-5", "Claude Opus 5.5", true, 1000000 },
		{ "claude-sonnet-5-5", "Claude Sonnet 5.5", true, 1000000 },
		{ "claude-haiku-5-5", "Claude Haiku 5.5", false, 200000 },
		{ "claude-fable-5-1", "Claude Fable 5.1", true, 200000 }
	};
	return sModels;
}


int64_t
ChatModelContextTokens(const std::string& model)
{
	for (const ChatModelInfo& info : ChatModels()) {
		if (model == info.id)
			return info.contextTokens;
	}
	return 0;
}


bool
ChatModelSupportsFallbacks(const std::string& model)
{
	for (const ChatModelInfo& info : ChatModels()) {
		if (model == info.id)
			return info.fallbacks;
	}
	return false;
}


std::string
BuildMessagesRequest(const ChatRequestOptions& options,
	const JsonValue& tools, const std::vector<ChatMessage>& messages)
{
	JsonValue body = JsonValue::Object();
	body.Set("model", JsonValue::String(options.model));
	body.Set("max_tokens", JsonValue::Number(options.maxTokens));
	body.Set("stream", JsonValue::Bool(true));

	if (!options.systemPrompt.empty()) {
		JsonValue block = TypedObject("text");
		block.Set("text", JsonValue::String(options.systemPrompt));
		JsonValue system = JsonValue::Array();
		system.Append(block);
		body.Set("system", system);
	}

	if (!options.effort.empty()) {
		JsonValue config = JsonValue::Object();
		config.Set("effort", JsonValue::String(options.effort));
		body.Set("output_config", config);
	}

	if (tools.IsArray() && tools.Size() > 0) {
		JsonValue list = JsonValue::Array();
		for (size_t i = 0; i < tools.Size(); i++) {
			JsonValue tool = tools.At(i);
			if (tool.IsObject())
				tool.Set("eager_input_streaming", JsonValue::Bool(true));
			list.Append(tool);
		}
		body.Set("tools", list);
	}

	JsonValue list = JsonValue::Array();
	for (const ChatMessage& message : messages)
		list.Append(message.ToJson());
	body.Set("messages", list);

	if (options.fallbacks)
		body.Set("fallbacks", JsonValue::String("default"));
	body.Set("cache_control", TypedObject("ephemeral"));
	return body.Serialize();
}


ChatReplyAssembler::~ChatReplyAssembler()
{
}


void
ChatReplyAssembler::Finish()
{
}


ChatStreamAssembler::ChatStreamAssembler()
	:
	fLastChange(Change::None),
	fLastBlockIndex(0),
	fStarted(false),
	fComplete(false),
	fFailed(false)
{
	fMessage.role = "assistant";
}


bool
ChatStreamAssembler::HandleEvent(const SseEvent& event)
{
	fLastChange = Change::None;
	fLastTextDelta.clear();
	if (fFailed)
		return false;
	if (fComplete)
		return true;

	// An event with a name that is not handled is not even parsed, so
	// that a ping or a new event type cannot fail the stream.
	std::string type = event.event;
	if (!type.empty() && !IsHandledEventType(type))
		return true;

	JsonValue data;
	std::string error;
	std::string what = type.empty() ? "an event" : "the " + type + " event";
	if (!ParseJson(event.data, data, error))
		return _Fail("The data of " + what + " is not JSON: " + error);
	if (!data.IsObject())
		return _Fail("The data of " + what + " is not a JSON object.");
	if (type.empty()) {
		type = data.StringAt("type");
		if (!IsHandledEventType(type))
			return true;
	}

	if (type == "error") {
		const JsonValue* details = data.Find("error");
		std::string kind;
		std::string message;
		if (details != nullptr) {
			kind = details->StringAt("type");
			message = details->StringAt("message");
		}
		if (kind.empty())
			kind = "error";
		return _Fail(message.empty() ? kind : kind + ": " + message);
	}

	if (type == "message_start") {
		if (fStarted)
			return _Fail("A second message_start event.");
		fStarted = true;
		const JsonValue* message = data.Find("message");
		if (message != nullptr) {
			fMessageId = message->StringAt("id");
			fModel = message->StringAt("model");
			const JsonValue* usage = message->Find("usage");
			if (usage != nullptr)
				_ReadUsage(*usage);
		}
		fLastChange = Change::Started;
		return true;
	}
	if (!fStarted)
		return _Fail("A " + type + " event before message_start.");

	if (type == "content_block_start")
		return _HandleBlockStart(data);
	if (type == "content_block_delta")
		return _HandleBlockDelta(data);
	if (type == "content_block_stop")
		return _HandleBlockStop(data);

	if (type == "message_delta") {
		const JsonValue* delta = data.Find("delta");
		if (delta != nullptr) {
			std::string reason = delta->StringAt("stop_reason");
			if (!reason.empty())
				fMessage.stopReason = reason;
			const JsonValue* details = delta->Find("stop_details");
			if (details != nullptr && details->IsObject()) {
				fStopDetails = *details;
				fMessage.stopCategory = details->StringAt("category");
			}
		}
		const JsonValue* usage = data.Find("usage");
		if (usage != nullptr)
			_ReadUsage(*usage);
		return true;
	}

	// message_stop.
	for (size_t position = 0; position < fOpen.size(); position++) {
		if (fOpen[position])
			_FinishBlock(position);
	}
	fComplete = true;
	fLastChange = Change::Completed;
	return true;
}


ChatStreamAssembler::Change
ChatStreamAssembler::LastChange() const
{
	return fLastChange;
}


const std::string&
ChatStreamAssembler::LastTextDelta() const
{
	return fLastTextDelta;
}


size_t
ChatStreamAssembler::LastBlockIndex() const
{
	return fLastBlockIndex;
}


bool
ChatStreamAssembler::IsComplete() const
{
	return fComplete;
}


bool
ChatStreamAssembler::IsFailed() const
{
	return fFailed;
}


const std::string&
ChatStreamAssembler::Error() const
{
	return fError;
}


const ChatMessage&
ChatStreamAssembler::Message() const
{
	return fMessage;
}


const JsonValue&
ChatStreamAssembler::StopDetails() const
{
	return fStopDetails;
}


const std::string&
ChatStreamAssembler::Model() const
{
	return fModel;
}


const std::string&
ChatStreamAssembler::MessageId() const
{
	return fMessageId;
}


ChatUsage
ChatStreamAssembler::Usage() const
{
	return fUsage;
}


bool
ChatStreamAssembler::_Fail(const std::string& error)
{
	fFailed = true;
	fError = error;
	fLastChange = Change::Failed;
	return false;
}


void
ChatStreamAssembler::_ReadUsage(const JsonValue& usage)
{
	ReadCount(usage, "input_tokens", fUsage.inputTokens);
	ReadCount(usage, "output_tokens", fUsage.outputTokens);
	ReadCount(usage, "cache_read_input_tokens", fUsage.cacheReadInputTokens);
	ReadCount(usage, "cache_creation_input_tokens",
		fUsage.cacheCreationInputTokens);
}


// Finds the block of the event's "index"; fails the assembler when there
// is no such block or it has stopped.
bool
ChatStreamAssembler::_FindBlock(const JsonValue& data,
	const std::string& type, size_t& position)
{
	int64_t index;
	if (!ReadIndex(data, index))
		return _Fail("A " + type + " event without a valid index.");
	auto found = fPositions.find(index);
	if (found == fPositions.end()) {
		return _Fail("A " + type + " event for the unknown block "
			+ std::to_string(index) + ".");
	}
	position = found->second;
	if (!fOpen[position]) {
		return _Fail("A " + type + " event for the block "
			+ std::to_string(index) + " after its content_block_stop.");
	}
	return true;
}


bool
ChatStreamAssembler::_HandleBlockStart(const JsonValue& data)
{
	int64_t number;
	if (!ReadIndex(data, number))
		return _Fail("A content_block_start event without a valid index.");
	if (fPositions.count(number) != 0) {
		return _Fail("A second content_block_start event for the block "
			+ std::to_string(number) + ".");
	}
	const JsonValue* content = data.Find("content_block");
	if (content == nullptr || !content->IsObject()) {
		return _Fail("The content_block_start event for the block "
			+ std::to_string(number) + " has no content_block.");
	}

	ChatContentBlock block;
	block.type = content->StringAt("type");
	if (block.type == "text")
		block.text = content->StringAt("text");
	else if (block.type == "thinking") {
		block.text = content->StringAt("thinking");
		block.signature = content->StringAt("signature");
	} else if (block.type == "tool_use") {
		block.id = content->StringAt("id");
		block.name = content->StringAt("name");
		const JsonValue* input = content->Find("input");
		if (input != nullptr)
			block.input = *input;
	} else
		block.raw = *content;

	size_t position = fMessage.blocks.size();
	fMessage.blocks.push_back(block);
	fOpen.push_back(true);
	fPositions[number] = position;
	fLastBlockIndex = position;
	fLastChange = Change::BlockStarted;
	return true;
}


bool
ChatStreamAssembler::_HandleBlockDelta(const JsonValue& data)
{
	size_t position;
	if (!_FindBlock(data, "content_block_delta", position))
		return false;
	const JsonValue* delta = data.Find("delta");
	if (delta == nullptr || !delta->IsObject())
		return _Fail("A content_block_delta event without a delta.");

	ChatContentBlock& block = fMessage.blocks[position];
	std::string deltaType = delta->StringAt("type");
	std::string blockType;
	if (deltaType == "text_delta")
		blockType = "text";
	else if (deltaType == "thinking_delta" || deltaType == "signature_delta")
		blockType = "thinking";
	else if (deltaType == "input_json_delta")
		blockType = "tool_use";
	else
		return true;
	if (block.type != blockType) {
		return _Fail("A " + deltaType + " for a " + block.type
			+ " block.");
	}

	if (deltaType == "text_delta") {
		fLastTextDelta = delta->StringAt("text");
		block.text += fLastTextDelta;
		fLastBlockIndex = position;
		fLastChange = Change::TextDelta;
	} else if (deltaType == "thinking_delta")
		block.text += delta->StringAt("thinking");
	else if (deltaType == "signature_delta")
		block.signature += delta->StringAt("signature");
	else
		block.inputJson += delta->StringAt("partial_json");
	return true;
}


bool
ChatStreamAssembler::_HandleBlockStop(const JsonValue& data)
{
	size_t position;
	if (!_FindBlock(data, "content_block_stop", position))
		return false;
	_FinishBlock(position);
	fLastBlockIndex = position;
	fLastChange = Change::BlockEnded;
	return true;
}


void
ChatStreamAssembler::_FinishBlock(size_t position)
{
	fOpen[position] = false;
	ChatContentBlock& block = fMessage.blocks[position];
	if (block.type != "tool_use")
		return;

	if (block.inputJson.empty()) {
		block.inputJson = block.input.IsObject()
			? block.input.Serialize() : std::string("{}");
	}
	JsonValue input;
	std::string error;
	block.inputInvalid = !ParseJson(block.inputJson, input, error)
		|| !input.IsObject();
	block.input = block.inputInvalid ? JsonValue() : input;
}


} // namespace HiLo
