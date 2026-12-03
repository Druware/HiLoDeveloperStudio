/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_CLIENT_H
#define LSP_CLIENT_H


#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "BuildPlanner.h"
#include "Json.h"
#include "LspFraming.h"
#include "ProcessRunner.h"


namespace HiLo {


// JSON-RPC error codes of the protocol, and kLspServerExited, which the
// client gives the requests still waiting when the server exits.
enum LspErrorCode : int32_t {
	kLspParseError = -32700,
	kLspInvalidRequest = -32600,
	kLspMethodNotFound = -32601,
	kLspInvalidParams = -32602,
	kLspInternalError = -32603,
	kLspServerExited = -32099,
	kLspServerNotInitialized = -32002,
	kLspRequestCancelled = -32800,
	kLspContentModified = -32801
};


struct LspError {
	int32_t			code = 0;
	std::string		message;
};


// A JSON-RPC 2.0 client that talks to a language server over the server's
// stdin and stdout (LspFraming.h), started with ProcessRunner with its
// stderr apart, so that the server's log does not break the framing.
//
// Sending does not block: messages are queued and a thread of the client
// writes them in order, so that neither the caller nor the reading thread
// waits for a server that is busy writing its own output.
//
// Another thread of the client reads the server's messages and calls the
// handlers on it: a request's response handler, the notification handler,
// the request handler for a request from the server, which the client
// answers with what it returns, the log handler for each line of the
// server's stderr and for what the client itself has to report (a write
// that failed is reported on the writing thread), and at the end the exit
// handler. The handlers must be set before Start(), must not
// block for long and must not call Stop() or WaitForExit(); they may send
// requests and notifications.
class LspClient {
public:
			// result is null when error is not nullptr.
	typedef std::function<void(const JsonValue& result,
		const LspError* error)> ResponseHandler;
	typedef std::function<void(const std::string& method,
		const JsonValue& params)> NotificationHandler;
			// Returns false for a method it does not handle, which the
			// client answers with kLspMethodNotFound; else result, or
			// error when it is given a code, is the answer.
	typedef std::function<bool(const std::string& method,
		const JsonValue& params, JsonValue& result,
		LspError& error)> RequestHandler;
	typedef std::function<void(const std::string& line)> LogHandler;
			// The status as ProcessRunner::Wait() returns it.
	typedef std::function<void(int status)> ExitHandler;

								LspClient();
								// Stops the server.
								~LspClient();

								LspClient(const LspClient&) = delete;
			LspClient&			operator=(const LspClient&) = delete;

			void				SetNotificationHandler(
									const NotificationHandler& handler);
			void				SetRequestHandler(
									const RequestHandler& handler);
			void				SetLogHandler(const LogHandler& handler);
			void				SetExitHandler(const ExitHandler& handler);

			// Starts the server and the thread that reads it. False with the
			// reason when the server runs already or cannot be started. A
			// program that is not found starts, prints the reason on its
			// stderr and exits with 127.
			bool				Start(const Command& command,
									std::string& error);
			// From a successful Start() until the server exited.
			bool				IsRunning() const;

			// Sends a request with params (left out when null) and returns
			// its ID, or -1 when the server is not running, in which case
			// the handler is not called. Otherwise the handler is called
			// once: with the server's answer, or with kLspServerExited when
			// the server exits first. It may be empty.
			int64_t				SendRequest(const std::string& method,
									const JsonValue& params,
									const ResponseHandler& handler);
			// False when the server is not running.
			bool				SendNotification(const std::string& method,
									const JsonValue& params);
			// Asks the server to cancel a request ($/cancelRequest). Its
			// handler is still called, with whatever the server answers.
			void				Cancel(int64_t id);
			// The number of requests waiting for their answer.
			size_t				PendingCount() const;

			// Waits until the server exits by itself; false when it still
			// runs after timeout. True when it is not running.
			bool				WaitForExit(std::chrono::milliseconds timeout);
			// Asks the server to terminate (SIGTERM) without waiting; the
			// one way to end it from a handler.
			void				Terminate();
			// Ends the server: SIGTERM, SIGKILL when it is still there after
			// timeout, then waits for the client's threads. The handlers of
			// the requests still waiting and the exit handler are called
			// before this returns. Does nothing when nothing was started.
			void				Stop(std::chrono::milliseconds timeout
									= std::chrono::milliseconds(2000));

private:
			bool				_Send(const JsonValue& message);
			void				_Read();
			void				_Write();
			void				_Received(const char* data, size_t length);
			void				_Dispatch(const std::string& body);
			void				_Log(const std::string& line);

			ProcessRunner		fRunner;
			std::thread			fReader;
			std::thread			fWriter;
			LspFrameReader		fFrames;
			bool				fBroken;
									// Both only for the reading thread.

			mutable std::mutex	fLock;
			std::condition_variable fExitCondition;
			std::condition_variable fOutgoingCondition;
			std::deque<std::string> fOutgoing;
									// Framed messages to write.
			bool				fRunning;
			bool				fFinished;
									// No server, or its exit was handled.
			int64_t				fNextId;
			std::map<int64_t, ResponseHandler> fPending;

			NotificationHandler	fNotificationHandler;
			RequestHandler		fRequestHandler;
			LogHandler			fLogHandler;
			ExitHandler			fExitHandler;
};


} // namespace HiLo


#endif // LSP_CLIENT_H
