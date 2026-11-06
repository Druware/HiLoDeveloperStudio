/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatCompletions.h"

#include <cmath>


namespace HiLo {


static const char* const kDoneMarker = "[DONE]";


static JsonValue
StringOrNull(const std::string& text, bool null)
{
	return null ? JsonValue() : JsonValue::String(text);
}


// Appends text to joined, with a blank line between texts.
static void
AppendText(std::string& joined, const std::string& text)
{
	if (text.empty())
		return;
	if (!joined.empty())
		joined += "\n\n";
	joined += text;
}


// "<type or code>: <message>" of an error object, or the error itself when
// it is a string.
static std::string
ErrorText(const JsonValue& error)
{
	if (error.IsString())
		return error.AsString();
	std::string kind = error.StringAt("type");
	if (kind.empty())
		kind = error.StringAt("code");
	std::string message = error.StringAt("message");
	if (kind.empty())
		return message.empty() ? std::string("error") : message;
	return message.empty() ? kind : kind + ": " + message;
}


// Reads a tool call's "index", a whole number from 0 to 2^31.
static bool
ReadIndex(const JsonValue& call, int64_t& index)
{
	const JsonValue* value = call.Find("index");
	if (value == nullptr || !value->IsNumber())
		return false;
	double number = value->AsNumber();
	if (number < 0 || number > 2147483648.0 || std::floor(number) != number)
		return false;
	index = (int64_t)number;
	return true;
}


static void
ReadCount(const JsonValue& object, const char* key, int64_t& value)
{
	const JsonValue* count = object.Find(key);
	if (count != nullptr && count->IsNumber())
		value = (int64_t)count->AsNumber();
}


JsonValue
ChatCompletionsTools(const JsonValue& tools)
{
	JsonValue list = JsonValue::Array();
	for (size_t i = 0; i < tools.Size(); i++) {
		const JsonValue& tool = tools.At(i);
		if (!tool.IsObject())
			continue;
		JsonValue function = JsonValue::Object();
		function.Set("name", JsonValue::String(tool.StringAt("name")));
		function.Set("description",
			JsonValue::String(tool.StringAt("description")));
		const JsonValue* schema = tool.Find("input_schema");
		function.Set("parameters", schema != nullptr && schema->IsObject()
			? *schema : JsonValue::Object());

		JsonValue entry = JsonValue::Object();
		entry.Set("type", JsonValue::String("function"));
		entry.Set("function", function);
		list.Append(entry);
	}
	return list;
}


JsonValue
ChatCompletionsMessages(const std::string& systemPrompt,
	const std::vector<ChatMessage>& messages)
{
	JsonValue list = JsonValue::Array();
	if (!systemPrompt.empty()) {
		JsonValue system = JsonValue::Object();
		system.Set("role", JsonValue::String("system"));
		system.Set("content", JsonValue::String(systemPrompt));
		list.Append(system);
	}

	for (const ChatMessage& message : messages) {
		std::string text;
		if (message.role == "user") {
			for (const ChatContentBlock& block : message.blocks) {
				if (block.type == "text")
					AppendText(text, block.text);
				if (block.type != "tool_result")
					continue;
				JsonValue result = JsonValue::Object();
				result.Set("role", JsonValue::String("tool"));
				result.Set("tool_call_id", JsonValue::String(block.toolUseId));
				result.Set("content", JsonValue::String(block.isError
					? "Error: " + block.content : block.content));
				list.Append(result);
			}
			if (!text.empty()) {
				JsonValue user = JsonValue::Object();
				user.Set("role", JsonValue::String("user"));
				user.Set("content", JsonValue::String(text));
				list.Append(user);
			}
			continue;
		}

		JsonValue calls = JsonValue::Array();
		for (const ChatContentBlock& block : message.blocks) {
			if (block.type == "text")
				AppendText(text, block.text);
			if (block.type != "tool_use")
				continue;
			JsonValue function = JsonValue::Object();
			function.Set("name", JsonValue::String(block.name));
			function.Set("arguments", JsonValue::String(block.input.IsObject()
				? block.input.Serialize() : std::string("{}")));
			JsonValue call = JsonValue::Object();
			call.Set("id", JsonValue::String(block.id));
			call.Set("type", JsonValue::String("function"));
			call.Set("function", function);
			calls.Append(call);
		}
		JsonValue assistant = JsonValue::Object();
		assistant.Set("role", JsonValue::String("assistant"));
		assistant.Set("content",
			StringOrNull(text, text.empty() && calls.Size() > 0));
		if (calls.Size() > 0)
			assistant.Set("tool_calls", calls);
		list.Append(assistant);
	}
	return list;
}


std::string
BuildChatCompletionsRequest(const ChatEndpoint& endpoint,
	const std::string& model, const std::string& systemPrompt,
	const JsonValue& tools, const std::vector<ChatMessage>& messages)
{
	JsonValue body = JsonValue::Object();
	body.Set("model", JsonValue::String(model));
	body.Set("stream", JsonValue::Bool(true));
	if (endpoint.maxTokens > 0) {
		body.Set(endpoint.maxCompletionTokens
				? "max_completion_tokens" : "max_tokens",
			JsonValue::Number(endpoint.maxTokens));
	}
	body.Set("messages", ChatCompletionsMessages(systemPrompt, messages));
	if (tools.IsArray() && tools.Size() > 0)
		body.Set("tools", ChatCompletionsTools(tools));
	return body.Serialize();
}


ChatCompletionsAssembler::ChatCompletionsAssembler()
	:
	fTextPosition(0),
	fHasText(false),
	fLastToolPosition(0),
	fHasTool(false),
	fToolCount(0),
	fLastChange(Change::None),
	fLastBlockIndex(0),
	fStarted(false),
	fComplete(false),
	fFailed(false)
{
	fMessage.role = "assistant";
}


bool
ChatCompletionsAssembler::HandleEvent(const SseEvent& event)
{
	fLastChange = Change::None;
	fLastTextDelta.clear();
	if (fFailed)
		return false;
	if (fComplete)
		return true;

	if (event.data == kDoneMarker) {
		_Complete();
		return true;
	}
	if (event.data.empty())
		return true;

	JsonValue data;
	std::string error;
	if (!ParseJson(event.data, data, error)) {
		if (event.event == "error")
			return _Fail(event.data);
		return _Fail("The data of an event is not JSON: " + error);
	}
	if (!data.IsObject())
		return _Fail("The data of an event is not a JSON object.");
	const JsonValue* errorValue = data.Find("error");
	if (errorValue != nullptr && !errorValue->IsNull())
		return _Fail(ErrorText(*errorValue));
	if (event.event == "error")
		return _Fail(ErrorText(data));

	const bool first = !fStarted;
	fStarted = true;
	if (!data.StringAt("model").empty())
		fModel = data.StringAt("model");
	const JsonValue* usage = data.Find("usage");
	if (usage != nullptr && usage->IsObject()) {
		ReadCount(*usage, "prompt_tokens", fUsage.inputTokens);
		ReadCount(*usage, "completion_tokens", fUsage.outputTokens);
		const JsonValue* details = usage->Find("prompt_tokens_details");
		if (details != nullptr)
			ReadCount(*details, "cached_tokens", fUsage.cacheReadInputTokens);
	}

	bool textAdded = false;
	bool toolStarted = false;
	const JsonValue* choices = data.Find("choices");
	const JsonValue* choice = nullptr;
	if (choices != nullptr) {
		for (size_t i = 0; i < choices->Size() && choice == nullptr; i++) {
			if (choices->At(i).NumberAt("index", 0) == 0)
				choice = &choices->At(i);
		}
	}
	if (choice != nullptr) {
		const JsonValue* delta = choice->Find("delta");
		if (delta == nullptr || !delta->IsObject())
			delta = choice->Find("message");
		if (delta != nullptr && delta->IsObject()) {
			const std::string content = delta->StringAt("content");
			if (!content.empty()) {
				if (!fHasText) {
					ChatContentBlock block;
					block.type = "text";
					fTextPosition = fMessage.blocks.size();
					fMessage.blocks.push_back(block);
					fHasText = true;
				}
				fMessage.blocks[fTextPosition].text += content;
				fLastTextDelta = content;
				textAdded = true;
			}

			const JsonValue* calls = delta->Find("tool_calls");
			for (size_t i = 0; calls != nullptr && i < calls->Size(); i++) {
				if (_HandleToolCall(calls->At(i)))
					toolStarted = true;
			}
			// The older form of a single call.
			const JsonValue* function = delta->Find("function_call");
			if (function != nullptr && function->IsObject()) {
				JsonValue call = JsonValue::Object();
				call.Set("index", JsonValue::Number(0));
				call.Set("function", *function);
				if (_HandleToolCall(call))
					toolStarted = true;
			}
		}
		const std::string reason = choice->StringAt("finish_reason");
		if (!reason.empty())
			fFinishReason = reason;
	}

	if (first)
		fLastChange = Change::Started;
	else if (toolStarted)
		fLastChange = Change::BlockStarted;
	else if (textAdded) {
		fLastBlockIndex = fTextPosition;
		fLastChange = Change::TextDelta;
	}
	return true;
}


void
ChatCompletionsAssembler::Finish()
{
	if (!fComplete && !fFailed && !fFinishReason.empty())
		_Complete();
}


ChatReplyAssembler::Change
ChatCompletionsAssembler::LastChange() const
{
	return fLastChange;
}


const std::string&
ChatCompletionsAssembler::LastTextDelta() const
{
	return fLastTextDelta;
}


size_t
ChatCompletionsAssembler::LastBlockIndex() const
{
	return fLastBlockIndex;
}


bool
ChatCompletionsAssembler::IsComplete() const
{
	return fComplete;
}


bool
ChatCompletionsAssembler::IsFailed() const
{
	return fFailed;
}


const std::string&
ChatCompletionsAssembler::Error() const
{
	return fError;
}


const ChatMessage&
ChatCompletionsAssembler::Message() const
{
	return fMessage;
}


const std::string&
ChatCompletionsAssembler::Model() const
{
	return fModel;
}


ChatUsage
ChatCompletionsAssembler::Usage() const
{
	return fUsage;
}


bool
ChatCompletionsAssembler::_Fail(const std::string& error)
{
	fFailed = true;
	fError = error;
	fLastChange = Change::Failed;
	return false;
}


// Adds a fragment of a tool call to its block; true when it started a new
// call.
bool
ChatCompletionsAssembler::_HandleToolCall(const JsonValue& call)
{
	if (!call.IsObject())
		return false;

	int64_t index = 0;
	const bool hasIndex = ReadIndex(call, index);
	const std::string id = call.StringAt("id");
	const JsonValue* function = call.Find("function");
	std::string name;
	const JsonValue* arguments = nullptr;
	if (function != nullptr && function->IsObject()) {
		name = function->StringAt("name");
		arguments = function->Find("arguments");
	}

	bool found = false;
	size_t position = 0;
	if (hasIndex) {
		auto entry = fToolPositions.find(index);
		if (entry != fToolPositions.end()) {
			position = entry->second;
			found = true;
		}
	} else if (!id.empty()) {
		for (size_t i = 0; i < fMessage.blocks.size() && !found; i++) {
			if (fMessage.blocks[i].type == "tool_use"
				&& fMessage.blocks[i].id == id) {
				position = i;
				found = true;
			}
		}
	} else if (fHasTool) {
		position = fLastToolPosition;
		found = true;
	}

	const bool started = !found;
	if (started) {
		ChatContentBlock block;
		block.type = "tool_use";
		fToolCount++;
		block.id = id.empty() ? "call_" + std::to_string(fToolCount) : id;
		block.input = JsonValue::Object();
		position = fMessage.blocks.size();
		fMessage.blocks.push_back(block);
		if (hasIndex)
			fToolPositions[index] = position;
		fLastBlockIndex = position;
	}
	fLastToolPosition = position;
	fHasTool = true;

	ChatContentBlock& block = fMessage.blocks[position];
	if (block.name.empty())
		block.name = name;
	if (arguments != nullptr) {
		if (arguments->IsString())
			block.inputJson += arguments->AsString();
		else if (arguments->IsObject())
			block.inputJson = arguments->Serialize();
	}
	return started;
}


void
ChatCompletionsAssembler::_Complete()
{
	bool hasTool = false;
	for (ChatContentBlock& block : fMessage.blocks) {
		if (block.type != "tool_use")
			continue;
		hasTool = true;
		if (block.inputJson.empty())
			block.inputJson = "{}";
		JsonValue input;
		std::string error;
		block.inputInvalid = !ParseJson(block.inputJson, input, error)
			|| !input.IsObject();
		block.input = block.inputInvalid ? JsonValue() : input;
	}

	if (fFinishReason == "tool_calls" || fFinishReason == "function_call")
		fMessage.stopReason = "tool_use";
	else if (fFinishReason == "length")
		fMessage.stopReason = "max_tokens";
	else if (fFinishReason == "content_filter")
		fMessage.stopReason = "refusal";
	else if (hasTool && (fFinishReason == "stop" || fFinishReason.empty()))
		fMessage.stopReason = "tool_use";
	else
		fMessage.stopReason = "end_turn";

	fComplete = true;
	fLastChange = Change::Completed;
}


} // namespace HiLo
