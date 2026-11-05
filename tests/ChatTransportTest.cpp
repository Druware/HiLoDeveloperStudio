/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatTransportTest.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <dirent.h>
#include <iostream>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatTransport.h"
#include "ProcessRunner.h"
#include "SseParser.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char* kRequestBody =
	"{\"model\":\"claude-opus-5-5\",\"max_tokens\":64000,\"stream\":true,"
	"\"messages\":[{\"role\":\"user\",\"content\":\"Hello\"}]}";

// What the config holds after the URL line, up to the data-binary line,
// for the key "sk-ant-test" with the fallback beta.
static const char* kHeaderLines =
	"request = \"POST\"\n"
	"header = \"content-type: application/json\"\n"
	"header = \"anthropic-version: 2026-10-21\"\n"
	"header = \"x-api-key: sk-ant-test\"\n"
	"header = \"anthropic-beta: server-side-fallback-2026-07-01\"\n";

// What the config holds after the data-binary line.
static const char* kTrailingLines =
	"silent\n"
	"show-error\n"
	"no-buffer\n"
	"connect-timeout = 30\n"
	"write-out = \"\\nx-haikucode-http-status: %{http_code}\\n\"\n";


// The permission bits of path, or -1 when it does not exist.
static int
Mode(const std::string& path)
{
	struct stat status;
	if (stat(path.c_str(), &status) != 0)
		return -1;
	return (int)(status.st_mode & 0777);
}


static bool
Exists(const std::string& path)
{
	struct stat status;
	return lstat(path.c_str(), &status) == 0;
}


// The number of entries of directory other than "." and "..".
static int32_t
EntryCount(const std::string& directory)
{
	DIR* dir = opendir(directory.c_str());
	if (dir == nullptr)
		return -1;
	int32_t count = 0;
	while (struct dirent* entry = readdir(dir)) {
		std::string name = entry->d_name;
		if (name != "." && name != "..")
			count++;
	}
	closedir(dir);
	return count;
}


static std::string
Lowercase(std::string text)
{
	for (char& character : text) {
		if (character >= 'A' && character <= 'Z')
			character += 'a' - 'A';
	}
	return text;
}


static std::string
FindOnPath(const char* name)
{
	const char* path = getenv("PATH");
	if (path == nullptr)
		return std::string();

	std::string directories = path;
	size_t start = 0;
	while (start <= directories.size()) {
		size_t end = directories.find(':', start);
		if (end == std::string::npos)
			end = directories.size();
		std::string directory = directories.substr(start, end - start);
		std::string candidate = (directory.empty() ? "." : directory) + "/"
			+ name;
		if (access(candidate.c_str(), X_OK) == 0)
			return candidate;
		start = end + 1;
	}
	return std::string();
}


// Hands the lines read by a Wait() thread to the test thread.
class LineQueue {
public:
	LineQueue()
		:
		fClosed(false)
	{
	}

	void Push(const std::string& line)
	{
		std::lock_guard<std::mutex> lock(fLock);
		fLines.push_back(line);
		fCondition.notify_one();
	}

	void Close()
	{
		std::lock_guard<std::mutex> lock(fLock);
		fClosed = true;
		fCondition.notify_one();
	}

	// False when the deadline passed or no more lines will come.
	bool Pop(std::string& line,
		std::chrono::steady_clock::time_point deadline)
	{
		std::unique_lock<std::mutex> lock(fLock);
		fCondition.wait_until(lock, deadline, [this] {
			return !fLines.empty() || fClosed;
		});
		if (fLines.empty())
			return false;
		line = fLines.front();
		fLines.pop_front();
		return true;
	}

	// Whether every line was taken and no more will come.
	bool IsDone()
	{
		std::lock_guard<std::mutex> lock(fLock);
		return fClosed && fLines.empty();
	}

private:
	std::mutex			fLock;
	std::condition_variable fCondition;
	std::deque<std::string> fLines;
	bool				fClosed;
};


// tools/mock-claude-server.py run through ProcessRunner, its output read on
// a thread. Stopping it, which the destructor does too, kills it and joins
// the thread, so that a failed assertion does not leave either behind.
class MockServer {
public:
	MockServer()
		:
		fPort(0)
	{
	}

	~MockServer()
	{
		Stop();
	}

	// Starts the server on any free port with the given arguments and
	// waits until it listens.
	bool Start(const std::string& python,
		const std::vector<std::string>& arguments, std::string& error)
	{
		Command command;
		command.workingDirectory = SourceDirectory();
		command.arguments = { python, "tools/mock-claude-server.py",
			"--port", "0" };
		command.arguments.insert(command.arguments.end(), arguments.begin(),
			arguments.end());
		if (!fRunner.Start(command, error))
			return false;
		fReader = std::thread([this] {
			fRunner.Wait([this](const std::string& line) {
				fQueue.Push(line);
			});
			fQueue.Close();
		});

		const std::string prefix = "listening on ";
		std::chrono::steady_clock::time_point deadline
			= std::chrono::steady_clock::now() + std::chrono::seconds(20);
		std::string line;
		while (fQueue.Pop(line, deadline)) {
			fOutput += line + "\n";
			if (line.compare(0, prefix.size(), prefix) == 0) {
				fPort = atoi(line.c_str() + prefix.size());
				return fPort > 0;
			}
		}
		error = "the mock server did not start: " + fOutput;
		return false;
	}

	void Stop()
	{
		if (!fReader.joinable())
			return;
		fRunner.Kill();
		std::chrono::steady_clock::time_point deadline
			= std::chrono::steady_clock::now() + std::chrono::seconds(10);
		std::string line;
		while (fQueue.Pop(line, deadline))
			fOutput += line + "\n";
		if (!fQueue.IsDone())
			fRunner.KillHard();
		fReader.join();
	}

	std::string BaseUrl() const
	{
		return "http://127.0.0.1:" + std::to_string(fPort);
	}

	// What the server printed so far: the listening line and the log.
	const std::string& Output() const
	{
		return fOutput;
	}

private:
	ProcessRunner		fRunner;
	std::thread			fReader;
	LineQueue			fQueue;
	std::string			fOutput;
	int32_t				fPort;
};


// The outcome of one request made with curl.
struct CurlRun {
	bool			finished = false;
	int				exitCode = -1;
	int32_t			status = -1;
	std::string		output;
	std::vector<SseEvent> events;
	std::vector<std::string> strayLines;
};


// Runs curl with the request files, feeding each line of its output to
// ParseChatStatusLine() or else to an SseParser, and removes the files
// again.
static CurlRun
RunCurlWithFiles(const ChatRequestFiles& files, std::string& error)
{
	CurlRun run;
	ProcessRunner runner;
	if (!runner.Start(ChatCurlCommand(files), error)) {
		RemoveChatRequestFiles(files);
		return run;
	}
	LineQueue queue;
	std::thread reader([&runner, &queue, &run] {
		run.exitCode = runner.Wait([&queue](const std::string& line) {
			queue.Push(line);
		});
		queue.Close();
	});

	SseParser parser;
	std::chrono::steady_clock::time_point deadline
		= std::chrono::steady_clock::now() + std::chrono::seconds(60);
	std::string line;
	while (queue.Pop(line, deadline)) {
		run.output += line + "\n";
		if (!ParseChatStatusLine(line, run.status))
			parser.AddLine(line);
	}
	run.finished = queue.IsDone();
	if (!run.finished)
		runner.KillHard();
	reader.join();
	RemoveChatRequestFiles(files);

	parser.Finish();
	SseEvent event;
	while (parser.NextEvent(event))
		run.events.push_back(event);
	run.strayLines = parser.StrayLines();
	if (!run.finished)
		error = "curl did not finish: " + run.output;
	return run;
}


// Writes the request files for body and runs curl with them.
static CurlRun
RunCurl(const std::string& parentDirectory, const std::string& apiKey,
	const std::string& baseUrl, bool fallbackBeta, std::string& error)
{
	ChatRequestFiles files;
	if (!WriteChatRequestFiles(parentDirectory, apiKey, baseUrl,
			fallbackBeta, kRequestBody, files, error))
		return CurlRun();
	return RunCurlWithFiles(files, error);
}


// An endpoint of the mock server, without a key.
static ChatEndpoint
MockEndpoint(const std::string& baseUrl)
{
	ChatEndpoint endpoint;
	endpoint.id = "mock";
	endpoint.name = "Mock";
	endpoint.baseUrl = baseUrl;
	endpoint.auth = ChatEndpointAuth::None;
	endpoint.models = { "mock-model" };
	return endpoint;
}


static std::string
EventNames(const std::vector<SseEvent>& events)
{
	std::string names;
	for (const SseEvent& event : events)
		names += (names.empty() ? "" : " ") + event.event;
	return names;
}


ChatTransportTest::ChatTransportTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatTransportTest::TestWritesFiles()
{
	std::string parent = FreshDirectory("ChatTransportWrites");
	CPPUNIT_ASSERT(!parent.empty());

	// A umask that would leave the files read-only and the directory
	// without write permission shows that the modes are set explicitly.
	ChatRequestFiles files;
	std::string error;
	mode_t mask = umask(0277);
	bool written = WriteChatRequestFiles(parent, "sk-ant-test",
		"https://api.anthropic.com/", true, kRequestBody, files, error);
	umask(mask);
	CPPUNIT_ASSERT_MESSAGE(error, written);

	std::string prefix = parent + "/chat-";
	CPPUNIT_ASSERT_EQUAL(prefix, files.directory.substr(0, prefix.size()));
	CPPUNIT_ASSERT_EQUAL(prefix.size() + 6, files.directory.size());
	CPPUNIT_ASSERT_EQUAL(files.directory + "/request.conf", files.configPath);
	CPPUNIT_ASSERT_EQUAL(files.directory + "/request.json", files.bodyPath);

	CPPUNIT_ASSERT_EQUAL(
		"url = \"https://api.anthropic.com/v1/messages\"\n"
		+ std::string(kHeaderLines)
		+ "data-binary = \"@" + files.bodyPath + "\"\n"
		+ kTrailingLines, ReadTextFile(files.configPath));
	CPPUNIT_ASSERT_EQUAL(std::string(kRequestBody),
		ReadTextFile(files.bodyPath));

	CPPUNIT_ASSERT_EQUAL(0600, Mode(files.configPath));
	CPPUNIT_ASSERT_EQUAL(0600, Mode(files.bodyPath));
	CPPUNIT_ASSERT_EQUAL(0700, Mode(files.directory));
	CPPUNIT_ASSERT_EQUAL((int32_t)2, EntryCount(files.directory));

	// The key is in the config file only, never in the command line, and
	// "-q" comes first, so that ~/.curlrc is not read.
	Command command = ChatCurlCommand(files);
	CPPUNIT_ASSERT_EQUAL(files.directory, command.workingDirectory);
	CPPUNIT_ASSERT_EQUAL((size_t)4, command.arguments.size());
	CPPUNIT_ASSERT_EQUAL(std::string("curl"), command.arguments[0]);
	CPPUNIT_ASSERT_EQUAL(std::string("-q"), command.arguments[1]);
	CPPUNIT_ASSERT_EQUAL(std::string("-K"), command.arguments[2]);
	CPPUNIT_ASSERT_EQUAL(files.configPath, command.arguments[3]);
	for (const std::string& argument : command.arguments)
		CPPUNIT_ASSERT(!Contains(argument, "sk-ant-test"));

	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, EntryCount(parent));
}


void
ChatTransportTest::TestNoFallbackBeta()
{
	std::string parent = FreshDirectory("ChatTransportNoBeta");
	CPPUNIT_ASSERT(!parent.empty());

	ChatRequestFiles files;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, WriteChatRequestFiles(parent, "sk-ant-test",
		"http://127.0.0.1:8080", false, kRequestBody, files, error));
	std::string config = ReadTextFile(files.configPath);
	RemoveChatRequestFiles(files);

	CPPUNIT_ASSERT_EQUAL(
		"url = \"http://127.0.0.1:8080/v1/messages\"\n"
		"request = \"POST\"\n"
		"header = \"content-type: application/json\"\n"
		"header = \"anthropic-version: 2026-10-21\"\n"
		"header = \"x-api-key: sk-ant-test\"\n"
		"data-binary = \"@" + files.bodyPath + "\"\n"
		+ kTrailingLines, config);

	// An empty base URL stands for the API's own.
	CPPUNIT_ASSERT_MESSAGE(error, WriteChatRequestFiles(parent, "sk-ant-test",
		"", false, kRequestBody, files, error));
	config = ReadTextFile(files.configPath);
	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT_MESSAGE(config, config.find(
		"url = \"https://api.anthropic.com/v1/messages\"\n") == 0);
	CPPUNIT_ASSERT(!Contains(config, "anthropic-beta"));
}


void
ChatTransportTest::TestQuotingInValues()
{
	// '"' and '\\' are escaped, in the key and in the body's path.
	std::string parent = FreshDirectory(
		"ChatTransportQuoting/a \"quoted\" back\\slash");
	CPPUNIT_ASSERT(!parent.empty());

	ChatRequestFiles files;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, WriteChatRequestFiles(parent,
		"key\"with\\both", "https://example.com/proxy/", false, "{}", files,
		error));
	std::string config = ReadTextFile(files.configPath);
	CPPUNIT_ASSERT_EQUAL(std::string("{}"), ReadTextFile(files.bodyPath));
	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT_MESSAGE(config, Contains(config,
		"\nheader = \"x-api-key: key\\\"with\\\\both\"\n"));
	CPPUNIT_ASSERT_MESSAGE(config, Contains(config,
		"/a \\\"quoted\\\" back\\\\slash/chat-"));
	CPPUNIT_ASSERT_MESSAGE(config, Contains(config,
		"url = \"https://example.com/proxy/v1/messages\"\n"));

	// A line end in a value could add options: such a value is refused
	// before anything is created.
	files.directory = "stale";
	CPPUNIT_ASSERT(!WriteChatRequestFiles(parent, "key\nurl = \"x\"",
		"https://api.anthropic.com", false, "{}", files, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "API key"));
	CPPUNIT_ASSERT(files.directory.empty());
	CPPUNIT_ASSERT(!WriteChatRequestFiles(parent, "key",
		"https://api.anthropic.com\r", false, "{}", files, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "URL"));
	CPPUNIT_ASSERT_EQUAL((int32_t)0, EntryCount(parent));

	// So is a directory that does not exist.
	CPPUNIT_ASSERT(!WriteChatRequestFiles(parent + "/missing", "key", "",
		false, "{}", files, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, parent + "/missing"));
	CPPUNIT_ASSERT(files.configPath.empty());
	CPPUNIT_ASSERT_EQUAL((int32_t)0, EntryCount(parent));
}


void
ChatTransportTest::TestCompletionsFiles()
{
	std::string parent = FreshDirectory("ChatTransportCompletions");
	CPPUNIT_ASSERT(!parent.empty());

	ChatEndpoint endpoint;
	endpoint.id = "openrouter";
	endpoint.name = "OpenRouter";
	endpoint.baseUrl = "https://openrouter.ai/api/v1/";
	endpoint.models = { "some/model" };
	endpoint.headers = { "HTTP-Referer: https://www.haiku-os.org",
		"X-Title: Haiku\"Code" };
	endpoint.query = "a=b";

	ChatRequestFiles files;
	std::string error;
	mode_t mask = umask(0277);
	bool written = WriteCompletionsRequestFiles(parent, endpoint, "sk-or-x",
		"{}", files, error);
	umask(mask);
	CPPUNIT_ASSERT_MESSAGE(error, written);
	CPPUNIT_ASSERT_EQUAL(
		"url = \"https://openrouter.ai/api/v1/chat/completions?a=b\"\n"
		"request = \"POST\"\n"
		"header = \"content-type: application/json\"\n"
		"header = \"authorization: Bearer sk-or-x\"\n"
		"header = \"HTTP-Referer: https://www.haiku-os.org\"\n"
		"header = \"X-Title: Haiku\\\"Code\"\n"
		"data-binary = \"@" + files.bodyPath + "\"\n"
		+ kTrailingLines, ReadTextFile(files.configPath));
	CPPUNIT_ASSERT_EQUAL(std::string("{}"), ReadTextFile(files.bodyPath));
	CPPUNIT_ASSERT_EQUAL(0600, Mode(files.configPath));
	CPPUNIT_ASSERT_EQUAL(0600, Mode(files.bodyPath));
	CPPUNIT_ASSERT_EQUAL(0700, Mode(files.directory));
	for (const std::string& argument : ChatCurlCommand(files).arguments)
		CPPUNIT_ASSERT(!Contains(argument, "sk-or-x"));
	RemoveChatRequestFiles(files);

	// A key in a header of its own, and none at all.
	endpoint.headers.clear();
	endpoint.query.clear();
	endpoint.auth = ChatEndpointAuth::Header;
	endpoint.authHeader = "api-key";
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompletionsRequestFiles(parent,
		endpoint, "azure-key", "{}", files, error));
	std::string config = ReadTextFile(files.configPath);
	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT_MESSAGE(config,
		Contains(config, "\nheader = \"api-key: azure-key\"\n"));
	CPPUNIT_ASSERT_MESSAGE(config, !Contains(config, "authorization"));

	endpoint.auth = ChatEndpointAuth::None;
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompletionsRequestFiles(parent,
		endpoint, "unused", "{}", files, error));
	config = ReadTextFile(files.configPath);
	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT_MESSAGE(config, !Contains(config, "unused"));
	CPPUNIT_ASSERT_MESSAGE(config, !Contains(config, "api-key"));

	// Refused before anything is created: a missing key, a key with a
	// line end, an endpoint that is not valid.
	endpoint.auth = ChatEndpointAuth::Bearer;
	CPPUNIT_ASSERT(!WriteCompletionsRequestFiles(parent, endpoint, "", "{}",
		files, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "API key"));
	CPPUNIT_ASSERT(!WriteCompletionsRequestFiles(parent, endpoint,
		"key\nurl = \"x\"", "{}", files, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "API key"));
	endpoint.baseUrl = "http://example.com/v1";
	CPPUNIT_ASSERT(!WriteCompletionsRequestFiles(parent, endpoint, "key",
		"{}", files, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "https"));
	CPPUNIT_ASSERT(files.directory.empty());
	CPPUNIT_ASSERT_EQUAL((int32_t)0, EntryCount(parent));
}


void
ChatTransportTest::TestModelsFiles()
{
	std::string parent = FreshDirectory("ChatTransportModels");
	CPPUNIT_ASSERT(!parent.empty());

	// An endpoint without models yet may list them.
	ChatEndpoint endpoint = MockEndpoint("https://api.openai.com/v1");
	endpoint.auth = ChatEndpointAuth::Bearer;
	endpoint.models.clear();
	ChatRequestFiles files;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, WriteModelsRequestFiles(parent, endpoint,
		"sk-test", files, error));
	CPPUNIT_ASSERT(files.bodyPath.empty());
	CPPUNIT_ASSERT_EQUAL(
		std::string("url = \"https://api.openai.com/v1/models\"\n"
		"request = \"GET\"\n"
		"header = \"authorization: Bearer sk-test\"\n"
		"max-time = 60\n") + kTrailingLines,
		ReadTextFile(files.configPath));
	CPPUNIT_ASSERT_EQUAL((int32_t)1, EntryCount(files.directory));
	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, EntryCount(parent));
}


void
ChatTransportTest::TestOpenAiErrorTexts()
{
	CPPUNIT_ASSERT_EQUAL(std::string("invalid_request_error: Incorrect API "
		"key provided"), ChatErrorText(401, { "{\"error\":{\"message\":"
		"\"Incorrect API key provided\",\"type\":\"invalid_request_error\","
		"\"param\":null,\"code\":\"invalid_api_key\"}}" }));
	// GitHub's form, with a code but no type, written over several lines.
	CPPUNIT_ASSERT_EQUAL(std::string("unauthorized: Bad credentials"),
		ChatErrorText(401, { "{", "  \"error\": {",
			"    \"code\": \"unauthorized\",",
			"    \"message\": \"Bad credentials\"", "  }", "}" }));
	// A message alone, and Ollama's string.
	CPPUNIT_ASSERT_EQUAL(std::string("The model is overloaded"),
		ChatErrorText(503, { "{\"error\":{\"message\":"
			"\"The model is overloaded\",\"code\":503}}" }));
	CPPUNIT_ASSERT_EQUAL(std::string("model \"x\" not found"),
		ChatErrorText(404, { "{\"error\":\"model \\\"x\\\" not found\"}" }));
	// An error object with nothing in it says nothing.
	CPPUNIT_ASSERT_EQUAL(std::string("HTTP 500"),
		ChatErrorText(500, { "{\"error\":{}}" }));
}


void
ChatTransportTest::TestCompletionsWithCurl()
{
	std::string python = FindOnPath("python3");
	if (python.empty())
		python = FindOnPath("python3.10");
	if (FindOnPath("curl").empty() || python.empty()) {
		std::cout << "note: curl or python3 is not on the PATH, skipping "
			"the Chat Completions transport integration test" << std::endl;
		return;
	}

	std::string directory = FreshDirectory("ChatTransportCompletionsCurl");
	CPPUNIT_ASSERT(!directory.empty());
	std::string record = directory + "/record";
	std::string error;

	MockServer server;
	CPPUNIT_ASSERT_MESSAGE(error, server.Start(python, { "--fixture",
		"tests/fixtures/chat/openai-text-reply.sse", "--record", record },
		error));
	ChatEndpoint endpoint = MockEndpoint(server.BaseUrl() + "/v1");
	endpoint.auth = ChatEndpointAuth::Bearer;
	endpoint.headers = { "X-Title: HaikuCode" };

	// A stream.
	ChatRequestFiles files;
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompletionsRequestFiles(directory,
		endpoint, "test-key", kRequestBody, files, error));
	CurlRun run = RunCurlWithFiles(files, error);
	CPPUNIT_ASSERT_MESSAGE(error, run.finished);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, 0, run.exitCode);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (int32_t)200, run.status);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (size_t)6, run.events.size());
	CPPUNIT_ASSERT_EQUAL(std::string("[DONE]"), run.events.back().data);
	CPPUNIT_ASSERT_MESSAGE(run.output, run.strayLines.empty());
	CPPUNIT_ASSERT_EQUAL(std::string(kRequestBody),
		ReadTextFile(record + "/request-1.json"));
	std::string headers = Lowercase(ReadTextFile(record + "/headers-1.txt"));
	CPPUNIT_ASSERT_MESSAGE(headers,
		Contains(headers, "authorization: bearer test-key\n"));
	CPPUNIT_ASSERT_MESSAGE(headers, Contains(headers, "x-title: haikucode\n"));
	CPPUNIT_ASSERT_MESSAGE(headers, !Contains(headers, "anthropic"));

	// The model list.
	CPPUNIT_ASSERT_MESSAGE(error, WriteModelsRequestFiles(directory,
		endpoint, "test-key", files, error));
	run = RunCurlWithFiles(files, error);
	CPPUNIT_ASSERT_MESSAGE(error, run.finished);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (int32_t)200, run.status);
	std::string body;
	for (const std::string& line : run.strayLines)
		body += line;
	std::vector<std::string> models;
	CPPUNIT_ASSERT_MESSAGE(error + ": " + body,
		ParseChatModelList(body, models, error));
	CPPUNIT_ASSERT(models == std::vector<std::string>(
		{ "mock-model", "mock-model-mini" }));

	// Without a key the mock answers as OpenAI does.
	endpoint.auth = ChatEndpointAuth::None;
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompletionsRequestFiles(directory,
		endpoint, "", kRequestBody, files, error));
	run = RunCurlWithFiles(files, error);
	CPPUNIT_ASSERT_MESSAGE(error, run.finished);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (int32_t)401, run.status);
	CPPUNIT_ASSERT_EQUAL(std::string("invalid_request_error: missing "
		"Authorization header"), ChatErrorText(run.status, run.strayLines));
	server.Stop();

	CPPUNIT_ASSERT_EQUAL((int32_t)1, EntryCount(directory));
}


void
ChatTransportTest::TestStatusLine()
{
	int32_t status = -7;
	CPPUNIT_ASSERT(ParseChatStatusLine("x-haikucode-http-status: 200",
		status));
	CPPUNIT_ASSERT_EQUAL((int32_t)200, status);
	CPPUNIT_ASSERT(ParseChatStatusLine("x-haikucode-http-status: 401\r",
		status));
	CPPUNIT_ASSERT_EQUAL((int32_t)401, status);
	CPPUNIT_ASSERT(ParseChatStatusLine(std::string(kChatStatusMarker)
		+ "000", status));
	CPPUNIT_ASSERT_EQUAL((int32_t)0, status);

	status = -7;
	const char* others[] = {
		"x-haikucode-http-status: ",
		"x-haikucode-http-status: 20",
		"x-haikucode-http-status: 2000",
		"x-haikucode-http-status: 20x",
		"x-haikucode-http-status:200",
		" x-haikucode-http-status: 200",
		"data: x-haikucode-http-status: 200",
		"",
		"event: message_stop"
	};
	for (const char* line : others) {
		CPPUNIT_ASSERT_MESSAGE(line, !ParseChatStatusLine(line, status));
		CPPUNIT_ASSERT_EQUAL((int32_t)-7, status);
	}
}


void
ChatTransportTest::TestErrorTexts()
{
	std::string authentication = "{\"type\":\"error\",\"error\":{\"type\":"
		"\"authentication_error\",\"message\":\"invalid x-api-key\"},"
		"\"request_id\":\"req_011CVxm8\"}";
	CPPUNIT_ASSERT_EQUAL(std::string("authentication_error: invalid x-api-key"),
		ChatErrorText(401, { authentication }));

	// An API error body wins over curl's message.
	std::string curlLine = "curl: (6) Could not resolve host: "
		"api.anthropic.com";
	CPPUNIT_ASSERT_EQUAL(std::string("authentication_error: invalid x-api-key"),
		ChatErrorText(401, { curlLine, authentication }));
	CPPUNIT_ASSERT_EQUAL(curlLine, ChatErrorText(0, { "", curlLine }));

	// A body written over several lines, and one without a message.
	CPPUNIT_ASSERT_EQUAL(std::string("overloaded_error: Overloaded"),
		ChatErrorText(529, { "{", "  \"type\": \"error\",",
			"  \"error\": {\"type\": \"overloaded_error\", "
			"\"message\": \"Overloaded\"}", "}" }));
	CPPUNIT_ASSERT_EQUAL(std::string("api_error"), ChatErrorText(500,
		{ "{\"type\":\"error\",\"error\":{\"type\":\"api_error\"}}" }));

	// Otherwise the status, or that there was none.
	CPPUNIT_ASSERT_EQUAL(std::string("HTTP 502"), ChatErrorText(502,
		{ "<html>", "<title>502 Bad Gateway</title>", "</html>" }));
	CPPUNIT_ASSERT_EQUAL(std::string("HTTP 200"),
		ChatErrorText(200, { "{\"type\":\"message\"}" }));
	CPPUNIT_ASSERT_EQUAL(std::string("The connection ended without a "
		"response."), ChatErrorText(0, {}));
	CPPUNIT_ASSERT_EQUAL(std::string("The connection ended without a "
		"response."), ChatErrorText(-1, { "garbage" }));
}


void
ChatTransportTest::TestRemoveFiles()
{
	std::string parent = FreshDirectory("ChatTransportRemove");
	CPPUNIT_ASSERT(!parent.empty());

	ChatRequestFiles files;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, WriteChatRequestFiles(parent, "sk-ant-test",
		"", true, kRequestBody, files, error));
	CPPUNIT_ASSERT(Exists(files.configPath));
	CPPUNIT_ASSERT(Exists(files.bodyPath));

	RemoveChatRequestFiles(files);
	CPPUNIT_ASSERT(!Exists(files.configPath));
	CPPUNIT_ASSERT(!Exists(files.bodyPath));
	CPPUNIT_ASSERT(!Exists(files.directory));
	CPPUNIT_ASSERT_EQUAL((int32_t)0, EntryCount(parent));

	// Removing them again, or nothing, is harmless.
	RemoveChatRequestFiles(files);
	RemoveChatRequestFiles(ChatRequestFiles());
	CPPUNIT_ASSERT(Exists(parent));
}


void
ChatTransportTest::TestWithCurl()
{
	std::string python = FindOnPath("python3");
	if (python.empty())
		python = FindOnPath("python3.10");
	if (FindOnPath("curl").empty() || python.empty()) {
		// Not indented, so that the runner's reader does not take it for a
		// failure detail of the test before.
		std::cout << "note: curl or python3 is not on the PATH, skipping "
			"the chat transport integration test" << std::endl;
		return;
	}

	std::string directory = FreshDirectory("ChatTransportCurl");
	CPPUNIT_ASSERT(!directory.empty());
	std::string record = directory + "/record";
	std::string error;

	// A stream, from a mock that records the request.
	MockServer server;
	CPPUNIT_ASSERT_MESSAGE(error, server.Start(python, { "--fixture",
		"tests/fixtures/chat/transport-reply.sse", "--record", record },
		error));
	CurlRun run = RunCurl(directory, "test-key", server.BaseUrl(), true,
		error);
	CPPUNIT_ASSERT_MESSAGE(error, run.finished);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, 0, run.exitCode);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (int32_t)200, run.status);
	CPPUNIT_ASSERT_EQUAL(std::string("message_start content_block_start "
		"content_block_delta content_block_delta content_block_stop "
		"message_delta message_stop"), EventNames(run.events));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"content_block_delta\","
		"\"index\":0,\"delta\":{\"type\":\"text_delta\",\"text\":\"Hello\"}}"),
		run.events[2].data);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"type\":\"content_block_delta\","
		"\"index\":0,\"delta\":{\"type\":\"text_delta\","
		"\"text\":\" from the mock server.\"}}"), run.events[3].data);
	CPPUNIT_ASSERT_MESSAGE(run.output, run.strayLines.empty());

	CPPUNIT_ASSERT_EQUAL(std::string(kRequestBody),
		ReadTextFile(record + "/request-1.json"));
	std::string headers = Lowercase(ReadTextFile(record + "/headers-1.txt"));
	CPPUNIT_ASSERT_MESSAGE(headers,
		Contains(headers, "content-type: application/json\n"));
	CPPUNIT_ASSERT_MESSAGE(headers,
		Contains(headers, "anthropic-version: 2026-10-21\n"));
	CPPUNIT_ASSERT_MESSAGE(headers,
		Contains(headers, "x-api-key: test-key\n"));
	CPPUNIT_ASSERT_MESSAGE(headers, Contains(headers,
		"anthropic-beta: server-side-fallback-2026-07-01\n"));

	// Without a key curl sends no x-api-key header, which the mock refuses.
	run = RunCurl(directory, "", server.BaseUrl(), false, error);
	CPPUNIT_ASSERT_MESSAGE(error, run.finished);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (int32_t)401, run.status);
	CPPUNIT_ASSERT(run.events.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("authentication_error: missing "
		"x-api-key header"), ChatErrorText(run.status, run.strayLines));
	headers = Lowercase(ReadTextFile(record + "/headers-2.txt"));
	CPPUNIT_ASSERT_MESSAGE(headers, !Contains(headers, "x-api-key"));
	CPPUNIT_ASSERT_MESSAGE(headers, !Contains(headers, "anthropic-beta"));
	server.Stop();

	// An error status, from a mock that sends the fixture as the body.
	MockServer failing;
	CPPUNIT_ASSERT_MESSAGE(error, failing.Start(python, { "--status", "401",
		"--fixture", "tests/fixtures/chat/auth-error.json" }, error));
	run = RunCurl(directory, "test-key", failing.BaseUrl(), true, error);
	CPPUNIT_ASSERT_MESSAGE(error, run.finished);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, 0, run.exitCode);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(run.output, (int32_t)401, run.status);
	CPPUNIT_ASSERT(run.events.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("authentication_error: missing "
		"x-api-key header"), ChatErrorText(run.status, run.strayLines));
	failing.Stop();

	// The request files are gone; only the record directory is left.
	CPPUNIT_ASSERT_EQUAL((int32_t)1, EntryCount(directory));
	CPPUNIT_ASSERT(Exists(record));
}


CppUnit::Test*
ChatTransportTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatTransportTest");
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>("WritesFiles",
		&ChatTransportTest::TestWritesFiles));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>(
		"NoFallbackBeta", &ChatTransportTest::TestNoFallbackBeta));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>(
		"QuotingInValues", &ChatTransportTest::TestQuotingInValues));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>(
		"CompletionsFiles", &ChatTransportTest::TestCompletionsFiles));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>("ModelsFiles",
		&ChatTransportTest::TestModelsFiles));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>(
		"OpenAiErrorTexts", &ChatTransportTest::TestOpenAiErrorTexts));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>(
		"CompletionsWithCurl", &ChatTransportTest::TestCompletionsWithCurl));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>("StatusLine",
		&ChatTransportTest::TestStatusLine));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>("ErrorTexts",
		&ChatTransportTest::TestErrorTexts));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>("RemoveFiles",
		&ChatTransportTest::TestRemoveFiles));
	suite->addTest(new CppUnit::TestCaller<ChatTransportTest>("WithCurl",
		&ChatTransportTest::TestWithCurl));
	return suite;
}
