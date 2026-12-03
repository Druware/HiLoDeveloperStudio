/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LanguageServerPool.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>


namespace HiLo {


// A server that does not answer "shutdown" holds the window this long, at
// most three times (LspSession::Shutdown()).
static const std::chrono::milliseconds kShutdownTimeout(1000);


static bool
IsRunning(const LspSession* session)
{
	if (session == nullptr)
		return false;
	const LspSession::State state = session->CurrentState();
	return state == LspSession::State::Starting
		|| state == LspSession::State::Ready;
}


LanguageServerPool::LanguageServerPool(const Handlers& handlers,
	const std::string& clientVersion)
	:
	fHandlers(handlers),
	fClientVersion(clientVersion)
{
	const char* path = getenv("PATH");
	fPathVariable = path != nullptr ? path : "";
}


LanguageServerPool::~LanguageServerPool()
{
	ShutdownAll();
}


bool
LanguageServerPool::SetRoot(const std::string& rootDirectory)
{
	if (rootDirectory == fRoot)
		return false;

	ShutdownAll();
	fRoot = rootDirectory;
	fHinted.clear();
	return true;
}


const std::string&
LanguageServerPool::Root() const
{
	return fRoot;
}


void
LanguageServerPool::SetPathVariable(const std::string& path)
{
	fPathVariable = path;
}


bool
LanguageServerPool::SetServerCommands(
	const std::map<std::string, std::string>& commands)
{
	if (commands == fCommands)
		return false;

	ShutdownAll();
	fHinted.clear();
	fCommands = commands;
	fChosen.clear();
	for (const LanguageServerChoice& choice : LanguageServerChoices()) {
		std::map<std::string, std::string>::const_iterator found
			= commands.find(choice.key);
		LanguageServer server;
		if (found != commands.end() && ChosenLanguageServer(found->second,
				choice.languageIds, server)) {
			fChosen.push_back(server);
		}
	}
	return true;
}


const LanguageServer*
LanguageServerPool::FindServer(const std::string& languageId,
	std::string& executable) const
{
	executable.clear();
	for (const LanguageServer& server : fChosen) {
		if (std::find(server.languageIds.begin(), server.languageIds.end(),
				languageId) != server.languageIds.end()) {
			executable = FindProgramOnPath(server.program, fPathVariable);
			return &server;
		}
	}
	return FindLanguageServer(languageId, fPathVariable, &executable);
}


bool
LanguageServerPool::Open(const std::string& path, const std::string& text,
	std::string& message)
{
	message.clear();
	if (fRoot.empty())
		return false;

	std::map<std::string, Document>::iterator found = fDocuments.find(path);
	if (found != fDocuments.end() && found->second.sent)
		return Change(path, text, message);

	const std::string languageId = LspLanguageIdForPath(path);
	if (languageId.empty())
		return false;
	std::string serverName;
	LspSession* session = _Running(languageId, serverName, message);
	if (session == nullptr)
		return false;

	Document& document = fDocuments[path];
	document.server = serverName;
	document.languageId = languageId;
	document.version++;
	document.sent = session->OpenDocument(path, languageId, document.version,
		text);
	return document.sent;
}


bool
LanguageServerPool::Change(const std::string& path, const std::string& text,
	std::string& message)
{
	message.clear();
	std::map<std::string, Document>::iterator found = fDocuments.find(path);
	if (found == fDocuments.end() || !found->second.sent)
		return Open(path, text, message);

	Document& document = found->second;
	LspSession* session = SessionNamed(document.server);
	if (!IsRunning(session)) {
		// The server failed: Open() starts it again.
		document.sent = false;
		return Open(path, text, message);
	}
	document.version++;
	return session->ChangeDocument(path, document.version, text);
}


bool
LanguageServerPool::Save(const std::string& path, const std::string& text)
{
	LspSession* session = SessionFor(path);
	return IsRunning(session) && session->SaveDocument(path, text);
}


bool
LanguageServerPool::Close(const std::string& path)
{
	std::map<std::string, Document>::iterator found = fDocuments.find(path);
	if (found == fDocuments.end())
		return false;

	LspSession* session = SessionFor(path);
	if (IsRunning(session))
		session->CloseDocument(path);
	fDocuments.erase(found);
	return true;
}


int64_t
LanguageServerPool::Version(const std::string& path) const
{
	std::map<std::string, Document>::const_iterator found
		= fDocuments.find(path);
	if (found == fDocuments.end() || !found->second.sent)
		return -1;
	return found->second.version;
}


LspSession*
LanguageServerPool::SessionFor(const std::string& path) const
{
	std::map<std::string, Document>::const_iterator found
		= fDocuments.find(path);
	if (found == fDocuments.end() || !found->second.sent)
		return nullptr;
	return SessionNamed(found->second.server);
}


LspSession*
LanguageServerPool::SessionNamed(const std::string& server) const
{
	std::map<std::string, Server>::const_iterator found
		= fServers.find(server);
	return found != fServers.end() ? found->second.session.get() : nullptr;
}


void
LanguageServerPool::ShutdownAll()
{
	for (std::pair<const std::string, Server>& entry : fServers) {
		if (entry.second.session)
			entry.second.session->Shutdown(kShutdownTimeout);
	}
	fServers.clear();
	fDocuments.clear();
}


// The running session of the language's server, started or restarted when
// needed; nullptr with the message to give, if any.
LspSession*
LanguageServerPool::_Running(const std::string& languageId,
	std::string& serverName, std::string& message)
{
	std::string executable;
	const LanguageServer* server = FindServer(languageId, executable);
	if (server == nullptr || executable.empty()) {
		const std::string hint = server != nullptr ? server->hint
			: LanguageServerHint(languageId);
		if (!hint.empty() && fHinted.insert(languageId).second)
			message = hint;
		return nullptr;
	}

	serverName = server->name;
	Server& entry = fServers[serverName];
	if (IsRunning(entry.session.get()))
		return entry.session.get();

	if (entry.session) {
		if (entry.restarts >= kMaxRestarts) {
			if (!entry.reported) {
				entry.reported = true;
				message = serverName + " failed "
					+ std::to_string(kMaxRestarts + 1) + " times and is not "
					"started again until the project is opened again";
			}
			return nullptr;
		}
		entry.restarts++;
		// The new session has none of the documents open.
		for (std::pair<const std::string, Document>& document : fDocuments) {
			if (document.second.server == serverName)
				document.second.sent = false;
		}
	} else {
		entry.session.reset(new LspSession());
		const Handlers handlers = fHandlers;
		entry.session->SetDiagnosticsHandler(
			[handlers, serverName](const LspPublishedDiagnostics& published) {
				if (handlers.diagnostics)
					handlers.diagnostics(serverName, published);
			});
		entry.session->SetStateHandler(
			[handlers, serverName](LspSession::State state,
				const std::string& reason) {
				if (handlers.state)
					handlers.state(serverName, state, reason);
			});
	}

	std::string error;
	if (!entry.session->Start(LanguageServerCommand(*server, executable,
			fRoot), fRoot, fClientVersion, error)) {
		if (!entry.reported) {
			entry.reported = true;
			message = serverName + " could not be started: " + error;
		}
		return nullptr;
	}
	return entry.session.get();
}


} // namespace HiLo
