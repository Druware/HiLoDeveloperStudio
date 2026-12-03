/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatEndpoint.h"

#include <set>

#include "Json.h"


namespace HiLo {


static const size_t kMaxIdLength = 40;
static const int32_t kMaxTokensLimit = 10000000;
static const int64_t kMaxContextTokens = 100000000;


static bool
IsAsciiLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}


static bool
IsAsciiDigit(char c)
{
	return c >= '0' && c <= '9';
}


static std::string
LowerAscii(const std::string& text)
{
	std::string lower = text;
	for (char& c : lower) {
		if (c >= 'A' && c <= 'Z')
			c = c - 'A' + 'a';
	}
	return lower;
}


static std::string
Trimmed(const std::string& text)
{
	size_t first = text.find_first_not_of(" \t");
	if (first == std::string::npos)
		return std::string();
	size_t last = text.find_last_not_of(" \t");
	return text.substr(first, last - first + 1);
}


static bool
HasControlCharacter(const std::string& text)
{
	for (char c : text) {
		if ((unsigned char)c < 0x20 || c == 0x7f)
			return true;
	}
	return false;
}


static bool
HasWhitespace(const std::string& text)
{
	return text.find_first_of(" \t") != std::string::npos;
}


// A header name: letters, digits, '-' and '_'.
static bool
IsHeaderName(const std::string& name)
{
	if (name.empty())
		return false;
	for (char c : name) {
		if (!IsAsciiLetter(c) && !IsAsciiDigit(c) && c != '-' && c != '_')
			return false;
	}
	return true;
}


// An environment variable's name: a letter or '_', then letters, digits
// and '_'.
static bool
IsVariableName(const std::string& name)
{
	if (name.empty() || IsAsciiDigit(name[0]))
		return false;
	for (char c : name) {
		if (!IsAsciiLetter(c) && !IsAsciiDigit(c) && c != '_')
			return false;
	}
	return true;
}


static bool
IsPort(const std::string& text)
{
	if (text.empty() || text.size() > 5)
		return false;
	for (char c : text) {
		if (!IsAsciiDigit(c))
			return false;
	}
	return true;
}


// The scheme ("http" or "https", in lower case), the host in lower case
// (an IPv6 address with its brackets) and the rest after the authority of
// url. False for any other scheme, an empty host, credentials or a
// malformed port.
static bool
SplitUrl(const std::string& url, std::string& scheme, std::string& host,
	std::string& rest)
{
	size_t schemeEnd = url.find("://");
	if (schemeEnd == std::string::npos)
		return false;
	scheme = LowerAscii(url.substr(0, schemeEnd));
	if (scheme != "http" && scheme != "https")
		return false;

	size_t start = schemeEnd + 3;
	size_t end = url.find_first_of("/?#", start);
	std::string authority = url.substr(start,
		end == std::string::npos ? std::string::npos : end - start);
	rest = end == std::string::npos ? std::string() : url.substr(end);
	if (authority.empty() || authority.find('@') != std::string::npos)
		return false;

	std::string port;
	bool hasPort = false;
	if (authority[0] == '[') {
		size_t close = authority.find(']');
		if (close == std::string::npos)
			return false;
		host = authority.substr(0, close + 1);
		std::string after = authority.substr(close + 1);
		if (!after.empty()) {
			if (after[0] != ':')
				return false;
			hasPort = true;
			port = after.substr(1);
		}
	} else {
		size_t colon = authority.find(':');
		host = authority.substr(0, colon);
		if (colon != std::string::npos) {
			hasPort = true;
			port = authority.substr(colon + 1);
		}
	}
	if (hasPort && !IsPort(port))
		return false;
	host = LowerAscii(host);
	return !host.empty() && host != "[]";
}


// The four parts of a dotted IPv4 address, each 0 to 255.
static bool
ParseIpv4(const std::string& host, int parts[4])
{
	int count = 0;
	size_t start = 0;
	for (;;) {
		size_t end = host.find('.', start);
		if (end == std::string::npos)
			end = host.size();
		std::string part = host.substr(start, end - start);
		if (count == 4 || part.empty() || part.size() > 3)
			return false;
		int value = 0;
		for (char c : part) {
			if (!IsAsciiDigit(c))
				return false;
			value = value * 10 + (c - '0');
		}
		if (value > 255)
			return false;
		parts[count++] = value;
		if (end == host.size())
			return count == 4;
		start = end + 1;
	}
}


// The first group of a bracketed IPv6 address as a number, when it is
// written with all four hex digits; -1 otherwise.
static int
FirstIpv6Group(const std::string& host)
{
	if (host.size() < 6 || host[0] != '[' || host[5] != ':')
		return -1;
	int value = 0;
	for (size_t i = 1; i < 5; i++) {
		char c = host[i];
		int digit;
		if (IsAsciiDigit(c))
			digit = c - '0';
		else if (c >= 'a' && c <= 'f')
			digit = c - 'a' + 10;
		else
			return -1;
		value = value * 16 + digit;
	}
	return value;
}


static bool
HasSuffix(const std::string& text, const std::string& suffix)
{
	return text.size() > suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


// A host (in lower case) of this computer or of a private network: an
// IPv4 address in 127/8, 10/8, 172.16/12, 192.168/16 or 169.254/16, the
// IPv6 addresses ::1, fc00::/7 and fe80::/10, "localhost", and names under
// ".local" (mDNS) or ".home.arpa" (RFC 8375).
static bool
IsPrivateHost(const std::string& host)
{
	if (host == "localhost" || host == "[::1]" || HasSuffix(host, ".local")
		|| HasSuffix(host, ".home.arpa")) {
		return true;
	}

	int parts[4];
	if (ParseIpv4(host, parts)) {
		return parts[0] == 127 || parts[0] == 10
			|| (parts[0] == 172 && parts[1] >= 16 && parts[1] <= 31)
			|| (parts[0] == 192 && parts[1] == 168)
			|| (parts[0] == 169 && parts[1] == 254);
	}

	const int group = FirstIpv6Group(host);
	return (group >= 0xfc00 && group <= 0xfdff)
		|| (group >= 0xfe80 && group <= 0xfebf);
}


static std::string
WithoutTrailingSlash(const std::string& url)
{
	std::string result = url;
	while (!result.empty() && result.back() == '/')
		result.pop_back();
	return result;
}


static ChatEndpoint
Preset(const char* name, const char* baseUrl, ChatEndpointAuth auth,
	const char* keyVariable, std::vector<std::string> models,
	bool maxCompletionTokens)
{
	ChatEndpoint endpoint;
	endpoint.name = name;
	endpoint.baseUrl = baseUrl;
	endpoint.auth = auth;
	endpoint.keyVariable = keyVariable;
	endpoint.models = models;
	endpoint.maxCompletionTokens = maxCompletionTokens;
	return endpoint;
}


const std::vector<ChatEndpoint>&
ChatEndpointPresets()
{
	static const std::vector<ChatEndpoint> sPresets = {
		Preset("OpenAI", "https://api.openai.com/v1",
			ChatEndpointAuth::Bearer, "OPENAI_API_KEY", {}, true),
		Preset("GitHub Models", "https://models.github.ai/inference",
			ChatEndpointAuth::Bearer, "GITHUB_TOKEN", { "openai/gpt-4.1" },
			false),
		Preset("OpenRouter", "https://openrouter.ai/api/v1",
			ChatEndpointAuth::Bearer, "OPENROUTER_API_KEY", {}, false),
		Preset("Ollama", "http://localhost:11434/v1",
			ChatEndpointAuth::None, "", {}, false),
		Preset("LM Studio", "http://localhost:1234/v1",
			ChatEndpointAuth::None, "", {}, false),
		Preset("llama.cpp", "http://localhost:8080/v1",
			ChatEndpointAuth::None, "", {}, false)
	};
	return sPresets;
}


bool
IsLocalChatUrl(const std::string& url)
{
	std::string scheme;
	std::string host;
	std::string rest;
	if (!SplitUrl(url, scheme, host, rest))
		return false;
	return IsPrivateHost(host);
}


static bool
ValidateUrl(const std::string& url, std::string& error)
{
	std::string scheme;
	std::string host;
	std::string rest;
	if (url.empty()) {
		error = "the base URL is empty";
		return false;
	}
	if (HasControlCharacter(url) || HasWhitespace(url)) {
		error = "the base URL contains a space or a control character";
		return false;
	}
	if (!SplitUrl(url, scheme, host, rest)) {
		error = "the base URL is not an http or https URL with a host and "
			"no user name or password";
		return false;
	}
	if (rest.find_first_of("?#") != std::string::npos) {
		error = "the base URL has a query or a fragment; put a query in the "
			"query field";
		return false;
	}
	if (scheme == "http" && !IsLocalChatUrl(url)) {
		error = "the base URL must use https, unless it is a server on this "
			"computer or the local network";
		return false;
	}
	return true;
}


bool
ValidateChatEndpoint(const ChatEndpoint& endpoint, std::string& error)
{
	if (Trimmed(endpoint.name).empty()) {
		error = "the name is empty";
		return false;
	}
	if (HasControlCharacter(endpoint.name)) {
		error = "the name contains a control character";
		return false;
	}
	if (!ValidateUrl(endpoint.baseUrl, error))
		return false;

	std::string keyHeader;
	if (endpoint.auth == ChatEndpointAuth::Bearer)
		keyHeader = "authorization";
	else if (endpoint.auth == ChatEndpointAuth::Header) {
		if (!IsHeaderName(endpoint.authHeader)) {
			error = "the header for the key is not a header name";
			return false;
		}
		keyHeader = LowerAscii(endpoint.authHeader);
		if (keyHeader == "content-type") {
			error = "the key cannot be sent as Content-Type";
			return false;
		}
	}
	if (!endpoint.keyVariable.empty()
		&& !IsVariableName(endpoint.keyVariable)) {
		error = "the key's environment variable is not a variable name";
		return false;
	}

	if (endpoint.models.empty()) {
		error = "there is no model";
		return false;
	}
	for (const std::string& model : endpoint.models) {
		if (Trimmed(model).empty() || HasControlCharacter(model)) {
			error = "a model is empty or contains a control character";
			return false;
		}
	}

	for (const std::string& header : endpoint.headers) {
		size_t colon = header.find(':');
		std::string name = Trimmed(header.substr(0, colon));
		if (colon == std::string::npos || !IsHeaderName(name)
			|| HasControlCharacter(header)) {
			error = "the header \"" + header + "\" is not \"Name: value\"";
			return false;
		}
		std::string lower = LowerAscii(name);
		if (lower == "content-type" || lower == keyHeader) {
			error = "the header " + name + " is set by HiLo";
			return false;
		}
	}

	if (HasControlCharacter(endpoint.query) || HasWhitespace(endpoint.query)
		|| endpoint.query.find_first_of("?#") != std::string::npos) {
		error = "the query contains a space, a control character, '?' or "
			"'#'";
		return false;
	}
	if (endpoint.maxTokens < 0 || endpoint.maxTokens > kMaxTokensLimit) {
		error = "the token limit is out of range";
		return false;
	}
	if (endpoint.contextTokens < 0
		|| endpoint.contextTokens > kMaxContextTokens) {
		error = "the context window is out of range";
		return false;
	}
	return true;
}


std::string
NewChatEndpointId(const std::string& name,
	const std::vector<ChatEndpoint>& existing)
{
	std::string base;
	bool separator = false;
	for (char c : LowerAscii(name)) {
		if (IsAsciiLetter(c) || IsAsciiDigit(c)) {
			if (separator && !base.empty())
				base += '-';
			separator = false;
			base += c;
		} else
			separator = true;
	}
	if (base.size() > kMaxIdLength)
		base.resize(kMaxIdLength);
	while (!base.empty() && base.back() == '-')
		base.pop_back();
	if (base.empty())
		base = "endpoint";

	std::string id = base;
	for (int number = 2; FindChatEndpoint(existing, id) != nullptr; number++)
		id = base + "-" + std::to_string(number);
	return id;
}


const ChatEndpoint*
FindChatEndpoint(const std::vector<ChatEndpoint>& endpoints,
	const std::string& id)
{
	for (const ChatEndpoint& endpoint : endpoints) {
		if (endpoint.id == id)
			return &endpoint;
	}
	return nullptr;
}


static std::string
EndpointUrl(const ChatEndpoint& endpoint, const char* path)
{
	std::string url = WithoutTrailingSlash(endpoint.baseUrl) + path;
	if (!endpoint.query.empty())
		url += "?" + endpoint.query;
	return url;
}


std::string
ChatCompletionsUrl(const ChatEndpoint& endpoint)
{
	return EndpointUrl(endpoint, "/chat/completions");
}


std::string
ChatModelsUrl(const ChatEndpoint& endpoint)
{
	return EndpointUrl(endpoint, "/models");
}


static const char*
AuthName(ChatEndpointAuth auth)
{
	switch (auth) {
		case ChatEndpointAuth::Bearer:
			return "bearer";
		case ChatEndpointAuth::Header:
			return "header";
		case ChatEndpointAuth::None:
			return "none";
	}
	return "bearer";
}


static JsonValue
StringArray(const std::vector<std::string>& strings)
{
	JsonValue array = JsonValue::Array();
	for (const std::string& text : strings)
		array.Append(JsonValue::String(text));
	return array;
}


static std::vector<std::string>
StringsAt(const JsonValue& object, const char* key)
{
	std::vector<std::string> strings;
	const JsonValue* array = object.Find(key);
	if (array == nullptr)
		return strings;
	for (size_t i = 0; i < array->Size(); i++) {
		if (array->At(i).IsString())
			strings.push_back(array->At(i).AsString());
	}
	return strings;
}


std::string
ChatEndpointsToJson(const std::vector<ChatEndpoint>& endpoints)
{
	JsonValue list = JsonValue::Array();
	for (const ChatEndpoint& endpoint : endpoints) {
		JsonValue value = JsonValue::Object();
		value.Set("id", JsonValue::String(endpoint.id));
		value.Set("name", JsonValue::String(endpoint.name));
		value.Set("base_url", JsonValue::String(endpoint.baseUrl));
		value.Set("auth", JsonValue::String(AuthName(endpoint.auth)));
		value.Set("auth_header", JsonValue::String(endpoint.authHeader));
		value.Set("key_variable", JsonValue::String(endpoint.keyVariable));
		value.Set("models", StringArray(endpoint.models));
		value.Set("headers", StringArray(endpoint.headers));
		value.Set("query", JsonValue::String(endpoint.query));
		value.Set("max_tokens", JsonValue::Number(endpoint.maxTokens));
		value.Set("max_completion_tokens",
			JsonValue::Bool(endpoint.maxCompletionTokens));
		if (endpoint.contextTokens > 0) {
			value.Set("context_tokens",
				JsonValue::Number((double)endpoint.contextTokens));
		}
		list.Append(value);
	}
	return list.Serialize();
}


bool
ChatEndpointsFromJson(const std::string& text,
	std::vector<ChatEndpoint>& endpoints, std::string& error)
{
	endpoints.clear();
	if (text.empty())
		return true;

	JsonValue list;
	if (!ParseJson(text, list, error))
		return false;
	if (!list.IsArray()) {
		error = "the endpoints are not a JSON array";
		return false;
	}

	for (size_t i = 0; i < list.Size(); i++) {
		const JsonValue& value = list.At(i);
		ChatEndpoint endpoint;
		endpoint.id = value.StringAt("id");
		endpoint.name = value.StringAt("name");
		endpoint.baseUrl = value.StringAt("base_url");
		std::string auth = value.StringAt("auth", "bearer");
		if (auth == "header")
			endpoint.auth = ChatEndpointAuth::Header;
		else if (auth == "none")
			endpoint.auth = ChatEndpointAuth::None;
		endpoint.authHeader = value.StringAt("auth_header");
		endpoint.keyVariable = value.StringAt("key_variable");
		endpoint.models = StringsAt(value, "models");
		endpoint.headers = StringsAt(value, "headers");
		endpoint.query = value.StringAt("query");
		endpoint.maxTokens = (int32_t)value.NumberAt("max_tokens", 0);
		endpoint.maxCompletionTokens
			= value.BoolAt("max_completion_tokens", false);
		endpoint.contextTokens
			= (int64_t)value.NumberAt("context_tokens", 0);

		std::string invalid;
		if (endpoint.id.empty() || endpoint.name.empty()
			|| endpoint.baseUrl.empty()
			|| FindChatEndpoint(endpoints, endpoint.id) != nullptr
			|| !ValidateChatEndpoint(endpoint, invalid)) {
			continue;
		}
		endpoints.push_back(endpoint);
	}
	return true;
}


bool
ParseChatModelList(const std::string& text, std::vector<std::string>& models,
	std::string& error)
{
	models.clear();
	JsonValue value;
	if (!ParseJson(text, value, error)) {
		error = "the response is not JSON: " + error;
		return false;
	}

	const JsonValue* list = nullptr;
	const char* key = "id";
	const char* otherKey = "name";
	if (value.IsArray())
		list = &value;
	else if (value.IsObject()) {
		const JsonValue* data = value.Find("data");
		const JsonValue* named = value.Find("models");
		if (data != nullptr && data->IsArray())
			list = data;
		else if (named != nullptr && named->IsArray()) {
			list = named;
			key = "name";
			otherKey = "id";
		}
	}
	if (list == nullptr) {
		error = "the response is not a list of models";
		return false;
	}

	std::set<std::string> ids;
	for (size_t i = 0; i < list->Size(); i++) {
		const JsonValue& model = list->At(i);
		std::string id = model.StringAt(key);
		if (id.empty())
			id = model.StringAt(otherKey);
		if (!Trimmed(id).empty() && !HasControlCharacter(id))
			ids.insert(id);
	}
	models.assign(ids.begin(), ids.end());
	return true;
}


} // namespace HiLo
