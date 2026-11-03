/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSession.h"


namespace HaikuCode {


// The error results of tool calls that are not run, which Claude reads.
static const char* const kCutOffReason = "The reply was cut off before the "
	"tool call was complete; the tool was not run.";
static const char* const kDeclinedReason = "The reply was declined before "
	"the tool call could be run; the tool was not run.";
static const char* const kNotAskedReason = "The reply ended without asking "
	"for the tool to be run; the tool was not run.";
static const char* const kInterruptedReason = "The user sent a new message "
	"instead; the tool was not run.";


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


ChatSession::ChatSession()
	:
	fModel(kDefaultChatModel),
	fTools(JsonValue::Array()),
	fNeedsRequest(false)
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
	return BuildMessagesRequest(options, fTools, fMessages);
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

	fMessages.push_back(message);
	fMessages.back().role = "assistant";

	fPendingCalls.clear();
	for (const ChatContentBlock& block : message.blocks) {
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


} // namespace HaikuCode
