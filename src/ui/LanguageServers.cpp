/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LanguageServers.h"

#include <Message.h>

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "CompilationDatabase.h"
#include "DocumentView.h"
#include "LspSemanticTokens.h"
#include "Messages.h"
#include "SourceTextView.h"


// A window that reads no message for this long loses one from a server's
// thread rather than keep that thread, which its own shutdown may wait for.
static const bigtime_t kSendTimeout = 500000;


static void
Post(const BMessenger& window, BMessage* message)
{
	window.SendMessage(message, (BHandler*)NULL, kSendTimeout);
}


static HiLo::LanguageServerPool::Handlers
WindowHandlers(const BMessenger& window)
{
	HiLo::LanguageServerPool::Handlers handlers;
	handlers.diagnostics = [window](const std::string& server,
		const HiLo::LspPublishedDiagnostics& published) {
		if (published.path.empty())
			return;
		BMessage message(kMsgLanguageServerDiagnostics);
		message.AddString("server", server.c_str());
		message.AddString("path", published.path.c_str());
		message.AddInt64("version",
			published.hasVersion ? published.version : -1);
		for (const HiLo::LspDiagnostic& diagnostic : published.diagnostics) {
			message.AddInt32("line", diagnostic.range.start.line);
			message.AddInt32("character", diagnostic.range.start.character);
			message.AddInt32("severity", (int32)diagnostic.severity);
			message.AddString("message", diagnostic.message.c_str());
		}
		Post(window, &message);
	};
	handlers.state = [window](const std::string& server,
		HiLo::LspSession::State state, const std::string& reason) {
		BMessage message(kMsgLanguageServerState);
		message.AddString("server", server.c_str());
		message.AddInt32("state", (int32)state);
		message.AddString("reason", reason.c_str());
		Post(window, &message);
	};
	return handlers;
}


// The parsed answer of a hover, definition or completion request.
static void
AddAnswer(BMessage& answer, const HiLo::JsonValue& result)
{
	switch (answer.what) {
		case kMsgLanguageServerHover:
			answer.AddString("markdown", HiLo::ParseLspHover(result).c_str());
			break;

		case kMsgLanguageServerDefinition:
			for (const HiLo::LspLocation& location
					: HiLo::ParseLspLocations(result)) {
				answer.AddString("file", location.path.c_str());
				answer.AddInt32("line", location.range.start.line);
				answer.AddInt32("character", location.range.start.character);
			}
			break;

		case kMsgLanguageServerCompletion:
			for (const HiLo::LspCompletionItem& item
					: HiLo::ParseLspCompletion(result)) {
				answer.AddString("label", item.label.c_str());
				answer.AddString("detail", item.detail.c_str());
				answer.AddString("text", item.text.c_str());
				answer.AddBool("has_range", item.hasRange);
				answer.AddInt32("start_line", item.range.start.line);
				answer.AddInt32("start_character",
					item.range.start.character);
				answer.AddInt32("end_line", item.range.end.line);
				answer.AddInt32("end_character", item.range.end.character);
			}
			break;
	}
}


LanguageServers::LanguageServers(const BMessenger& window,
	const char* clientVersion)
	:
	fWindow(window),
	fPool(WindowHandlers(window), clientVersion)
{
}


LanguageServers::~LanguageServers()
{
}


bool
LanguageServers::SetProject(const HiLo::Project* project,
	const std::string& configurationName, std::string& error)
{
	error.clear();
	const std::string root = project != NULL ? project->directory
		: std::string();
	const bool changed = fPool.SetRoot(root);
	if (changed)
		fSent.clear();

	// Not written into a project for a clangd that is not there.
	std::string executable;
	if (project != NULL && !root.empty()
		&& fPool.FindServer("cpp", executable) != nullptr
		&& !executable.empty()) {
		HiLo::WriteCompilationDatabase(*project, configurationName, error);
	}
	return changed;
}


bool
LanguageServers::SetCommands(
	const std::map<std::string, std::string>& commands)
{
	if (!fPool.SetServerCommands(commands))
		return false;
	fSent.clear();
	return true;
}


void
LanguageServers::DocumentLoaded(DocumentView* document, std::string& message)
{
	message.clear();
	std::string path;
	std::string text;
	if (!_Sendable(document, path, text)) {
		if (!path.empty())
			DocumentClosed(path.c_str());
		return;
	}
	if (fPool.Open(path, text, message)) {
		fSent[path] = text;
		_RequestTokens(path);
	}
}


void
LanguageServers::DocumentEdited(DocumentView* document, std::string& message)
{
	message.clear();
	std::string path;
	std::string text;
	if (!_Sendable(document, path, text)) {
		if (!path.empty())
			DocumentClosed(path.c_str());
		return;
	}
	if (fPool.Change(path, text, message)) {
		fSent[path] = text;
		_RequestTokens(path);
	}
}


void
LanguageServers::DocumentSaved(DocumentView* document)
{
	std::string path;
	std::string text;
	if (_Sendable(document, path, text) && fSent.count(path) > 0)
		fPool.Save(path, text);
}


void
LanguageServers::DocumentClosed(const char* path)
{
	fPool.Close(path);
	fSent.erase(path);
}


void
LanguageServers::ServerReady(const char* server)
{
	const HiLo::LspSession* session = fPool.SessionNamed(server);
	if (session == NULL)
		return;
	for (const std::pair<const std::string, std::string>& entry : fSent) {
		if (fPool.SessionFor(entry.first) == session)
			_RequestTokens(entry.first);
	}
}


bool
LanguageServers::Ask(DocumentView* document, int32 offset, uint32 what,
	std::string& message)
{
	message.clear();
	std::string path;
	std::string text;
	if (!_Sendable(document, path, text))
		return false;
	// The offset is into the text as it is now: the server must have it.
	std::map<std::string, std::string>::const_iterator sent = fSent.find(path);
	if (sent == fSent.end() || sent->second != text) {
		DocumentEdited(document, message);
		sent = fSent.find(path);
		if (sent == fSent.end() || sent->second != text)
			return false;
	}

	HiLo::LspSession* session = fPool.SessionFor(path);
	if (session == NULL)
		return false;
	const HiLo::LspServerCapabilities capabilities = session->Capabilities();
	const char* method = NULL;
	if (what == kMsgLanguageServerHover && capabilities.hover)
		method = "textDocument/hover";
	else if (what == kMsgLanguageServerDefinition && capabilities.definition)
		method = "textDocument/definition";
	else if (what == kMsgLanguageServerCompletion && capabilities.completion)
		method = "textDocument/completion";
	if (method == NULL)
		return false;

	const BMessenger window = fWindow;
	const int64 version = fPool.Version(path);
	const HiLo::LspPositionEncoding encoding = capabilities.positionEncoding;
	return session->SendRequest(method, HiLo::LspTextDocumentPositionParams(
			path, HiLo::LspPositionFromOffset(text, offset, encoding)),
		[window, what, path, version, offset, encoding](
			const HiLo::JsonValue& result, const HiLo::LspError*) {
			BMessage answer(what);
			answer.AddString("path", path.c_str());
			answer.AddInt64("version", version);
			answer.AddInt32("offset", offset);
			answer.AddInt32("encoding", (int32)encoding);
			AddAnswer(answer, result);
			Post(window, &answer);
		}) >= 0;
}


bool
LanguageServers::ReadCompletions(const BMessage* message,
	DocumentView* document, std::vector<Completion>& completions) const
{
	completions.clear();
	const std::string* text = _CurrentText(message, document);
	if (text == NULL)
		return false;
	int32 start;
	int32 end;
	document->TextView()->GetSelection(&start, &end);
	const int32 offset = message->GetInt32("offset", -1);
	if (start != end || start != offset)
		return false;

	int32 wordStart = offset;
	while (wordStart > 0 && (isalnum((unsigned char)(*text)[wordStart - 1])
			|| (*text)[wordStart - 1] == '_')) {
		wordStart--;
	}
	const HiLo::LspPositionEncoding encoding = (HiLo::LspPositionEncoding)
		message->GetInt32("encoding",
			(int32)HiLo::LspPositionEncoding::Utf16);

	const char* label;
	for (int32 i = 0; message->FindString("label", i, &label) == B_OK; i++) {
		Completion completion;
		completion.label = label;
		completion.label.Trim();
		const char* detail = message->GetString("detail", i, "");
		if (detail[0] != '\0')
			completion.label << "  \xE2\x80\x94  " << detail;
		completion.text = message->GetString("text", i, "");
		completion.start = wordStart;
		completion.end = offset;
		if (message->GetBool("has_range", i, false)) {
			const HiLo::LspPosition from = {
				message->GetInt32("start_line", i, 0),
				message->GetInt32("start_character", i, 0) };
			const HiLo::LspPosition to = {
				message->GetInt32("end_line", i, 0),
				message->GetInt32("end_character", i, 0) };
			completion.start = HiLo::LspOffsetFromPosition(*text, from,
				encoding);
			completion.end = HiLo::LspOffsetFromPosition(*text, to, encoding);
		}
		completions.push_back(completion);
	}
	return true;
}


bool
LanguageServers::ReadDiagnostics(const BMessage* message, BString& path,
	std::vector<HiLo::Diagnostic>& diagnostics) const
{
	diagnostics.clear();
	const char* file;
	if (message->FindString("path", &file) != B_OK)
		return false;
	path = file;
	std::map<std::string, std::string>::const_iterator sent = fSent.find(file);
	if (sent == fSent.end())
		return false;
	const int64 version = message->GetInt64("version", -1);
	if (version >= 0 && version != fPool.Version(file))
		return false;

	const HiLo::LspSession* session = fPool.SessionFor(file);
	const HiLo::LspPositionEncoding encoding = session != NULL
		? session->Capabilities().positionEncoding
		: HiLo::LspPositionEncoding::Utf16;
	const std::string& text = sent->second;
	std::vector<size_t> lineStarts(1, 0);
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] == '\n')
			lineStarts.push_back(i + 1);
	}

	const std::string server = message->GetString("server", "");
	int32 line;
	for (int32 i = 0; message->FindInt32("line", i, &line) == B_OK; i++) {
		HiLo::Diagnostic diagnostic;
		diagnostic.file = file;
		diagnostic.line = line + 1;
		if (line >= 0 && (size_t)line < lineStarts.size()) {
			const size_t start = lineStarts[line];
			const size_t end = (size_t)line + 1 < lineStarts.size()
				? lineStarts[line + 1] - 1 : text.size();
			diagnostic.column = HiLo::LspByteFromCharacter(
				text.substr(start, end - start),
				message->GetInt32("character", i, 0), encoding) + 1;
		}
		switch ((HiLo::LspSeverity)message->GetInt32("severity", i, 0)) {
			case HiLo::LspSeverity::Error:
				diagnostic.severity = HiLo::Severity::Error;
				break;
			case HiLo::LspSeverity::Warning:
				diagnostic.severity = HiLo::Severity::Warning;
				break;
			default:
				diagnostic.severity = HiLo::Severity::Note;
				break;
		}
		diagnostic.message = std::string(message->GetString("message", i, ""))
			+ " [" + server + "]";
		diagnostics.push_back(diagnostic);
	}
	return true;
}


bool
LanguageServers::ReadTokens(const BMessage* message, DocumentView* document,
	std::vector<HiLo::Token>& tokens) const
{
	tokens.clear();
	const void* data;
	ssize_t size;
	const std::string* text = _CurrentText(message, document);
	if (text == NULL
		|| message->FindData("data", B_RAW_TYPE, &data, &size) != B_OK) {
		return false;
	}
	const HiLo::LspSession* session
		= fPool.SessionFor(document->CurrentPath());
	if (session == NULL)
		return false;

	std::vector<uint32_t> numbers(size / sizeof(uint32_t));
	if (!numbers.empty())
		memcpy(numbers.data(), data, numbers.size() * sizeof(uint32_t));
	const HiLo::LspServerCapabilities capabilities = session->Capabilities();
	tokens = HiLo::DecodeSemanticTokens(numbers, capabilities.tokenTypes,
		*text, capabilities.positionEncoding);
	return true;
}


const std::string*
LanguageServers::_CurrentText(const BMessage* message,
	DocumentView* document) const
{
	const char* path;
	if (document == NULL || document->CurrentPath() == NULL
		|| message->FindString("path", &path) != B_OK
		|| strcmp(path, document->CurrentPath()) != 0
		|| message->GetInt64("version", -1) != fPool.Version(path)) {
		return NULL;
	}
	std::map<std::string, std::string>::const_iterator sent = fSent.find(path);
	if (sent == fSent.end())
		return NULL;

	// Typing since the text was sent: the answer no longer fits it.
	const SourceTextView* view = document->TextView();
	const std::string& text = sent->second;
	if ((size_t)view->TextLength() != text.size()
		|| memcmp(view->Text(), text.data(), text.size()) != 0) {
		return NULL;
	}
	return &text;
}


bool
LanguageServers::_Sendable(DocumentView* document, std::string& path,
	std::string& text) const
{
	path.clear();
	if (document == NULL || document->CurrentPath() == NULL)
		return false;
	path = document->CurrentPath();
	const SourceTextView* view = document->TextView();
	if (document->IsReadOnly() || view->TextLength() >= kMaxDocumentBytes)
		return false;
	text.assign(view->Text(), view->TextLength());
	return true;
}


void
LanguageServers::_RequestTokens(const std::string& path)
{
	HiLo::LspSession* session = fPool.SessionFor(path);
	if (session == NULL)
		return;

	const BMessenger window = fWindow;
	const int64 version = fPool.Version(path);
	session->RequestSemanticTokens(path,
		[window, path, version](const std::vector<uint32_t>& data,
			const std::string&, const HiLo::LspError* error) {
			if (error != nullptr)
				return;
			BMessage message(kMsgLanguageServerTokens);
			message.AddString("path", path.c_str());
			message.AddInt64("version", version);
			message.AddData("data", B_RAW_TYPE, data.data(),
				data.size() * sizeof(uint32_t));
			Post(window, &message);
		});
}
