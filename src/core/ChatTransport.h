/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_TRANSPORT_H
#define CHAT_TRANSPORT_H


#include <cstdint>
#include <string>
#include <vector>

#include "BuildPlanner.h"
#include "ChatEndpoint.h"


namespace HaikuCode {


// A request to the Messages API is made by curl, run through ProcessRunner,
// from a private directory that holds the request body and a curl config
// file with the URL and the headers, so that the API key never appears in
// a command line. curl is started with -q, so that the user's ~/.curlrc
// cannot alter the request. It prints the response (an event stream, or an
// error body) and then, on a line of its own, the HTTP status after
// kChatStatusMarker.


extern const char* const kChatApiVersion;
	// "2026-10-21", the anthropic-version header.
extern const char* const kChatFallbackBeta;
	// "server-side-fallback-2026-07-01", the anthropic-beta header that
	// enables the server-side fallback on a refusal.
extern const char* const kChatDefaultBaseUrl;
	// "https://api.anthropic.com".
extern const char* const kChatStatusMarker;
	// "x-haikucode-http-status: ", which starts the status line.


struct ChatRequestFiles {
	std::string		directory;
	std::string		configPath;
		// directory + "/request.conf"
	std::string		bodyPath;
		// directory + "/request.json"; empty for a request without a body
};


// Creates the private directory "<parentDirectory>/chat-XXXXXX" (mkdtemp,
// mode 0700) and in it "request.json" with body and the curl config file
// "request.conf", both with mode 0600. The config has one option per line,
// with values double-quoted and '"' and '\\' escaped in them:
//	url = "<baseUrl>/v1/messages"
//	request = "POST"
//	header = "content-type: application/json"
//	header = "anthropic-version: 2026-10-21"
//	header = "x-api-key: <apiKey>"
//	header = "anthropic-beta: server-side-fallback-2026-07-01"
//	data-binary = "@<bodyPath>"
//	silent
//	show-error
//	no-buffer
//	connect-timeout = 30
//	write-out = "\nx-haikucode-http-status: %{http_code}\n"
// The anthropic-beta header is there only when fallbackBeta is set. A
// trailing '/' of baseUrl is dropped, and an empty baseUrl stands for
// kChatDefaultBaseUrl. False with an error, nothing left behind and files
// cleared, when something cannot be created or written, and for an API
// key, URL or directory with a control character such as a line end, which
// could add options to the config.
bool			WriteChatRequestFiles(const std::string& parentDirectory,
					const std::string& apiKey, const std::string& baseUrl,
					bool fallbackBeta, const std::string& body,
					ChatRequestFiles& files, std::string& error);

// The same for a streaming request to a configured endpoint's Chat
// Completions API: the config has the URL ChatCompletionsUrl(endpoint),
// request = "POST", the content type, the key as the endpoint carries it
// ("authorization: Bearer <key>", "<authHeader>: <key>" or nothing for
// ChatEndpointAuth::None, when apiKey is not used), the endpoint's own
// headers in order, then data-binary and the options above from silent
// on. False with an error, and nothing created, for an endpoint that
// ValidateChatEndpoint() refuses, a missing key where one is needed, and a
// key, URL or directory with a control character.
bool			WriteCompletionsRequestFiles(
					const std::string& parentDirectory,
					const ChatEndpoint& endpoint, const std::string& apiKey,
					const std::string& body, ChatRequestFiles& files,
					std::string& error);

// The same for GET ChatModelsUrl(endpoint), the endpoint's list of models:
// no body (files.bodyPath stays empty), no content type, and "max-time =
// 60" before silent. The endpoint may have no models yet.
bool			WriteModelsRequestFiles(const std::string& parentDirectory,
					const ChatEndpoint& endpoint, const std::string& apiKey,
					ChatRequestFiles& files, std::string& error);

// {files.directory, {"curl", "-q", "-K", files.configPath}}: "-q", which
// must be the first argument, keeps curl from reading ~/.curlrc.
Command			ChatCurlCommand(const ChatRequestFiles& files);

// Removes the two files and the directory; parts that are not there, or
// empty in files, are skipped.
void			RemoveChatRequestFiles(const ChatRequestFiles& files);

// Whether line is the status line that the config's write-out prints:
// kChatStatusMarker followed by curl's three-digit %{http_code} ("000"
// when there was no response), with an optional trailing '\r'.
bool			ParseChatStatusLine(const std::string& line,
					int32_t& status);

// What to tell the user when a request failed, from the HTTP status (0 or
// less when there was none) and the lines of curl's output that were not
// part of an event stream (SseParser::StrayLines()): for an API error body
// {"type":"error","error":{"type":"...","message":"..."}} among them, or
// OpenAI's {"error":{"message":"...","type":"...","code":"..."}},
// "<type>: <message>" (the code standing in for a missing type, the message
// alone when there is neither), or the error of {"error":"..."}; otherwise
// curl's own message, such as "curl: (6)
// Could not resolve host: api.anthropic.com", otherwise "HTTP <status>",
// or "The connection ended without a response." without a status.
std::string		ChatErrorText(int32_t status,
					const std::vector<std::string>& strayLines);


} // namespace HaikuCode


#endif // CHAT_TRANSPORT_H
