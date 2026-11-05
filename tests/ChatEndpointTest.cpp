/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatEndpointTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatEndpoint.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


// A valid endpoint to change one thing of.
static ChatEndpoint
SampleEndpoint()
{
	ChatEndpoint endpoint;
	endpoint.id = "sample";
	endpoint.name = "Sample";
	endpoint.baseUrl = "https://api.example.com/v1";
	endpoint.keyVariable = "SAMPLE_API_KEY";
	endpoint.models = { "model-a", "model-b" };
	return endpoint;
}


// Whether endpoint is refused with an error that contains part.
static bool
Refused(const ChatEndpoint& endpoint, const std::string& part)
{
	std::string error;
	if (ValidateChatEndpoint(endpoint, error))
		return false;
	return Contains(error, part);
}


ChatEndpointTest::ChatEndpointTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatEndpointTest::TestValidate()
{
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(SampleEndpoint(),
		error));

	ChatEndpoint endpoint = SampleEndpoint();
	endpoint.name = " \t";
	CPPUNIT_ASSERT(Refused(endpoint, "name"));
	endpoint.name = "Two\nlines";
	CPPUNIT_ASSERT(Refused(endpoint, "name"));

	endpoint = SampleEndpoint();
	endpoint.models.clear();
	CPPUNIT_ASSERT(Refused(endpoint, "model"));
	endpoint.models = { "ok", "" };
	CPPUNIT_ASSERT(Refused(endpoint, "model"));
	endpoint.models = { "bad\x01" };
	CPPUNIT_ASSERT(Refused(endpoint, "model"));

	// The key's header and variable.
	endpoint = SampleEndpoint();
	endpoint.auth = ChatEndpointAuth::Header;
	endpoint.authHeader = "api-key";
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(endpoint, error));
	endpoint.authHeader = "";
	CPPUNIT_ASSERT(Refused(endpoint, "header"));
	endpoint.authHeader = "api key";
	CPPUNIT_ASSERT(Refused(endpoint, "header"));
	endpoint.authHeader = "Content-Type";
	CPPUNIT_ASSERT(Refused(endpoint, "Content-Type"));
	endpoint = SampleEndpoint();
	endpoint.keyVariable = "1KEY";
	CPPUNIT_ASSERT(Refused(endpoint, "variable"));
	endpoint.keyVariable = "MY-KEY";
	CPPUNIT_ASSERT(Refused(endpoint, "variable"));
	endpoint.keyVariable = "";
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(endpoint, error));

	// Headers of their own, but not the ones HaikuCode sets.
	endpoint = SampleEndpoint();
	endpoint.headers = { "HTTP-Referer: https://haiku-os.org",
		"X-Title:HaikuCode" };
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(endpoint, error));
	endpoint.headers = { "no colon" };
	CPPUNIT_ASSERT(Refused(endpoint, "Name: value"));
	endpoint.headers = { "Bad Name: x" };
	CPPUNIT_ASSERT(Refused(endpoint, "Name: value"));
	endpoint.headers = { "X-Ok: a\r\nX-Injected: b" };
	CPPUNIT_ASSERT(Refused(endpoint, "Name: value"));
	endpoint.headers = { "content-type: text/plain" };
	CPPUNIT_ASSERT(Refused(endpoint, "set by HaikuCode"));
	endpoint.headers = { "Authorization: Basic eA==" };
	CPPUNIT_ASSERT(Refused(endpoint, "set by HaikuCode"));
	// Without a key of its own, an endpoint may send any authorization.
	endpoint.auth = ChatEndpointAuth::None;
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(endpoint, error));
	endpoint.auth = ChatEndpointAuth::Header;
	endpoint.authHeader = "api-key";
	endpoint.headers = { "API-Key: other" };
	CPPUNIT_ASSERT(Refused(endpoint, "set by HaikuCode"));

	// The query and the token limit.
	endpoint = SampleEndpoint();
	endpoint.query = "api-version=2024-10-21";
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(endpoint, error));
	endpoint.query = "?a=b";
	CPPUNIT_ASSERT(Refused(endpoint, "query"));
	endpoint.query = "a=b c";
	CPPUNIT_ASSERT(Refused(endpoint, "query"));
	endpoint = SampleEndpoint();
	endpoint.maxTokens = 32000;
	CPPUNIT_ASSERT_MESSAGE(error, ValidateChatEndpoint(endpoint, error));
	endpoint.maxTokens = -1;
	CPPUNIT_ASSERT(Refused(endpoint, "token limit"));
}


void
ChatEndpointTest::TestValidateUrl()
{
	const char* accepted[] = {
		"https://api.openai.com/v1",
		"https://api.openai.com/v1/",
		"HTTPS://Example.COM:8443/openai",
		"http://localhost:11434/v1",
		"http://127.0.0.1:1234/v1",
		"http://127.10.0.2/v1",
		"http://[::1]:8080/v1",
		"https://[2001:db8::1]/v1",
		"http://192.168.68.68:11434/v1",
		"http://10.1.2.3/v1",
		"http://172.16.0.1/v1",
		"http://172.31.255.254/v1",
		"http://169.254.10.20/v1",
		"http://[fd12:3456::1]:11434/v1",
		"http://[FE80::1]/v1",
		"http://ollama.local:11434/v1",
		"http://gpu-box.home.arpa/v1"
	};
	for (const char* url : accepted) {
		ChatEndpoint endpoint = SampleEndpoint();
		endpoint.baseUrl = url;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(std::string(url) + ": " + error,
			ValidateChatEndpoint(endpoint, error));
	}

	const char* refused[] = {
		"",
		"api.openai.com/v1",
		"ftp://example.com/v1",
		"https://",
		"https:///v1",
		"https://user:secret@example.com/v1",
		"https://example.com/v1?key=x",
		"https://example.com/v1#part",
		"https://example.com:port/v1",
		"https://example.com/v 1",
		"https://example.com/v1\n",
		"http://example.com/v1",
		"http://localhost.example.com/v1",
		"http://127.0.0/v1",
		"http://128.0.0.1/v1",
		"http://[::2]/v1",
		"http://172.15.0.1/v1",
		"http://172.32.0.1/v1",
		"http://192.169.0.1/v1",
		"http://11.0.0.1/v1",
		"http://192.168.1.256/v1",
		"http://192.168.1.2.3/v1",
		"http://10.0.0.1.example.com/v1",
		"http://[fd::1]/v1",
		"http://[fec0::1]/v1",
		"http://local/v1",
		"http://evil.local.example.com/v1"
	};
	for (const char* url : refused) {
		ChatEndpoint endpoint = SampleEndpoint();
		endpoint.baseUrl = url;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(url, !ValidateChatEndpoint(endpoint, error));
		CPPUNIT_ASSERT_MESSAGE(url, Contains(error, "URL"));
	}
}


void
ChatEndpointTest::TestLocalUrl()
{
	CPPUNIT_ASSERT(IsLocalChatUrl("http://localhost:11434/v1"));
	CPPUNIT_ASSERT(IsLocalChatUrl("http://LOCALHOST"));
	CPPUNIT_ASSERT(IsLocalChatUrl("https://127.0.0.1/v1"));
	CPPUNIT_ASSERT(IsLocalChatUrl("http://[::1]:1234"));
	CPPUNIT_ASSERT(IsLocalChatUrl("http://192.168.68.68:11434/v1"));
	CPPUNIT_ASSERT(IsLocalChatUrl("http://Studio.Local:1234/v1"));
	CPPUNIT_ASSERT(!IsLocalChatUrl("http://8.8.8.8/v1"));
	CPPUNIT_ASSERT(!IsLocalChatUrl("https://api.openai.com/v1"));
	CPPUNIT_ASSERT(!IsLocalChatUrl("http://localhost.attacker.net/v1"));
	CPPUNIT_ASSERT(!IsLocalChatUrl("http://user@localhost/v1"));
	CPPUNIT_ASSERT(!IsLocalChatUrl("localhost:11434"));
	CPPUNIT_ASSERT(!IsLocalChatUrl(""));
}


void
ChatEndpointTest::TestPresets()
{
	const std::vector<ChatEndpoint>& presets = ChatEndpointPresets();
	CPPUNIT_ASSERT_EQUAL((size_t)6, presets.size());
	CPPUNIT_ASSERT_EQUAL(std::string("OpenAI"), presets[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("GitHub Models"), presets[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("https://models.github.ai/inference"),
		presets[1].baseUrl);
	CPPUNIT_ASSERT(presets[0].maxCompletionTokens);
	CPPUNIT_ASSERT(presets[3].auth == ChatEndpointAuth::None);

	// Each preset is valid once it has a model.
	for (ChatEndpoint preset : presets) {
		CPPUNIT_ASSERT(preset.id.empty());
		if (preset.models.empty())
			preset.models.push_back("some-model");
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(preset.name + ": " + error,
			ValidateChatEndpoint(preset, error));
	}
}


void
ChatEndpointTest::TestNewId()
{
	std::vector<ChatEndpoint> endpoints;
	CPPUNIT_ASSERT_EQUAL(std::string("github-models"),
		NewChatEndpointId("GitHub Models", endpoints));
	CPPUNIT_ASSERT_EQUAL(std::string("llama-cpp"),
		NewChatEndpointId(" llama.cpp ", endpoints));
	CPPUNIT_ASSERT_EQUAL(std::string("endpoint"),
		NewChatEndpointId("\xC3\x9C!!", endpoints));
	CPPUNIT_ASSERT_EQUAL(std::string(40, 'a'),
		NewChatEndpointId(std::string(50, 'A'), endpoints));
	CPPUNIT_ASSERT_EQUAL(std::string("a-b"),
		NewChatEndpointId("a" + std::string(39, '-') + "b", endpoints));
	// A cut at a separator drops it.
	CPPUNIT_ASSERT_EQUAL(std::string(39, 'a'),
		NewChatEndpointId(std::string(39, 'a') + " b", endpoints));

	ChatEndpoint taken = SampleEndpoint();
	taken.id = "ollama";
	endpoints.push_back(taken);
	taken.id = "ollama-2";
	endpoints.push_back(taken);
	CPPUNIT_ASSERT_EQUAL(std::string("ollama-3"),
		NewChatEndpointId("Ollama", endpoints));
	CPPUNIT_ASSERT(FindChatEndpoint(endpoints, "ollama-2") == &endpoints[1]);
	CPPUNIT_ASSERT(FindChatEndpoint(endpoints, "other") == nullptr);
}


void
ChatEndpointTest::TestUrls()
{
	ChatEndpoint endpoint = SampleEndpoint();
	CPPUNIT_ASSERT_EQUAL(std::string(
		"https://api.example.com/v1/chat/completions"),
		ChatCompletionsUrl(endpoint));
	CPPUNIT_ASSERT_EQUAL(std::string("https://api.example.com/v1/models"),
		ChatModelsUrl(endpoint));

	endpoint.baseUrl = "https://example.openai.azure.com/openai/v1//";
	endpoint.query = "api-version=preview";
	CPPUNIT_ASSERT_EQUAL(std::string("https://example.openai.azure.com/"
		"openai/v1/chat/completions?api-version=preview"),
		ChatCompletionsUrl(endpoint));
	CPPUNIT_ASSERT_EQUAL(std::string("https://example.openai.azure.com/"
		"openai/v1/models?api-version=preview"), ChatModelsUrl(endpoint));
}


void
ChatEndpointTest::TestJsonRoundTrip()
{
	std::vector<ChatEndpoint> endpoints;
	endpoints.push_back(SampleEndpoint());
	ChatEndpoint azure;
	azure.id = "azure";
	azure.name = "Azure \"OpenAI\"";
	azure.baseUrl = "https://example.openai.azure.com/openai/v1";
	azure.auth = ChatEndpointAuth::Header;
	azure.authHeader = "api-key";
	azure.models = { "gpt-deployment" };
	azure.headers = { "X-Trace: on" };
	azure.query = "api-version=preview";
	azure.maxTokens = 4096;
	azure.maxCompletionTokens = true;
	endpoints.push_back(azure);
	ChatEndpoint local;
	local.id = "ollama";
	local.name = "Ollama";
	local.baseUrl = "http://localhost:11434/v1";
	local.auth = ChatEndpointAuth::None;
	local.models = { "qwen3-coder" };
	endpoints.push_back(local);

	std::string json = ChatEndpointsToJson(endpoints);
	CPPUNIT_ASSERT_MESSAGE(json, Contains(json, "\"auth\":\"header\""));
	CPPUNIT_ASSERT_MESSAGE(json, Contains(json, "\"auth\":\"none\""));

	std::vector<ChatEndpoint> read;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ChatEndpointsFromJson(json, read, error));
	CPPUNIT_ASSERT_EQUAL((size_t)3, read.size());
	for (size_t i = 0; i < read.size(); i++) {
		const ChatEndpoint& a = endpoints[i];
		const ChatEndpoint& b = read[i];
		CPPUNIT_ASSERT_EQUAL(a.id, b.id);
		CPPUNIT_ASSERT_EQUAL(a.name, b.name);
		CPPUNIT_ASSERT_EQUAL(a.baseUrl, b.baseUrl);
		CPPUNIT_ASSERT(a.auth == b.auth);
		CPPUNIT_ASSERT_EQUAL(a.authHeader, b.authHeader);
		CPPUNIT_ASSERT_EQUAL(a.keyVariable, b.keyVariable);
		CPPUNIT_ASSERT(a.models == b.models);
		CPPUNIT_ASSERT(a.headers == b.headers);
		CPPUNIT_ASSERT_EQUAL(a.query, b.query);
		CPPUNIT_ASSERT_EQUAL(a.maxTokens, b.maxTokens);
		CPPUNIT_ASSERT_EQUAL(a.maxCompletionTokens, b.maxCompletionTokens);
	}
	CPPUNIT_ASSERT_EQUAL(json, ChatEndpointsToJson(read));

	// Nothing kept is an empty list.
	CPPUNIT_ASSERT(ChatEndpointsFromJson("", read, error));
	CPPUNIT_ASSERT(read.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("[]"),
		ChatEndpointsToJson(std::vector<ChatEndpoint>()));
}


void
ChatEndpointTest::TestJsonDropsInvalid()
{
	std::vector<ChatEndpoint> read;
	std::string error;
	CPPUNIT_ASSERT(!ChatEndpointsFromJson("{\"id\":\"x\"}", read, error));
	CPPUNIT_ASSERT(read.empty());
	CPPUNIT_ASSERT(!ChatEndpointsFromJson("[", read, error));

	// Of five entries only the first and the last are kept: one has no
	// id, one repeats an id, one is a plain http URL elsewhere, which
	// would send the key unencrypted.
	const char* text = "["
		"{\"id\":\"a\",\"name\":\"A\",\"base_url\":\"https://a.example/v1\","
			"\"models\":[\"m\"]},"
		"{\"name\":\"B\",\"base_url\":\"https://b.example/v1\","
			"\"models\":[\"m\"]},"
		"{\"id\":\"a\",\"name\":\"A2\",\"base_url\":\"https://a.example/v1\","
			"\"models\":[\"m\"]},"
		"{\"id\":\"c\",\"name\":\"C\",\"base_url\":\"http://c.example/v1\","
			"\"models\":[\"m\"]},"
		"\"not an object\","
		"{\"id\":\"d\",\"name\":\"D\","
			"\"base_url\":\"http://localhost:8080/v1\","
			"\"auth\":\"none\",\"models\":[\"m\",7]}"
	"]";
	CPPUNIT_ASSERT_MESSAGE(error, ChatEndpointsFromJson(text, read, error));
	CPPUNIT_ASSERT_EQUAL((size_t)2, read.size());
	CPPUNIT_ASSERT_EQUAL(std::string("A"), read[0].name);
	CPPUNIT_ASSERT(read[0].auth == ChatEndpointAuth::Bearer);
	CPPUNIT_ASSERT_EQUAL(std::string("d"), read[1].id);
	CPPUNIT_ASSERT(read[1].auth == ChatEndpointAuth::None);
	CPPUNIT_ASSERT(read[1].models == std::vector<std::string>({ "m" }));
}


void
ChatEndpointTest::TestModelList()
{
	std::vector<std::string> models;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ParseChatModelList("{\"object\":\"list\","
		"\"data\":[{\"id\":\"gpt-b\",\"object\":\"model\"},{\"id\":\"gpt-a\"},"
		"{\"id\":\"gpt-b\"},{\"object\":\"model\"},{\"id\":\"\"}]}", models,
		error));
	CPPUNIT_ASSERT(models == std::vector<std::string>({ "gpt-a", "gpt-b" }));

	// A top-level array, as GitHub's model catalog has it.
	CPPUNIT_ASSERT_MESSAGE(error, ParseChatModelList("[{\"id\":"
		"\"openai/gpt-4.1\",\"name\":\"OpenAI GPT-4.1\"}]", models, error));
	CPPUNIT_ASSERT(models == std::vector<std::string>({ "openai/gpt-4.1" }));

	// Ollama's own list.
	CPPUNIT_ASSERT_MESSAGE(error, ParseChatModelList("{\"models\":["
		"{\"name\":\"qwen3-coder:latest\",\"model\":\"qwen3-coder:latest\"},"
		"{\"name\":\"llama3.2:3b\"}]}", models, error));
	CPPUNIT_ASSERT(models == std::vector<std::string>(
		{ "llama3.2:3b", "qwen3-coder:latest" }));

	// An empty list is a list.
	CPPUNIT_ASSERT(ParseChatModelList("{\"data\":[]}", models, error));
	CPPUNIT_ASSERT(models.empty());

	CPPUNIT_ASSERT(!ParseChatModelList("<html>", models, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "not JSON"));
	CPPUNIT_ASSERT(!ParseChatModelList("{\"error\":{\"message\":\"no\"}}",
		models, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "not a list"));
	CPPUNIT_ASSERT(models.empty());
}


CppUnit::Test*
ChatEndpointTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatEndpointTest");
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("Validate",
		&ChatEndpointTest::TestValidate));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("ValidateUrl",
		&ChatEndpointTest::TestValidateUrl));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("LocalUrl",
		&ChatEndpointTest::TestLocalUrl));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("Presets",
		&ChatEndpointTest::TestPresets));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("NewId",
		&ChatEndpointTest::TestNewId));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("Urls",
		&ChatEndpointTest::TestUrls));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>(
		"JsonRoundTrip", &ChatEndpointTest::TestJsonRoundTrip));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>(
		"JsonDropsInvalid", &ChatEndpointTest::TestJsonDropsInvalid));
	suite->addTest(new CppUnit::TestCaller<ChatEndpointTest>("ModelList",
		&ChatEndpointTest::TestModelList));
	return suite;
}
