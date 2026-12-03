/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_SESSION_H
#define LSP_SESSION_H


#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "LspClient.h"
#include "LspProtocol.h"


namespace HiLo {


// One language server for one workspace folder, from "initialize" to
// "exit". Documents are named by their absolute paths and sent whole
// (full synchronization), which every server accepts, also one that offers
// incremental changes.
//
// Start() returns at once; the session is Ready once the server answered
// "initialize" and was sent "initialized". Documents opened, changed, saved
// or closed before that are queued and sent then, in order. A notification
// the server did not ask for (didOpen and didClose without openClose,
// didChange without a text sync, didSave without save) is not sent, but the
// session still tracks which documents are open.
//
// The handlers are called on the client's reading thread (see LspClient)
// and must be set before Start().
class LspSession {
public:
	enum class State {
		Stopped,
		Starting,
		Ready,
		ShuttingDown,
		Failed
	};

	typedef std::function<void(const LspPublishedDiagnostics& diagnostics)>
		DiagnosticsHandler;
			// reason is set for Failed.
	typedef std::function<void(State state, const std::string& reason)>
		StateHandler;
			// The server's stderr, its window/logMessage and
			// window/showMessage text and the client's own reports.
	typedef std::function<void(const std::string& line)> LogHandler;
			// data is empty when error is not nullptr.
	typedef std::function<void(const std::vector<uint32_t>& data,
		const std::string& resultId, const LspError* error)>
		SemanticTokensHandler;

								LspSession();
								// Shuts the server down.
								~LspSession();

								LspSession(const LspSession&) = delete;
			LspSession&			operator=(const LspSession&) = delete;

			void				SetDiagnosticsHandler(
									const DiagnosticsHandler& handler);
			void				SetStateHandler(const StateHandler& handler);
			void				SetLogHandler(const LogHandler& handler);

			// Starts the server with command (ProcessRunner's rules) for the
			// workspace folder rootDirectory (absolute) and sends
			// "initialize". False with the reason when it is running or
			// cannot be started. A server that answers "initialize" with an
			// error, breaks the protocol or exits before "shutdown" makes the
			// session Failed.
			bool				Start(const Command& command,
									const std::string& rootDirectory,
									const std::string& clientVersion,
									std::string& error);
			State				CurrentState() const;
			// Why the session is Failed.
			std::string			FailureReason() const;
			// Waits until the session is Ready (true) or Failed or Stopped
			// (false), at most timeout.
			bool				WaitUntilReady(
									std::chrono::milliseconds timeout);
			// What the server can do; the defaults until it is Ready.
			LspServerCapabilities Capabilities() const;

			// False, and nothing is sent, when the session is neither
			// Starting nor Ready, when OpenDocument() is given a document
			// that is open and when the others are given one that is not.
			// version must grow with each change of a document.
			bool				OpenDocument(const std::string& path,
									const std::string& languageId,
									int64_t version, const std::string& text);
			bool				ChangeDocument(const std::string& path,
									int64_t version, const std::string& text);
			bool				SaveDocument(const std::string& path,
									const std::string& text);
			bool				CloseDocument(const std::string& path);
			bool				IsDocumentOpen(const std::string& path) const;

			// Asks for the semantic tokens of an open document; -1 when the
			// session is not Ready, the document is not open or the server
			// has no full semantic tokens, else the request's ID, which
			// Cancel() takes.
			int64_t				RequestSemanticTokens(const std::string& path,
									const SemanticTokensHandler& handler);
			// Any other request, once the session is Ready; else -1.
			int64_t				SendRequest(const std::string& method,
									const JsonValue& params,
									const LspClient::ResponseHandler& handler);
			void				Cancel(int64_t id);

			// Sends "shutdown", waits for its answer, sends "exit" and waits
			// for the server to exit, each for at most timeout, and then
			// stops it in any case (LspClient::Stop()). The session is
			// Stopped afterwards. Does nothing when nothing was started.
			void				Shutdown(std::chrono::milliseconds timeout
									= std::chrono::milliseconds(2000));

private:
			struct Notification {
				std::string		method;
				JsonValue		params;
			};

			bool				_Notify(const std::string& method,
									const JsonValue& params);
			// With fLock held.
			bool				_IsWanted(const std::string& method) const;
			void				_Initialized(const JsonValue& result,
									const LspError* error);
			void				_SetState(State state,
									const std::string& reason);
			void				_Notified(const std::string& method,
									const JsonValue& params);
			bool				_Requested(const std::string& method,
									const JsonValue& params, JsonValue& result,
									LspError& error);
			void				_Exited(int status);
			void				_Log(const std::string& line);

			LspClient			fClient;

			mutable std::mutex	fLock;
			std::condition_variable fStateCondition;
			State				fState;
			std::string			fFailureReason;
			std::string			fLastLogLine;
									// For the reason of an unexpected exit.
			std::string			fRootDirectory;
			LspServerCapabilities fCapabilities;
			std::deque<Notification> fQueued;
									// Sent once the session is Ready.
			std::set<std::string> fOpenDocuments;

			DiagnosticsHandler	fDiagnosticsHandler;
			StateHandler		fStateHandler;
			LogHandler			fLogHandler;
};


} // namespace HiLo


#endif // LSP_SESSION_H
