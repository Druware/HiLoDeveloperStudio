/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspClient.h"

#include <utility>


namespace HiLo {


LspClient::LspClient()
	:
	fBroken(false),
	fRunning(false),
	fFinished(true),
	fNextId(1)
{
}


LspClient::~LspClient()
{
	Stop();
}


void
LspClient::SetNotificationHandler(const NotificationHandler& handler)
{
	fNotificationHandler = handler;
}


void
LspClient::SetRequestHandler(const RequestHandler& handler)
{
	fRequestHandler = handler;
}


void
LspClient::SetLogHandler(const LogHandler& handler)
{
	fLogHandler = handler;
}


void
LspClient::SetExitHandler(const ExitHandler& handler)
{
	fExitHandler = handler;
}


bool
LspClient::Start(const Command& command, std::string& error)
{
	if (fReader.joinable()) {
		if (!WaitForExit(std::chrono::milliseconds(0))) {
			error = "the language server is running already";
			return false;
		}
		fReader.join();
		fWriter.join();
	}

	fFrames = LspFrameReader();
	fBroken = false;
	if (!fRunner.Start(command, error, true, true))
		return false;

	{
		std::lock_guard<std::mutex> lock(fLock);
		fRunning = true;
		fFinished = false;
		fOutgoing.clear();
	}
	fWriter = std::thread(&LspClient::_Write, this);
	fReader = std::thread(&LspClient::_Read, this);
	return true;
}


bool
LspClient::IsRunning() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fRunning;
}


int64_t
LspClient::SendRequest(const std::string& method, const JsonValue& params,
	const ResponseHandler& handler)
{
	int64_t id;
	{
		// Registered before it is sent, so that no answer can come first.
		std::lock_guard<std::mutex> lock(fLock);
		if (!fRunning)
			return -1;
		id = fNextId++;
		fPending[id] = handler;
	}

	JsonValue message = JsonValue::Object();
	message.Set("jsonrpc", JsonValue::String("2.0"));
	message.Set("id", JsonValue::Number(static_cast<double>(id)));
	message.Set("method", JsonValue::String(method));
	if (!params.IsNull())
		message.Set("params", params);
	// When the server exited meanwhile, its exit took the handler over.
	_Send(message);
	return id;
}


bool
LspClient::SendNotification(const std::string& method,
	const JsonValue& params)
{
	if (!IsRunning())
		return false;

	JsonValue message = JsonValue::Object();
	message.Set("jsonrpc", JsonValue::String("2.0"));
	message.Set("method", JsonValue::String(method));
	if (!params.IsNull())
		message.Set("params", params);
	return _Send(message);
}


void
LspClient::Cancel(int64_t id)
{
	JsonValue params = JsonValue::Object();
	params.Set("id", JsonValue::Number(static_cast<double>(id)));
	SendNotification("$/cancelRequest", params);
}


size_t
LspClient::PendingCount() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fPending.size();
}


bool
LspClient::WaitForExit(std::chrono::milliseconds timeout)
{
	std::unique_lock<std::mutex> lock(fLock);
	return fExitCondition.wait_for(lock, timeout,
		[this] { return fFinished; });
}


void
LspClient::Terminate()
{
	fRunner.Kill();
}


void
LspClient::Stop(std::chrono::milliseconds timeout)
{
	if (!fReader.joinable())
		return;

	if (!WaitForExit(std::chrono::milliseconds(0))) {
		fRunner.Kill();
		if (!WaitForExit(timeout))
			fRunner.KillHard();
	}
	fReader.join();
	fWriter.join();
}


bool
LspClient::_Send(const JsonValue& message)
{
	std::string frame = LspFrame(message.Serialize());
	std::lock_guard<std::mutex> lock(fLock);
	if (!fRunning)
		return false;
	fOutgoing.push_back(std::move(frame));
	fOutgoingCondition.notify_one();
	return true;
}


void
LspClient::_Write()
{
	bool reported = false;
	while (true) {
		std::string frame;
		{
			std::unique_lock<std::mutex> lock(fLock);
			fOutgoingCondition.wait(lock,
				[this] { return !fRunning || !fOutgoing.empty(); });
			if (!fRunning)
				return;
			frame = std::move(fOutgoing.front());
			fOutgoing.pop_front();
		}

		// A server that closed its stdin is about to exit; its exit ends
		// this loop.
		if (!fRunner.Write(frame) && !reported) {
			reported = true;
			_Log("HiLo: cannot write to the language server");
		}
	}
}


void
LspClient::_Read()
{
	int status = fRunner.WaitData(
		[this](const char* data, size_t length) {
			_Received(data, length);
		},
		[this](const std::string& line) {
			_Log(line);
		});

	std::map<int64_t, ResponseHandler> pending;
	{
		std::lock_guard<std::mutex> lock(fLock);
		fRunning = false;
		pending.swap(fPending);
		fOutgoing.clear();
		fOutgoingCondition.notify_all();
	}

	LspError error;
	error.code = kLspServerExited;
	error.message = "the language server exited";
	for (const std::pair<const int64_t, ResponseHandler>& entry : pending) {
		if (entry.second)
			entry.second(JsonValue(), &error);
	}
	if (fExitHandler)
		fExitHandler(status);

	std::lock_guard<std::mutex> lock(fLock);
	fFinished = true;
	fExitCondition.notify_all();
}


void
LspClient::_Received(const char* data, size_t length)
{
	if (fBroken)
		return;

	fFrames.Add(data, length);
	while (true) {
		std::string body;
		std::string error;
		LspFrameReader::Status status = fFrames.Next(body, error);
		if (status == LspFrameReader::Status::Incomplete)
			return;
		if (status == LspFrameReader::Status::Invalid) {
			// The next message cannot be found: the server is of no use.
			fBroken = true;
			_Log("HiLo: stopping the language server, its output is not "
				"the protocol: " + error);
			fRunner.Kill();
			return;
		}
		_Dispatch(body);
	}
}


void
LspClient::_Dispatch(const std::string& body)
{
	JsonValue message;
	std::string parseError;
	if (!ParseJson(body, message, parseError)) {
		_Log("HiLo: ignored a message from the language server that is "
			"not JSON: " + parseError);
		return;
	}
	if (!message.IsObject()) {
		_Log("HiLo: ignored a message from the language server that is "
			"not an object");
		return;
	}

	const JsonValue* method = message.Find("method");
	const JsonValue* id = message.Find("id");
	const JsonValue* params = message.Find("params");
	const JsonValue noParams;
	if (method != nullptr && method->IsString()) {
		if (id == nullptr) {
			if (fNotificationHandler) {
				fNotificationHandler(method->AsString(),
					params != nullptr ? *params : noParams);
			}
			return;
		}

		// A request of the server, which is answered at once.
		JsonValue result;
		LspError error;
		bool handled = fRequestHandler && fRequestHandler(
			method->AsString(), params != nullptr ? *params : noParams,
			result, error);
		if (!handled) {
			error.code = kLspMethodNotFound;
			error.message = "method not found: " + method->AsString();
		}

		JsonValue reply = JsonValue::Object();
		reply.Set("jsonrpc", JsonValue::String("2.0"));
		reply.Set("id", *id);
		if (error.code != 0) {
			JsonValue errorValue = JsonValue::Object();
			errorValue.Set("code", JsonValue::Number(error.code));
			errorValue.Set("message", JsonValue::String(error.message));
			reply.Set("error", errorValue);
		} else
			reply.Set("result", result);
		_Send(reply);
		return;
	}

	if (id == nullptr || !id->IsNumber()) {
		std::string text = message.Serialize();
		if (text.size() > 200)
			text = text.substr(0, 200) + "...";
		_Log("HiLo: ignored a message from the language server that is "
			"neither a request, a notification nor an answer: " + text);
		return;
	}

	int64_t requestId = static_cast<int64_t>(id->AsNumber());
	ResponseHandler handler;
	bool known = false;
	{
		std::lock_guard<std::mutex> lock(fLock);
		std::map<int64_t, ResponseHandler>::iterator pending
			= fPending.find(requestId);
		if (pending != fPending.end()) {
			known = true;
			handler = std::move(pending->second);
			fPending.erase(pending);
		}
	}
	if (!known) {
		_Log("HiLo: ignored an answer to the unknown request "
			+ std::to_string(requestId));
		return;
	}
	if (!handler)
		return;

	const JsonValue* errorValue = message.Find("error");
	if (errorValue != nullptr && errorValue->IsObject()) {
		LspError error;
		error.code = static_cast<int32_t>(errorValue->NumberAt("code"));
		error.message = errorValue->StringAt("message");
		handler(JsonValue(), &error);
		return;
	}
	const JsonValue* result = message.Find("result");
	handler(result != nullptr ? *result : noParams, nullptr);
}


void
LspClient::_Log(const std::string& line)
{
	if (fLogHandler)
		fLogHandler(line);
}


} // namespace HiLo
