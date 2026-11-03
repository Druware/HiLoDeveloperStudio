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


bool
WriteChatRequestFiles(const std::string& parentDirectory,
	const std::string& apiKey, const std::string& baseUrl, bool fallbackBeta,
	const std::string& body, ChatRequestFiles& files, std::string& error)
{
	files = ChatRequestFiles();

	std::string pattern = parentDirectory + "/chat-XXXXXX";
	std::string url = baseUrl.empty() ? kChatDefaultBaseUrl : baseUrl;
	if (url.back() == '/')
		url.pop_back();
	url += "/v1/messages";

	// The values that come from outside are checked before anything is
	// created. The body's path is the parent directory's followed by
	// characters that mkdtemp() chooses, none of them a control character.
	std::string quotedUrl;
	std::string quotedKey;
	std::string quotedParent;
	if (!QuoteConfigValue(url, quotedUrl)) {
		error = "the API URL contains a control character";
		return false;
	}
	if (!QuoteConfigValue("x-api-key: " + apiKey, quotedKey)) {
		error = "the API key contains a control character";
		return false;
	}
	if (!QuoteConfigValue(parentDirectory, quotedParent)) {
		error = "the directory for chat requests contains a control "
			"character";
		return false;
	}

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

	std::string bodyPath = directoryPath + "/request.json";
	std::string configPath = directoryPath + "/request.conf";
	std::string quotedVersion;
	std::string quotedBeta;
	std::string quotedBody;
	QuoteConfigValue(std::string("anthropic-version: ") + kChatApiVersion,
		quotedVersion);
	QuoteConfigValue(std::string("anthropic-beta: ") + kChatFallbackBeta,
		quotedBeta);
	QuoteConfigValue("@" + bodyPath, quotedBody);

	std::string config;
	config += "url = " + quotedUrl + "\n";
	config += "request = \"POST\"\n";
	config += "header = \"content-type: application/json\"\n";
	config += "header = " + quotedVersion + "\n";
	config += "header = " + quotedKey + "\n";
	if (fallbackBeta)
		config += "header = " + quotedBeta + "\n";
	config += "data-binary = " + quotedBody + "\n";
	config += "silent\n";
	config += "show-error\n";
	config += "no-buffer\n";
	config += "connect-timeout = 30\n";
	// Within double quotes curl reads "\n" as a line end, so the status gets
	// a line of its own even after a body without a final line end.
	config += std::string("write-out = \"\\n") + kChatStatusMarker
		+ "%{http_code}\\n\"\n";

	if (!WritePrivateFile(bodyPath, body, error)) {
		rmdir(directoryPath.c_str());
		return false;
	}
	if (!WritePrivateFile(configPath, config, error)) {
		unlink(bodyPath.c_str());
		rmdir(directoryPath.c_str());
		return false;
	}

	files.directory = directoryPath;
	files.configPath = configPath;
	files.bodyPath = bodyPath;
	return true;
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


// The "<type>: <message>" of an API error body, as in
// {"type":"error","error":{"type":"overloaded_error","message":"..."}}.
static bool
ApiErrorText(const std::string& text, std::string& errorText)
{
	JsonValue value;
	std::string parseError;
	if (!ParseJson(text, value, parseError)
		|| value.StringAt("type") != "error")
		return false;
	const JsonValue* error = value.Find("error");
	if (error == nullptr || error->StringAt("type").empty())
		return false;

	errorText = error->StringAt("type");
	std::string message = error->StringAt("message");
	if (!message.empty())
		errorText += ": " + message;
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
