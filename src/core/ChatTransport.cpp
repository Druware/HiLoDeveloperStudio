/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatTransport.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "Json.h"


namespace HaikuCode {


const char* const kChatApiVersion = "2026-10-21";
const char* const kChatFallbackBeta = "server-side-fallback-2026-07-01";
const char* const kChatDefaultBaseUrl = "https://api.anthropic.com";
const char* const kChatStatusMarker = "x-haikucode-http-status: ";


// Writes value as a double-quoted string of curl's config syntax, with '"'
// and '\\' escaped. False for a value with a control character: a line end
// would end the option and could start another one.
static bool
QuoteConfigValue(const std::string& value, std::string& quoted)
{
	quoted = "\"";
	for (char character : value) {
		if ((unsigned char)character < 0x20)
			return false;
		if (character == '"' || character == '\\')
			quoted += '\\';
		quoted += character;
	}
	quoted += '"';
	return true;
}


static std::string
ErrnoText(const std::string& action, const std::string& path)
{
	return "cannot " + action + " " + path + ": " + strerror(errno);
}


// Creates path, which must not exist yet, with mode 0600 and writes text to
// it. On failure nothing is left at path.
static bool
WritePrivateFile(const std::string& path, const std::string& text,
	std::string& error)
{
	int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
		0600);
	if (fd < 0) {
		error = ErrnoText("create", path);
		return false;
	}

	// The mode given to open() is reduced by the umask; make sure it is
	// exactly 0600.
	bool written = fchmod(fd, 0600) == 0;
	size_t offset = 0;
	while (written && offset < text.size()) {
		ssize_t count = write(fd, text.data() + offset, text.size() - offset);
		if (count < 0 && errno == EINTR)
			continue;
		if (count <= 0)
			written = false;
		else
			offset += count;
	}
	if (!written) {
		error = ErrnoText("write", path);
		close(fd);
		unlink(path.c_str());
		return false;
	}
	if (close(fd) != 0) {
		error = ErrnoText("write", path);
		unlink(path.c_str());
		return false;
	}
	return true;
}


// Creates the private directory in parentDirectory and in it the config,
// which holds headLines (the options before the body, quoted already),
// then the body's option when there is a body, then the options every
// request has; and the body file. The values in headLines were checked by
// the caller; the body's path is the parent directory's followed by
// characters that mkdtemp() chooses, none of them a control character.
static bool
WriteRequestFiles(const std::string& parentDirectory,
	const std::string& headLines, const std::string* body,
	ChatRequestFiles& files, std::string& error)
{
	std::string quotedParent;
	if (!QuoteConfigValue(parentDirectory, quotedParent)) {
		error = "the directory for chat requests contains a control "
			"character";
		return false;
	}

	std::string pattern = parentDirectory + "/chat-XXXXXX";
	std::vector<char> directory(pattern.begin(), pattern.end());
	directory.push_back('\0');
	if (mkdtemp(directory.data()) == nullptr) {
		error = ErrnoText("create a directory in", parentDirectory);
		return false;
	}
	std::string directoryPath = directory.data();
	if (chmod(directoryPath.c_str(), 0700) != 0) {
		error = ErrnoText("protect", directoryPath);
		rmdir(directoryPath.c_str());
		return false;
	}

	std::string bodyPath = body != nullptr
		? directoryPath + "/request.json" : std::string();
	std::string configPath = directoryPath + "/request.conf";

	std::string config = headLines;
	if (body != nullptr) {
		std::string quotedBody;
		QuoteConfigValue("@" + bodyPath, quotedBody);
		config += "data-binary = " + quotedBody + "\n";
	}
	config += "silent\n";
	config += "show-error\n";
	config += "no-buffer\n";
	config += "connect-timeout = 30\n";
	// Within double quotes curl reads "\n" as a line end, so the status gets
	// a line of its own even after a body without a final line end.
	config += std::string("write-out = \"\\n") + kChatStatusMarker
		+ "%{http_code}\\n\"\n";

	if (body != nullptr && !WritePrivateFile(bodyPath, *body, error)) {
		rmdir(directoryPath.c_str());
		return false;
	}
	if (!WritePrivateFile(configPath, config, error)) {
		if (body != nullptr)
			unlink(bodyPath.c_str());
		rmdir(directoryPath.c_str());
		return false;
	}

	files.directory = directoryPath;
	files.configPath = configPath;
	files.bodyPath = bodyPath;
	return true;
}


// Appends "header = <quoted header>" to lines; false for a header with a
// control character.
static bool
AddHeader(std::string& lines, const std::string& header)
{
	std::string quoted;
	if (!QuoteConfigValue(header, quoted))
		return false;
	lines += "header = " + quoted + "\n";
	return true;
}


bool
WriteChatRequestFiles(const std::string& parentDirectory,
	const std::string& apiKey, const std::string& baseUrl, bool fallbackBeta,
	const std::string& body, ChatRequestFiles& files, std::string& error)
{
	files = ChatRequestFiles();

	std::string url = baseUrl.empty() ? kChatDefaultBaseUrl : baseUrl;
	if (url.back() == '/')
		url.pop_back();
	url += "/v1/messages";

	// The values that come from outside are checked before anything is
	// created.
	std::string quotedUrl;
	if (!QuoteConfigValue(url, quotedUrl)) {
		error = "the API URL contains a control character";
		return false;
	}

	std::string lines = "url = " + quotedUrl + "\n";
	lines += "request = \"POST\"\n";
	AddHeader(lines, "content-type: application/json");
	AddHeader(lines, std::string("anthropic-version: ") + kChatApiVersion);
	if (!AddHeader(lines, "x-api-key: " + apiKey)) {
		error = "the API key contains a control character";
		return false;
	}
	if (fallbackBeta)
		AddHeader(lines, std::string("anthropic-beta: ") + kChatFallbackBeta);
	return WriteRequestFiles(parentDirectory, lines, &body, files, error);
}


// The url line, the request line and the headers of a request to endpoint:
// the content type when there is a body, the key as the endpoint carries
// it and the endpoint's own headers.
static bool
EndpointHeadLines(const ChatEndpoint& endpoint, const std::string& url,
	const std::string& apiKey, bool post, std::string& lines,
	std::string& error)
{
	std::string checkError;
	if (!ValidateChatEndpoint(endpoint, checkError)) {
		error = "the endpoint is not valid: " + checkError;
		return false;
	}
	std::string quotedUrl;
	if (!QuoteConfigValue(url, quotedUrl)) {
		error = "the API URL contains a control character";
		return false;
	}
	if (endpoint.auth != ChatEndpointAuth::None && apiKey.empty()) {
		error = "no API key was given";
		return false;
	}

	lines = "url = " + quotedUrl + "\n";
	lines += post ? "request = \"POST\"\n" : "request = \"GET\"\n";
	if (post)
		AddHeader(lines, "content-type: application/json");
	std::string keyHeader;
	if (endpoint.auth == ChatEndpointAuth::Bearer)
		keyHeader = "authorization: Bearer " + apiKey;
	else if (endpoint.auth == ChatEndpointAuth::Header)
		keyHeader = endpoint.authHeader + ": " + apiKey;
	if (!keyHeader.empty() && !AddHeader(lines, keyHeader)) {
		error = "the API key contains a control character";
		return false;
	}
	for (const std::string& header : endpoint.headers)
		AddHeader(lines, header);
	return true;
}


bool
WriteCompletionsRequestFiles(const std::string& parentDirectory,
	const ChatEndpoint& endpoint, const std::string& apiKey,
	const std::string& body, ChatRequestFiles& files, std::string& error)
{
	files = ChatRequestFiles();
	std::string lines;
	if (!EndpointHeadLines(endpoint, ChatCompletionsUrl(endpoint), apiKey,
			true, lines, error)) {
		return false;
	}
	return WriteRequestFiles(parentDirectory, lines, &body, files, error);
}


bool
WriteModelsRequestFiles(const std::string& parentDirectory,
	const ChatEndpoint& endpoint, const std::string& apiKey,
	ChatRequestFiles& files, std::string& error)
{
	files = ChatRequestFiles();
	// A model list needs no model yet.
	ChatEndpoint checked = endpoint;
	if (checked.models.empty())
		checked.models.push_back("-");
	std::string lines;
	if (!EndpointHeadLines(checked, ChatModelsUrl(endpoint), apiKey, false,
			lines, error)) {
		return false;
	}
	lines += "max-time = 60\n";
	return WriteRequestFiles(parentDirectory, lines, nullptr, files, error);
}


Command
ChatCurlCommand(const ChatRequestFiles& files)
{
	Command command;
	command.workingDirectory = files.directory;
	// "-q" must come first to keep curl from reading ~/.curlrc.
	command.arguments = { "curl", "-q", "-K", files.configPath };
	return command;
}


void
RemoveChatRequestFiles(const ChatRequestFiles& files)
{
	if (!files.configPath.empty())
		unlink(files.configPath.c_str());
	if (!files.bodyPath.empty())
		unlink(files.bodyPath.c_str());
	if (!files.directory.empty())
		rmdir(files.directory.c_str());
}


bool
ParseChatStatusLine(const std::string& line, int32_t& status)
{
	size_t markerLength = strlen(kChatStatusMarker);
	if (line.compare(0, markerLength, kChatStatusMarker) != 0)
		return false;

	std::string digits = line.substr(markerLength);
	if (!digits.empty() && digits.back() == '\r')
		digits.pop_back();
	if (digits.size() != 3)
		return false;
	for (char digit : digits) {
		if (digit < '0' || digit > '9')
			return false;
	}
	status = (int32_t)atoi(digits.c_str());
	return true;
}


// The text of an API error body: "<type>: <message>" of the Messages API's
// {"type":"error","error":{"type":"overloaded_error","message":"..."}},
// and of OpenAI's {"error":{"message":"...","type":"..."}}, where the
// "code" stands in for a missing type and the message alone is the text
// when there is neither; or the error itself when it is a string, as in
// {"error":"model not found"}.
static bool
ApiErrorText(const std::string& text, std::string& errorText)
{
	JsonValue value;
	std::string parseError;
	if (!ParseJson(text, value, parseError) || !value.IsObject())
		return false;
	const JsonValue* error = value.Find("error");
	if (error == nullptr)
		return false;
	if (error->IsString()) {
		errorText = error->AsString();
		return !errorText.empty();
	}

	std::string kind = error->StringAt("type");
	if (kind.empty())
		kind = error->StringAt("code");
	std::string message = error->StringAt("message");
	if (kind.empty() && message.empty())
		return false;
	if (kind.empty())
		errorText = message;
	else
		errorText = message.empty() ? kind : kind + ": " + message;
	return true;
}


std::string
ChatErrorText(int32_t status, const std::vector<std::string>& strayLines)
{
	std::string text;
	for (const std::string& line : strayLines) {
		if (ApiErrorText(line, text))
			return text;
	}

	// An error body that a proxy wrote over several lines.
	std::string joined;
	for (const std::string& line : strayLines)
		joined += line + "\n";
	if (strayLines.size() > 1 && ApiErrorText(joined, text))
		return text;

	for (const std::string& line : strayLines) {
		if (line.compare(0, 6, "curl: ") == 0)
			return line;
	}

	if (status > 0)
		return "HTTP " + std::to_string(status);
	return "The connection ended without a response.";
}


} // namespace HaikuCode
