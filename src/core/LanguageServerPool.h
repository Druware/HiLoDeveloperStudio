/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LANGUAGE_SERVER_POOL_H
#define LANGUAGE_SERVER_POOL_H


#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>

#include "LanguageServerCatalog.h"
#include "LspSession.h"


namespace HiLo {


// The language servers of one project: a session per server, started for
// the project directory when the first document of one of its languages
// opens, and shared by all of them. Documents are named by their absolute
// paths; their versions start at 1 and grow with each change.
//
// A server that failed is started again when one of its documents opens or
// changes, which reopens that document; the others reopen at their next
// change. After kMaxRestarts restarts of a server for the same directory
// it is left failed.
//
// Only for the window's thread; the handlers are called on the sessions'
// threads (LspSession), with the server's name.
class LanguageServerPool {
public:
	static	constexpr int		kMaxRestarts = 3;

	struct Handlers {
		std::function<void(const std::string& server,
			const LspPublishedDiagnostics& diagnostics)> diagnostics;
		std::function<void(const std::string& server,
			LspSession::State state, const std::string& reason)> state;
	};

								LanguageServerPool(const Handlers& handlers,
									const std::string& clientVersion);
								// Shuts the servers down.
								~LanguageServerPool();

								LanguageServerPool(const LanguageServerPool&)
									= delete;
			LanguageServerPool&	operator=(const LanguageServerPool&) = delete;

			// The project directory; empty for none, which starts no
			// server. A change shuts the servers down and forgets the
			// documents and the hints given. False when it is the same.
			bool				SetRoot(const std::string& rootDirectory);
			const std::string&	Root() const;
			// Where servers are looked up; the environment's PATH until set.
			void				SetPathVariable(const std::string& path);
			// The commands chosen in the settings, by the keys of
			// LanguageServerChoices(): their servers take the place of the
			// known ones for their languages, installed or not. A change
			// shuts the servers down and forgets the documents and the hints
			// given. False when they are the same.
			bool				SetServerCommands(
									const std::map<std::string, std::string>&
										commands);
			// The language's chosen server, its executable empty when it is
			// not found; else the first known one installed; else nullptr.
			const LanguageServer* FindServer(const std::string& languageId,
									std::string& executable) const;

			// Sends the document to its language's server, starting it when
			// needed; an open document is sent as changed. False when it is
			// not sent: no root, a language without a known server (message
			// empty), no server installed (message the hint, the first time
			// for the language only), or a server that cannot start or
			// restart (message the reason, the first time only).
			bool				Open(const std::string& path,
									const std::string& text,
									std::string& message);
			// The document's new text; opens it when it is not open (with
			// Open()'s rules and messages).
			bool				Change(const std::string& path,
									const std::string& text,
									std::string& message);
			bool				Save(const std::string& path,
									const std::string& text);
			// False when it was not open.
			bool				Close(const std::string& path);

			// The version last sent of an open document, else -1.
			int64_t				Version(const std::string& path) const;
			// The session the document is open in, or nullptr.
			LspSession*			SessionFor(const std::string& path) const;
			// The session of the named server, or nullptr.
			LspSession*			SessionNamed(const std::string& server) const;

			void				ShutdownAll();

private:
			struct Server {
				std::unique_ptr<LspSession> session;
				int				restarts = 0;
				bool			reported = false;
									// That it cannot start.
			};

			struct Document {
				std::string		server;
				std::string		languageId;
				int64_t			version = 0;
				bool			sent = false;
									// Open in the server's current session.
			};

			LspSession*			_Running(const std::string& languageId,
									std::string& serverName,
									std::string& message);

			Handlers			fHandlers;
			std::string			fClientVersion;
			std::string			fRoot;
			std::string			fPathVariable;
			std::map<std::string, std::string> fCommands;
			std::vector<LanguageServer> fChosen;
			std::map<std::string, Server> fServers;
			std::map<std::string, Document> fDocuments;
			std::set<std::string> fHinted;
									// Languages whose hint was given.
};


} // namespace HiLo


#endif // LANGUAGE_SERVER_POOL_H
