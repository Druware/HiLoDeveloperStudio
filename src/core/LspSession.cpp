/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspSession.h"

#include <memory>
#include <unistd.h>


namespace HiLo {


static JsonValue
DocumentIdentifier(const std::string& path)
{
	JsonValue document = JsonValue::Object();
	document.Set("uri", JsonValue::String(LspFileUri(path)));
	return document;
}


static JsonValue
DocumentParams(const JsonValue& document)
{
	JsonValue params = JsonValue::Object();
	params.Set("textDocument", document);
	return params;
}


LspSession::LspSession()
	:
	fState(State::Stopped)
{
	fClient.SetNotificationHandler(
		[this](const std::string& method, const JsonValue& params) {
			_Notified(method, params);
		});
	fClient.SetRequestHandler(
		[this](const std::string& method, const JsonValue& params,
				JsonValue& result, LspError& error) {
			return _Requested(method, params, result, error);
		});
	fClient.SetLogHandler([this](const std::string& line) {
		_Log(line);
	});
	fClient.SetExitHandler([this](int status) {
		_Exited(status);
	});
}


LspSession::~LspSession()
{
	Shutdown();
}


void
LspSession::SetDiagnosticsHandler(const DiagnosticsHandler& handler)
{
	fDiagnosticsHandler = handler;
}


void
LspSession::SetStateHandler(const StateHandler& handler)
{
	fStateHandler = handler;
}


void
LspSession::SetLogHandler(const LogHandler& handler)
{
	fLogHandler = handler;
}


bool
LspSession::Start(const Command& command, const std::string& rootDirectory,
	const std::string& clientVersion, std::string& error)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		if (fState == State::Starting || fState == State::Ready
			|| fState == State::ShuttingDown) {
			error = "the language server is running already";
			return false;
		}
	}

	// Waits for the threads of an earlier server that exited.
	fClient.Stop();

	{
		std::lock_guard<std::mutex> lock(fLock);
		fState = State::Starting;
		fFailureReason.clear();
		fLastLogLine.clear();
		fRootDirectory = rootDirectory;
		fCapabilities = LspServerCapabilities();
		fQueued.clear();
		fOpenDocuments.clear();
	}
	if (!fClient.Start(command, error)) {
		std::lock_guard<std::mutex> lock(fLock);
		fState = State::Stopped;
		return false;
	}
	if (fStateHandler)
		fStateHandler(State::Starting, std::string());

	// A server that exits at once fails the session through _Exited().
	fClient.SendRequest("initialize",
		LspInitializeParams(getpid(), rootDirectory, clientVersion),
		[this](const JsonValue& result, const LspError* error) {
			_Initialized(result, error);
		});
	return true;
}


LspSession::State
LspSession::CurrentState() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fState;
}


std::string
LspSession::FailureReason() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fFailureReason;
}


bool
LspSession::WaitUntilReady(std::chrono::milliseconds timeout)
{
	std::unique_lock<std::mutex> lock(fLock);
	fStateCondition.wait_for(lock, timeout, [this] {
		return fState != State::Starting;
	});
	return fState == State::Ready;
}


LspServerCapabilities
LspSession::Capabilities() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fCapabilities;
}


bool
LspSession::OpenDocument(const std::string& path,
	const std::string& languageId, int64_t version, const std::string& text)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		if ((fState != State::Starting && fState != State::Ready)
			|| !fOpenDocuments.insert(path).second) {
			return false;
		}
	}

	JsonValue document = DocumentIdentifier(path);
	document.Set("languageId", JsonValue::String(languageId));
	document.Set("version", JsonValue::Number(static_cast<double>(version)));
	document.Set("text", JsonValue::String(text));
	return _Notify("textDocument/didOpen", DocumentParams(document));
}


bool
LspSession::ChangeDocument(const std::string& path, int64_t version,
	const std::string& text)
{
	if (!IsDocumentOpen(path))
		return false;

	JsonValue document = DocumentIdentifier(path);
	document.Set("version", JsonValue::Number(static_cast<double>(version)));
	JsonValue change = JsonValue::Object();
	change.Set("text", JsonValue::String(text));
	JsonValue changes = JsonValue::Array();
	changes.Append(change);
	JsonValue params = DocumentParams(document);
	params.Set("contentChanges", changes);
	return _Notify("textDocument/didChange", params);
}


bool
LspSession::SaveDocument(const std::string& path, const std::string& text)
{
	if (!IsDocumentOpen(path))
		return false;

	// The text is optional for the protocol; a server that did not ask for
	// it ignores it.
	JsonValue params = DocumentParams(DocumentIdentifier(path));
	params.Set("text", JsonValue::String(text));
	return _Notify("textDocument/didSave", params);
}


bool
LspSession::CloseDocument(const std::string& path)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		if ((fState != State::Starting && fState != State::Ready)
			|| fOpenDocuments.erase(path) == 0) {
			return false;
		}
	}
	return _Notify("textDocument/didClose",
		DocumentParams(DocumentIdentifier(path)));
}


bool
LspSession::IsDocumentOpen(const std::string& path) const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fOpenDocuments.count(path) > 0;
}


int64_t
LspSession::RequestSemanticTokens(const std::string& path,
	const SemanticTokensHandler& handler)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		if (fState != State::Ready || fOpenDocuments.count(path) == 0
			|| !fCapabilities.semanticTokensFull) {
			return -1;
		}
	}

	return fClient.SendRequest("textDocument/semanticTokens/full",
		DocumentParams(DocumentIdentifier(path)),
		[handler](const JsonValue& result, const LspError* error) {
			if (!handler)
				return;
			std::vector<uint32_t> data;
			std::string resultId;
			if (error != nullptr) {
				handler(data, resultId, error);
				return;
			}
			std::string reason;
			if (!ParseLspSemanticTokens(result, data, resultId, reason)) {
				LspError invalid;
				invalid.code = kLspParseError;
				invalid.message = reason;
				handler(std::vector<uint32_t>(), std::string(), &invalid);
				return;
			}
			handler(data, resultId, nullptr);
		});
}


int64_t
LspSession::SendRequest(const std::string& method, const JsonValue& params,
	const LspClient::ResponseHandler& handler)
{
	if (CurrentState() != State::Ready)
		return -1;
	return fClient.SendRequest(method, params, handler);
}


void
LspSession::Cancel(int64_t id)
{
	fClient.Cancel(id);
}


void
LspSession::Shutdown(std::chrono::milliseconds timeout)
{
	State state;
	{
		std::lock_guard<std::mutex> lock(fLock);
		state = fState;
		if (state == State::Starting || state == State::Ready)
			fState = State::ShuttingDown;
	}

	if (state == State::Ready) {
		// Shared with the handler, which may be called after a timeout.
		struct Answer {
			std::mutex				lock;
			std::condition_variable	condition;
			bool					done = false;
		};
		std::shared_ptr<Answer> answer = std::make_shared<Answer>();
		int64_t id = fClient.SendRequest("shutdown", JsonValue(),
			[answer](const JsonValue&, const LspError*) {
				std::lock_guard<std::mutex> lock(answer->lock);
				answer->done = true;
				answer->condition.notify_all();
			});
		if (id >= 0) {
			std::unique_lock<std::mutex> lock(answer->lock);
			answer->condition.wait_for(lock, timeout,
				[&answer] { return answer->done; });
		}
		fClient.SendNotification("exit", JsonValue());
		fClient.WaitForExit(timeout);
	}
	fClient.Stop(timeout);

	bool changed = false;
	{
		std::lock_guard<std::mutex> lock(fLock);
		if (fState != State::Stopped) {
			fState = State::Stopped;
			changed = true;
		}
		fQueued.clear();
		fOpenDocuments.clear();
		fStateCondition.notify_all();
	}
	if (changed && fStateHandler)
		fStateHandler(State::Stopped, std::string());
}


bool
LspSession::_Notify(const std::string& method, const JsonValue& params)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		if (fState == State::Starting) {
			fQueued.push_back(Notification{ method, params });
			return true;
		}
		if (fState != State::Ready)
			return false;
		if (!_IsWanted(method))
			return true;
	}
	return fClient.SendNotification(method, params);
}


bool
LspSession::_IsWanted(const std::string& method) const
{
	if (method == "textDocument/didOpen" || method == "textDocument/didClose")
		return fCapabilities.openClose;
	if (method == "textDocument/didChange")
		return fCapabilities.openClose
			&& fCapabilities.textSync != LspTextSync::None;
	if (method == "textDocument/didSave")
		return fCapabilities.openClose && fCapabilities.save;
	return true;
}


void
LspSession::_Initialized(const JsonValue& result, const LspError* error)
{
	if (error != nullptr) {
		// An exit is reported by _Exited().
		if (error->code == kLspServerExited)
			return;
		_SetState(State::Failed, "the language server refused to start: "
			+ error->message + " (" + std::to_string(error->code) + ")");
		fClient.Terminate();
		return;
	}

	{
		std::lock_guard<std::mutex> lock(fLock);
		if (fState != State::Starting)
			return;
		fCapabilities = ParseLspInitializeResult(result);
	}
	fClient.SendNotification("initialized", JsonValue::Object());

	// What was queued meanwhile goes first; the session is Ready only once
	// the queue is empty, so that nothing overtakes it.
	while (true) {
		Notification next;
		{
			std::lock_guard<std::mutex> lock(fLock);
			if (fState != State::Starting)
				return;
			if (fQueued.empty()) {
				fState = State::Ready;
				fStateCondition.notify_all();
				break;
			}
			next = fQueued.front();
			fQueued.pop_front();
			if (!_IsWanted(next.method))
				continue;
		}
		fClient.SendNotification(next.method, next.params);
	}
	if (fStateHandler)
		fStateHandler(State::Ready, std::string());
}


void
LspSession::_SetState(State state, const std::string& reason)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		fState = state;
		if (state == State::Failed)
			fFailureReason = reason;
		fStateCondition.notify_all();
	}
	if (fStateHandler)
		fStateHandler(state, reason);
}


void
LspSession::_Notified(const std::string& method, const JsonValue& params)
{
	if (method == "textDocument/publishDiagnostics") {
		LspPublishedDiagnostics published;
		std::string error;
		if (!ParseLspPublishDiagnostics(params, published, error))
			_Log("HiLo: ignored diagnostics of the language server: " + error);
		else if (fDiagnosticsHandler)
			fDiagnosticsHandler(published);
	} else if (method == "window/logMessage"
		|| method == "window/showMessage") {
		_Log(params.StringAt("message"));
	}
}


bool
LspSession::_Requested(const std::string& method, const JsonValue& params,
	JsonValue& result, LspError& error)
{
	(void)error;
	if (method == "workspace/configuration") {
		// No settings of HiLo's own: null for each item asked for.
		result = JsonValue::Array();
		const JsonValue* items = params.Find("items");
		size_t count = items != nullptr ? items->Size() : 0;
		for (size_t index = 0; index < count; index++)
			result.Append(JsonValue());
		return true;
	}
	if (method == "workspace/workspaceFolders") {
		std::string root;
		{
			std::lock_guard<std::mutex> lock(fLock);
			root = fRootDirectory;
		}
		JsonValue initialize = LspInitializeParams(0, root, std::string());
		const JsonValue* folders = initialize.Find("workspaceFolders");
		result = folders != nullptr ? *folders : JsonValue::Array();
		return true;
	}
	if (method == "window/workDoneProgress/create"
		|| method == "client/registerCapability"
		|| method == "client/unregisterCapability") {
		result = JsonValue();
		return true;
	}
	if (method == "window/showMessageRequest") {
		_Log(params.StringAt("message"));
		result = JsonValue();
		return true;
	}
	if (method == "workspace/applyEdit") {
		result = JsonValue::Object();
		result.Set("applied", JsonValue::Bool(false));
		result.Set("failureReason", JsonValue::String(
			"HiLo does not apply edits of a language server"));
		return true;
	}
	return false;
}


void
LspSession::_Exited(int status)
{
	std::string reason;
	{
		std::lock_guard<std::mutex> lock(fLock);
		if (fState == State::Failed)
			return;
		if (fState != State::ShuttingDown && fState != State::Stopped) {
			reason = "the language server exited unexpectedly (status "
				+ std::to_string(status) + ")";
			if (!fLastLogLine.empty())
				reason += ": " + fLastLogLine;
		}
	}
	_SetState(reason.empty() ? State::Stopped : State::Failed, reason);
}


void
LspSession::_Log(const std::string& line)
{
	if (line.empty())
		return;
	{
		std::lock_guard<std::mutex> lock(fLock);
		fLastLogLine = line;
	}
	if (fLogHandler)
		fLogHandler(line);
}


} // namespace HiLo
