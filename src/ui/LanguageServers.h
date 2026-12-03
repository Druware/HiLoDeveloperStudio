/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LANGUAGE_SERVERS_H
#define LANGUAGE_SERVERS_H


#include <Messenger.h>
#include <String.h>

#include <map>
#include <string>
#include <vector>

#include "Diagnostic.h"
#include "LanguageServerPool.h"
#include "Project.h"
#include "SyntaxHighlighter.h"


class BMessage;
class DocumentView;


// The language servers of a window's project (HiLo::LanguageServerPool):
// the window passes its documents' loads, edits, saves and closes on, and
// the servers' diagnostics, semantic tokens and state changes come back to
// it as kMsgLanguageServerDiagnostics, kMsgLanguageServerTokens and
// kMsgLanguageServerState, whose contents this class reads again. Only the
// text that was last sent of each document is answered for: what the
// servers say about an older version is dropped. Read-only documents and
// documents of kMaxDocumentBytes or more keep the built-in colours alone.
// The messages that the methods give back are in English, from the core,
// for the console.
//
// Only for the window's thread.
class LanguageServers {
public:
	static	const int32			kMaxDocumentBytes = 2 * 1024 * 1024;

	// A completion as an edit of the document's text: byte offsets.
	struct Completion {
		BString				label;
		BString				text;
		int32				start;
		int32				end;
	};

								LanguageServers(const BMessenger& window,
									const char* clientVersion);
								// Shuts the servers down.
								~LanguageServers();

			// The project, or NULL for none, which stops the servers. When
			// clangd is installed, writes the project's compile_commands.json
			// for configurationName (CompilationDatabase.h); error tells why
			// it could not. True when the project directory changed: the open
			// documents are then to be passed to DocumentLoaded() again.
			bool				SetProject(const HiLo::Project* project,
									const std::string& configurationName,
									std::string& error);

			// The commands chosen in the settings
			// (HiLo::LanguageServerPool::SetServerCommands()). True when they
			// changed: the servers were stopped, and the open documents are
			// then to be passed to DocumentLoaded() again.
			bool				SetCommands(
									const std::map<std::string, std::string>&
										commands);

			// Sends the document's text and asks for its semantic tokens;
			// message is what to tell the user, if anything (a hint to
			// install a server, or why one does not start).
			void				DocumentLoaded(DocumentView* document,
									std::string& message);
			void				DocumentEdited(DocumentView* document,
									std::string& message);
			void				DocumentSaved(DocumentView* document);
			void				DocumentClosed(const char* path);
			// Asks again for the tokens of the documents open in the server,
			// once it is ready.
			void				ServerReady(const char* server);

			// Asks the document's server about the byte offset of its text,
			// what being kMsgLanguageServerHover, kMsgLanguageServerDefinition
			// or kMsgLanguageServerCompletion; the text is sent first when it
			// changed since it was last sent. The answer comes as a message of
			// that code. False when no running server of the document answers
			// that; message as for DocumentEdited().
			bool				Ask(DocumentView* document, int32 offset,
									uint32 what, std::string& message);
			// The items of a kMsgLanguageServerCompletion message for the
			// document, in the server's order; an item without a range
			// replaces the word before the caret. False when they are not for
			// its text and caret as they are now.
			bool				ReadCompletions(const BMessage* message,
									DocumentView* document,
									std::vector<Completion>& completions)
									const;

			// The diagnostics of a kMsgLanguageServerDiagnostics message,
			// with 1-based lines and byte columns of the text sent, the
			// server's name after each message; false when they are not for
			// the text last sent of an open document.
			bool				ReadDiagnostics(const BMessage* message,
									BString& path,
									std::vector<HiLo::Diagnostic>& diagnostics)
									const;
			// The editor tokens of a kMsgLanguageServerTokens message for the
			// document; false when they are not for its text as it is now.
			bool				ReadTokens(const BMessage* message,
									DocumentView* document,
									std::vector<HiLo::Token>& tokens) const;

private:
			bool				_Sendable(DocumentView* document,
									std::string& path,
									std::string& text) const;
			// The text last sent of the message's document when it is the
			// document's text now and the message is for its version; else
			// NULL.
			const std::string*	_CurrentText(const BMessage* message,
									DocumentView* document) const;
			void				_RequestTokens(const std::string& path);

			BMessenger			fWindow;
			HiLo::LanguageServerPool fPool;
			std::map<std::string, std::string> fSent;
									// The text last sent of each open
									// document.
};


#endif // LANGUAGE_SERVERS_H
