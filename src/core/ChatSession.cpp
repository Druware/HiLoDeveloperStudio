/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSession.h"

#include <algorithm>
#include <set>

#include "ChatCompletions.h"


namespace HiLo {


// The error results of tool calls that are not run, which Claude reads.
static const char* const kCutOffReason = "The reply was cut off before the "
	"tool call was complete; the tool was not run.";
static const char* const kDeclinedReason = "The reply was declined before "
	"the tool call could be run; the tool was not run.";
static const char* const kNotAskedReason = "The reply ended without asking "
	"for the tool to be run; the tool was not run.";
static const char* const kInterruptedReason = "The user sent a new message "
	"instead; the tool was not run.";

// The request for a summary, and what goes before the summary in later
// requests.
static const char* const kCompactionInstruction = "[HiLo] This "
	"conversation has grown long and is being compacted: the messages so "
	"far will be replaced by the summary you write now, and the "
	"conversation goes on from it. Do not call any tools. Write a summary "
	"that lets you continue the work without the earlier messages: the "
	"user's requests and goals, the decisions made and why, the files read "
	"or changed and what matters about them (paths, names, line numbers "
	"where useful), the changes proposed and whether they were applied, "
	"build and test results, open problems and the next steps. Keep what "
	"an earlier summary says that still matters. Write only the summary.";
static const char* const kSummaryIntroduction = "[HiLo] The earlier part of "
	"this conversation was compacted to save context. This is the summary "
	"you wrote of it:\n\n";


static std::string
Replaced(const std::string& text, const std::string& placeholder,
	const std::string& value)
{
	std::string result;
	size_t start = 0;
	for (size_t at = text.find(placeholder); at != std::string::npos;
			at = text.find(placeholder, start)) {
		result += text.substr(start, at - start) + value;
		start = at + placeholder.size();
	}
	return result + text.substr(start);
}


// Appends text without its trailing line ends as a paragraph, followed by
// a blank line; nothing when that leaves it empty.
static void
AppendParagraph(std::string& markdown, const std::string& text)
{
	size_t end = text.find_last_not_of("\r\n");
	if (end == std::string::npos)
		return;
	markdown += text.substr(0, end + 1) + "\n\n";
}


// Appends text as an italic paragraph on one line. Line ends become spaces
// and the spaces at either end are dropped, as they would keep the
// emphasis from closing.
static void
AppendItalic(std::string& markdown, const std::string& text)
{
	std::string line = text;
	for (char& c : line) {
		if (c == '\n' || c == '\r' || c == '\t')
			c = ' ';
	}
	size_t first = line.find_first_not_of(' ');
	if (first == std::string::npos)
		return;
	size_t last = line.find_last_not_of(' ');
	markdown += "_" + line.substr(first, last - first + 1) + "_\n\n";
}


// The declined line of a refusal with the given category, which may be
// empty.
static std::string
DeclinedLine(const ChatTranscriptLabels& labels, const std::string& category)
{
	if (category.empty())
		return labels.declinedNoCategory;
	return Replaced(labels.declined, "%category%", category);
}


// Appends the assistant's heading unless the last section is the
// assistant's already, so that one heading covers the replies of a turn
// that calls tools; the last section is the assistant's afterwards.
static void
AppendAssistantHeading(std::string& markdown, bool& assistantSection,
	const ChatTranscriptLabels& labels)
{
	if (!assistantSection)
		AppendParagraph(markdown, "### " + labels.assistant);
	assistantSection = true;
}


int64_t
ChatCompactionLimit(int64_t contextTokens, int64_t maxReplyTokens)
{
	if (contextTokens <= 0)
		return kCompactionTokens;
	int64_t room = contextTokens - std::max(maxReplyTokens, (int64_t)0);
	room = std::max(room, contextTokens / 2);
	return std::min(room / 4 * 3, kCompactionTokens);
}


ChatSession::ChatSession()
	:
	fModel(kDefaultChatModel),
	fTools(JsonValue::Array()),
	fNeedsRequest(false),
	fContextTokens(0),
	fCompactionLimit(kCompactionTokens),
	fCompactedCount(0)
{
}


void
ChatSession::SetModel(const std::string& model)
{
	fModel = model;
}


const std::string&
ChatSession::Model() const
{
	return fModel;
}


void
ChatSession::SetEndpoint(const std::string& id)
{
	fEndpoint = id;
}


const std::string&
ChatSession::Endpoint() const
{
	return fEndpoint;
}


void
ChatSession::SetSystemPrompt(const std::string& prompt)
{
	fSystemPrompt = prompt;
}


void
ChatSession::SetTools(const JsonValue& tools)
{
	fTools = tools;
}


const std::vector<ChatMessage>&
ChatSession::Messages() const
{
	return fMessages;
}


void
ChatSession::AddUserMessage(const std::string& text,
	const std::string& context)
{
	if (HasPendingToolCalls())
		CancelPendingToolCalls(kInterruptedReason);

	if (fMessages.empty() || fMessages.back().role != "user") {
		ChatMessage message;
		message.role = "user";
		fMessages.push_back(message);
	}
	std::vector<ChatContentBlock>& blocks = fMessages.back().blocks;

	if (!context.empty() && context != fLastContext) {
		ChatContentBlock note;
		note.type = "text";
		note.text = context;
		note.context = true;
		blocks.push_back(note);
		fLastContext = context;
	}

	ChatContentBlock block;
	block.type = "text";
	block.text = text;
	blocks.push_back(block);
	fNeedsRequest = true;
}


std::string
ChatSession::BuildRequest() const
{
	ChatRequestOptions options;
	options.model = fModel;
	options.systemPrompt = fSystemPrompt;
	options.fallbacks = ChatModelSupportsFallbacks(fModel);
	return BuildMessagesRequest(options, fTools, _WireMessages());
}


std::string
ChatSession::BuildCompletionsRequest(const ChatEndpoint& endpoint) const
{
	return BuildChatCompletionsRequest(endpoint, fModel, fSystemPrompt,
		fTools, _WireMessages());
}


void
ChatSession::SetUsage(const ChatUsage& usage, bool completions)
{
	fContextTokens = usage.inputTokens + usage.outputTokens;
	if (!completions) {
		fContextTokens += usage.cacheReadInputTokens
			+ usage.cacheCreationInputTokens;
	}
}


int64_t
ChatSession::ContextTokens() const
{
	if (fContextTokens > 0)
		return fContextTokens;
	return (int64_t)(BuildRequest().size() / 4);
}


bool
ChatSession::CanCompact() const
{
	return !fNeedsRequest && !HasPendingToolCalls()
		&& fMessages.size() > fCompactedCount
		&& fMessages.back().role == "assistant";
}


void
ChatSession::SetCompactionLimit(int64_t tokens)
{
	fCompactionLimit = tokens > 0 ? tokens : kCompactionTokens;
}


int64_t
ChatSession::CompactionLimit() const
{
	return fCompactionLimit;
}


bool
ChatSession::ShouldCompact() const
{
	return CanCompact() && ContextTokens() >= fCompactionLimit;
}


std::string
ChatSession::BuildCompactionRequest() const
{
	ChatRequestOptions options;
	options.model = fModel;
	options.systemPrompt = fSystemPrompt;
	options.fallbacks = ChatModelSupportsFallbacks(fModel);
	return BuildMessagesRequest(options, fTools, _CompactionMessages());
}


std::string
ChatSession::BuildCompactionCompletionsRequest(
	const ChatEndpoint& endpoint) const
{
	return BuildChatCompletionsRequest(endpoint, fModel, fSystemPrompt,
		fTools, _CompactionMessages());
}


bool
ChatSession::Compact(const ChatMessage& reply, std::string& error)
{
	if (!CanCompact()) {
		error = "the conversation cannot be compacted now";
		return false;
	}
	if (reply.stopReason == "max_tokens") {
		error = "the summary was cut off at the token limit";
		return false;
	}
	if (reply.stopReason == "refusal") {
		error = "the summary was declined";
		return false;
	}

	std::string summary;
	for (const ChatContentBlock& block : reply.blocks) {
		if (block.type != "text")
			continue;
		if (!summary.empty())
			summary += "\n\n";
		summary += block.text;
	}
	size_t first = summary.find_first_not_of(" \t\r\n");
	if (first == std::string::npos) {
		error = "the reply held no summary";
		return false;
	}
	size_t last = summary.find_last_not_of(" \t\r\n");

	fSummary = summary.substr(first, last - first + 1);
	fCompactedCount = fMessages.size();
	fContextTokens = 0;
	fLastContext.clear();
	return true;
}


size_t
ChatSession::CompactedCount() const
{
	return fCompactedCount;
}


const std::string&
ChatSession::Summary() const
{
	return fSummary;
}


void
ChatSession::AddAssistantMessage(const ChatMessage& message)
{
	fNeedsRequest = false;
	if (message.blocks.empty()) {
		if (message.stopReason == "refusal")
			_AddNote(NoteKind::Declined, message.stopCategory);
		else if (message.stopReason == "max_tokens")
			_AddNote(NoteKind::CutOff, std::string());
		return;
	}

	std::set<std::string> usedIds;
	for (const ChatMessage& earlier : fMessages) {
		for (const ChatContentBlock& block : earlier.blocks) {
			if (block.type == "tool_use")
				usedIds.insert(block.id);
		}
	}

	fMessages.push_back(message);
	fMessages.back().role = "assistant";
	int number = 1;
	for (ChatContentBlock& block : fMessages.back().blocks) {
		if (block.type != "tool_use")
			continue;
		while (block.id.empty() || usedIds.count(block.id) != 0)
			block.id = "toolu_hc_" + std::to_string(number++);
		usedIds.insert(block.id);
	}

	fPendingCalls.clear();
	for (const ChatContentBlock& block : fMessages.back().blocks) {
		if (block.type != "tool_use")
			continue;
		PendingCall pending;
		pending.call.id = block.id;
		pending.call.name = block.name;
		pending.call.input = block.input;
		pending.call.inputInvalid = block.inputInvalid;
		pending.call.inputJson = block.inputJson;
		fPendingCalls.push_back(pending);
	}
	if (fPendingCalls.empty() || message.stopReason == "tool_use")
		return;

	if (message.stopReason == "max_tokens")
		_AnswerPendingCalls(kCutOffReason);
	else if (message.stopReason == "refusal")
		_AnswerPendingCalls(kDeclinedReason);
	else
		_AnswerPendingCalls(kNotAskedReason);
}


void
ChatSession::AddFailure(const std::string& error)
{
	_AddNote(NoteKind::Failure, error);
	fNeedsRequest = false;
}


void
ChatSession::AddNote(const std::string& text)
{
	_AddNote(NoteKind::Plain, text);
}


std::vector<ChatToolCall>
ChatSession::PendingToolCalls() const
{
	std::vector<ChatToolCall> calls;
	for (const PendingCall& pending : fPendingCalls) {
		if (!pending.answered)
			calls.push_back(pending.call);
	}
	return calls;
}


bool
ChatSession::HasPendingToolCalls() const
{
	for (const PendingCall& pending : fPendingCalls) {
		if (!pending.answered)
			return true;
	}
	return false;
}


void
ChatSession::AddToolResult(const std::string& id, const std::string& content,
	bool isError)
{
	bool answered = false;
	for (PendingCall& pending : fPendingCalls) {
		if (pending.call.id == id && !pending.answered) {
			pending.answered = true;
			pending.content = content;
			pending.isError = isError;
			answered = true;
			break;
		}
	}
	if (answered && !HasPendingToolCalls()) {
		_AnswerPendingCalls(std::string());
		fNeedsRequest = true;
	}
}


void
ChatSession::CancelPendingToolCalls(const std::string& reason)
{
	if (!HasPendingToolCalls())
		return;
	_AnswerPendingCalls(reason);
	fNeedsRequest = false;
}


bool
ChatSession::NeedsRequest() const
{
	return fNeedsRequest;
}


void
ChatSession::SetToolNote(const std::string& id, const std::string& note)
{
	fToolNotes[id] = note;
}


void
ChatSession::Clear()
{
	fMessages.clear();
	fPendingCalls.clear();
	fToolNotes.clear();
	fNotes.clear();
	fLastContext.clear();
	fNeedsRequest = false;
	fContextTokens = 0;
	fCompactedCount = 0;
	fSummary.clear();
}


static const char*
NoteKindName(int kind)
{
	static const char* const kNames[] = { "failure", "plain", "declined",
		"cut-off" };
	return kind >= 0 && kind < 4 ? kNames[kind] : "plain";
}


// A block as ChatContentBlock::ToJson() writes it, with "context" for a
// text the IDE added.
static bool
BlockFromJson(const JsonValue& json, ChatContentBlock& block)
{
	if (!json.IsObject() || json.StringAt("type").empty())
		return false;

	block = ChatContentBlock();
	block.type = json.StringAt("type");
	if (block.type == "text") {
		block.text = json.StringAt("text");
		block.context = json.BoolAt("context", false);
	} else if (block.type == "thinking") {
		block.text = json.StringAt("thinking");
		block.signature = json.StringAt("signature");
	} else if (block.type == "tool_use") {
		block.id = json.StringAt("id");
		block.name = json.StringAt("name");
		const JsonValue* input = json.Find("input");
		block.input = input != nullptr && input->IsObject()
			? *input : JsonValue::Object();
		block.inputJson = block.input.Serialize();
	} else if (block.type == "tool_result") {
		block.toolUseId = json.StringAt("tool_use_id");
		block.content = json.StringAt("content");
		block.isError = json.BoolAt("is_error", false);
	} else
		block.raw = json;
	return true;
}


JsonValue
ChatSession::ToJson() const
{
	JsonValue messages = JsonValue::Array();
	for (const ChatMessage& message : fMessages) {
		JsonValue content = JsonValue::Array();
		for (const ChatContentBlock& block : message.blocks) {
			JsonValue value = block.ToJson();
			if (block.context)
				value.Set("context", JsonValue::Bool(true));
			content.Append(value);
		}
		JsonValue value = JsonValue::Object();
		value.Set("role", JsonValue::String(message.role));
		value.Set("content", content);
		if (!message.stopReason.empty())
			value.Set("stop_reason", JsonValue::String(message.stopReason));
		if (!message.stopCategory.empty()) {
			value.Set("stop_category",
				JsonValue::String(message.stopCategory));
		}
		messages.Append(value);
	}

	JsonValue notes = JsonValue::Array();
	for (const TranscriptNote& note : fNotes) {
		JsonValue value = JsonValue::Object();
		value.Set("messages", JsonValue::Number((double)note.messageCount));
		value.Set("blocks", JsonValue::Number((double)note.blockCount));
		value.Set("kind", JsonValue::String(NoteKindName((int)note.kind)));
		value.Set("text", JsonValue::String(note.text));
		notes.Append(value);
	}

	JsonValue toolNotes = JsonValue::Object();
	for (const auto& entry : fToolNotes)
		toolNotes.Set(entry.first, JsonValue::String(entry.second));

	JsonValue json = JsonValue::Object();
	json.Set("version", JsonValue::Number(1));
	json.Set("model", JsonValue::String(fModel));
	if (!fEndpoint.empty())
		json.Set("endpoint", JsonValue::String(fEndpoint));
	json.Set("last_context", JsonValue::String(fLastContext));
	if (fCompactedCount > 0) {
		json.Set("compacted", JsonValue::Number((double)fCompactedCount));
		json.Set("summary", JsonValue::String(fSummary));
	}
	json.Set("messages", messages);
	json.Set("notes", notes);
	json.Set("tool_notes", toolNotes);
	return json;
}


bool
ChatSession::FromJson(const JsonValue& json, std::string& error)
{
	const JsonValue* messageValues = json.Find("messages");
	if (!json.IsObject() || json.NumberAt("version") != 1
		|| messageValues == nullptr || !messageValues->IsArray()) {
		error = "not a saved conversation of this version";
		return false;
	}

	std::vector<ChatMessage> messages;
	for (size_t i = 0; i < messageValues->Size(); i++) {
		const JsonValue& value = messageValues->At(i);
		const JsonValue* content = value.Find("content");
		ChatMessage message;
		message.role = value.StringAt("role");
		if ((message.role != "user" && message.role != "assistant")
			|| content == nullptr || !content->IsArray()) {
			error = "message " + std::to_string(i + 1) + " is malformed";
			return false;
		}
		for (size_t j = 0; j < content->Size(); j++) {
			ChatContentBlock block;
			if (!BlockFromJson(content->At(j), block)) {
				error = "block " + std::to_string(j + 1) + " of message "
					+ std::to_string(i + 1) + " is malformed";
				return false;
			}
			message.blocks.push_back(block);
		}
		message.stopReason = value.StringAt("stop_reason");
		message.stopCategory = value.StringAt("stop_category");
		messages.push_back(message);
	}

	std::vector<TranscriptNote> notes;
	if (const JsonValue* noteValues = json.Find("notes")) {
		for (size_t i = 0; i < noteValues->Size(); i++) {
			const JsonValue& value = noteValues->At(i);
			TranscriptNote note;
			note.messageCount = (size_t)value.NumberAt("messages");
			note.blockCount = (size_t)value.NumberAt("blocks");
			note.kind = NoteKind::Plain;
			for (int kind = 0; kind < 4; kind++) {
				if (value.StringAt("kind") == NoteKindName(kind))
					note.kind = (NoteKind)kind;
			}
			note.text = value.StringAt("text");
			notes.push_back(note);
		}
	}

	const double compacted = json.NumberAt("compacted");
	if (compacted < 0 || compacted > (double)messages.size()
		|| (compacted > 0 && json.StringAt("summary").empty())) {
		error = "the compaction does not fit the messages";
		return false;
	}

	std::map<std::string, std::string> toolNotes;
	if (const JsonValue* noteValues = json.Find("tool_notes")) {
		for (const JsonMember& member : noteValues->Members())
			toolNotes[member.key] = member.value.AsString();
	}

	Clear();
	if (!json.StringAt("model").empty())
		fModel = json.StringAt("model");
	fEndpoint = json.StringAt("endpoint");
	fMessages = messages;
	fNotes = notes;
	fToolNotes = toolNotes;
	fLastContext = json.StringAt("last_context");
	fCompactedCount = (size_t)compacted;
	if (fCompactedCount > 0)
		fSummary = json.StringAt("summary");
	return true;
}


std::string
ChatSession::Title(size_t maxLength) const
{
	for (const ChatMessage& message : fMessages) {
		if (message.role != "user")
			continue;
		for (const ChatContentBlock& block : message.blocks) {
			if (block.type != "text" || block.context)
				continue;
			std::string title;
			bool space = false;
			for (char c : block.text) {
				if (c == '\n' || c == '\r' || c == '\t' || c == ' ') {
					space = !title.empty();
					continue;
				}
				if (space)
					title += ' ';
				space = false;
				title += c;
			}
			if (title.empty())
				continue;
			if (title.size() > maxLength) {
				size_t cut = maxLength;
				while (cut > 0 && ((unsigned char)title[cut] & 0xc0) == 0x80)
					cut--;
				// Words are separated by single spaces.
				if (cut > 0 && title[cut - 1] == ' ')
					cut--;
				title = title.substr(0, cut) + "\xE2\x80\xA6";
			}
			return title;
		}
	}
	return std::string();
}


std::string
ChatSession::TranscriptMarkdown(const std::string& streamingText,
	const ChatTranscriptLabels& labels) const
{
	std::string markdown;
	// Whether the last section is the assistant's: a user text ends it,
	// tool results, which show nothing, do not.
	bool assistantSection = false;
	_AppendNotes(markdown, 0, 0, assistantSection, labels);
	for (size_t i = 0; i < fMessages.size(); i++)
		_AppendMessage(markdown, i, assistantSection, labels);
	if (!streamingText.empty()) {
		AppendAssistantHeading(markdown, assistantSection, labels);
		AppendParagraph(markdown, streamingText);
	}
	return markdown;
}


void
ChatSession::_AddNote(NoteKind kind, const std::string& text)
{
	size_t blockCount = fMessages.empty() ? 0 : fMessages.back().blocks.size();
	fNotes.push_back({ fMessages.size(), blockCount, kind, text });
}


// The messages a request sends: those after the compacted ones, with the
// summary as a context block at the start of the first one, or as a user
// message of its own before an assistant message.
std::vector<ChatMessage>
ChatSession::_WireMessages() const
{
	std::vector<ChatMessage> messages(fMessages.begin() + fCompactedCount,
		fMessages.end());
	if (fSummary.empty())
		return messages;

	ChatContentBlock summary;
	summary.type = "text";
	summary.text = kSummaryIntroduction + fSummary;
	summary.context = true;
	if (!messages.empty() && messages.front().role == "user") {
		messages.front().blocks.insert(messages.front().blocks.begin(),
			summary);
	} else {
		ChatMessage message;
		message.role = "user";
		message.blocks.push_back(summary);
		messages.insert(messages.begin(), message);
	}
	return messages;
}


// The messages of the compaction request: the next request's and a user
// message that asks for the summary.
std::vector<ChatMessage>
ChatSession::_CompactionMessages() const
{
	std::vector<ChatMessage> messages = _WireMessages();
	ChatContentBlock instruction;
	instruction.type = "text";
	instruction.text = kCompactionInstruction;
	instruction.context = true;
	ChatMessage message;
	message.role = "user";
	message.blocks.push_back(instruction);
	messages.push_back(message);
	return messages;
}


// Gives every call that has no result yet an error result with reason,
// then adds all results as one user message, in tool_use order.
void
ChatSession::_AnswerPendingCalls(const std::string& reason)
{
	ChatMessage results;
	results.role = "user";
	for (PendingCall& pending : fPendingCalls) {
		if (!pending.answered) {
			pending.answered = true;
			pending.content = reason;
			pending.isError = true;
		}
		ChatContentBlock block;
		block.type = "tool_result";
		block.toolUseId = pending.call.id;
		block.content = pending.content;
		block.isError = pending.isError;
		results.blocks.push_back(block);
	}
	fPendingCalls.clear();
	fMessages.push_back(results);
}


// Appends the message at index and the notes made while it was the last
// one; assistantSection is whether the last section is the assistant's,
// before and after.
void
ChatSession::_AppendMessage(std::string& markdown, size_t index,
	bool& assistantSection, const ChatTranscriptLabels& labels) const
{
	const ChatMessage& message = fMessages[index];
	if (message.role == "user") {
		// The heading comes with the first text, and every text ends the
		// assistant's section; tool results show nothing.
		bool headed = false;
		for (size_t i = 0; i < message.blocks.size(); i++) {
			std::string text;
			if (message.blocks[i].type == "text"
				&& !message.blocks[i].context) {
				AppendParagraph(text, message.blocks[i].text);
			}
			if (!text.empty()) {
				if (!headed) {
					AppendParagraph(markdown, "### " + labels.user);
					headed = true;
				}
				assistantSection = false;
			}
			markdown += text;
			_AppendNotes(markdown, index + 1, i + 1, assistantSection,
				labels);
		}
		return;
	}

	AppendAssistantHeading(markdown, assistantSection, labels);
	for (const ChatContentBlock& block : message.blocks) {
		if (block.type == "text")
			AppendParagraph(markdown, block.text);
		else if (block.type == "tool_use") {
			auto note = fToolNotes.find(block.id);
			if (note != fToolNotes.end() && !note->second.empty())
				AppendItalic(markdown, note->second);
			else {
				AppendItalic(markdown, Replaced(labels.calling, "%tool%",
					block.name));
			}
		}
	}
	if (message.stopReason == "refusal")
		AppendItalic(markdown, DeclinedLine(labels, message.stopCategory));
	else if (message.stopReason == "max_tokens")
		AppendItalic(markdown, labels.cutOff);
	_AppendNotes(markdown, index + 1, message.blocks.size(), assistantSection,
		labels);
}


void
ChatSession::_AppendNotes(std::string& markdown, size_t messageCount,
	size_t blockCount, bool& assistantSection,
	const ChatTranscriptLabels& labels) const
{
	for (const TranscriptNote& note : fNotes) {
		if (note.messageCount != messageCount
			|| note.blockCount != blockCount)
			continue;
		if (note.kind == NoteKind::Failure) {
			AppendItalic(markdown, Replaced(labels.failed, "%error%",
				note.text));
			continue;
		}
		if (note.kind == NoteKind::Plain) {
			AppendItalic(markdown, note.text);
			continue;
		}
		AppendAssistantHeading(markdown, assistantSection, labels);
		if (note.kind == NoteKind::Declined)
			AppendItalic(markdown, DeclinedLine(labels, note.text));
		else
			AppendItalic(markdown, labels.cutOff);
	}
}


} // namespace HiLo
