/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_ENDPOINT_H
#define CHAT_ENDPOINT_H


#include <cstdint>
#include <string>
#include <vector>


namespace HiLo {


// How a request to an endpoint carries its key.
enum class ChatEndpointAuth {
	Bearer,
		// "Authorization: Bearer <key>"
	Header,
		// "<authHeader>: <key>", such as Azure's "api-key"
	None
		// No key, as for a local server
};


// A service the chat reaches through the OpenAI Chat Completions API, as
// the user configured it. The Anthropic Messages API is not an endpoint: it
// is the chat's built-in service, and the empty id stands for it.
//
// The base URL is the part before "/chat/completions" and "/models", such
// as "https://api.openai.com/v1" or "http://localhost:11434/v1". The key
// is not part of an endpoint: it lives in the key store under the id, or
// comes from the environment variable keyVariable.
struct ChatEndpoint {
	// Stable, made by NewChatEndpointId(); lower-case letters, digits and
	// '-'. Renaming the endpoint keeps it.
	std::string		id;
	std::string		name;
	std::string		baseUrl;
	ChatEndpointAuth auth = ChatEndpointAuth::Bearer;
	// The header that carries the key with ChatEndpointAuth::Header.
	std::string		authHeader;
	// An environment variable, such as "OPENAI_API_KEY", whose value is
	// the key when none is stored; empty for none.
	std::string		keyVariable;
	// The model ids the chat offers for the endpoint, in order.
	std::vector<std::string> models;
	// More headers for every request, each "Name: value".
	std::vector<std::string> headers;
	// A query string for every request, without the '?', such as
	// "api-version=2024-10-21"; empty for none.
	std::string		query;
	// The token limit of a reply; 0 sends none, so that the server's own
	// limit holds.
	int32_t			maxTokens = 0;
	// The limit is sent as "max_completion_tokens", which OpenAI's
	// reasoning models require, rather than "max_tokens".
	bool			maxCompletionTokens = false;
	// The context window of the endpoint's models, the most tokens a
	// request may hold with its reply, which tells when a conversation is
	// compacted; 0 when it is not known.
	int64_t			contextTokens = 0;
};


// Starting points for a new endpoint, in the order the settings offer them:
// OpenAI, GitHub Models, OpenRouter, Ollama, LM Studio and llama.cpp. Their
// ids are empty and some have no models yet. The names are product names,
// which are not translated.
const std::vector<ChatEndpoint>& ChatEndpointPresets();

// Whether endpoint can be saved; false with the reason, a short English
// phrase, otherwise. The name must not be empty; the base URL must be an
// https URL, or an http URL of this computer or a private network
// (IsLocalChatUrl()), as the key goes to it, without credentials, a query
// or a fragment; the auth header, the key variable, the headers (none of them
// "Content-Type" or the header that carries the key) and the query must be
// well-formed; the token limit and the context window must be from 0 to
// their maximums; there must be at least one model, and no text may hold a
// control character, which could add options to curl's config. The id is
// not checked.
bool			ValidateChatEndpoint(const ChatEndpoint& endpoint,
					std::string& error);

// Whether url is an http or https URL of this computer or a private
// network, where plain http is allowed: its host is "localhost", a name
// under ".local" (mDNS) or ".home.arpa" (RFC 8375), an IPv4 address in
// 127/8, 10/8, 172.16/12, 192.168/16 or 169.254/16, or the IPv6 address
// ::1 or one in fc00::/7 or fe80::/10 (written with its first group in
// four digits). Names are not resolved, so a public name that resolves to
// such an address does not count.
bool			IsLocalChatUrl(const std::string& url);

// An id for a new endpoint called name, unique among existing: the name in
// lower case, its ASCII letters and digits kept and every other run of
// characters made one '-', at most 40 characters, "endpoint" when nothing
// is left, followed by "-2", "-3" and so on when it is taken.
std::string		NewChatEndpointId(const std::string& name,
					const std::vector<ChatEndpoint>& existing);

// The endpoint with id, or nullptr.
const ChatEndpoint* FindChatEndpoint(
					const std::vector<ChatEndpoint>& endpoints,
					const std::string& id);

// "<baseUrl>/chat/completions" and "<baseUrl>/models", without a trailing
// '/' of the base URL doubled, followed by "?<query>" when there is one.
std::string		ChatCompletionsUrl(const ChatEndpoint& endpoint);
std::string		ChatModelsUrl(const ChatEndpoint& endpoint);

// The endpoints as the settings keep them: a JSON array of objects with
// "id", "name", "base_url", "auth" ("bearer", "header" or "none"),
// "auth_header", "key_variable", "models", "headers", "query",
// "max_tokens", "max_completion_tokens" and, when it is known,
// "context_tokens".
std::string		ChatEndpointsToJson(const std::vector<ChatEndpoint>& endpoints);
// Reads what ChatEndpointsToJson() wrote. An entry without an id, a name
// or a base URL, or with an id used before, is dropped; so is one that
// ValidateChatEndpoint() refuses, as the settings file may have been
// edited. False, with endpoints empty and the reason in error, for text
// that is not a JSON array; an empty text is an empty list.
bool			ChatEndpointsFromJson(const std::string& text,
					std::vector<ChatEndpoint>& endpoints,
					std::string& error);

// The model ids of a GET <baseUrl>/models response: the "id" of each
// object of its "data" array (OpenAI's form), or of a top-level array, or
// the "name" of each object of a "models" array (Ollama's), sorted and
// each once. False with the reason when the text is not such a list.
bool			ParseChatModelList(const std::string& text,
					std::vector<std::string>& models, std::string& error);


} // namespace HiLo


#endif // CHAT_ENDPOINT_H
