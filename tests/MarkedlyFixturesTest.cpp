// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/FixtureTests.cpp.
/*
 * FixtureTests.cpp -- §12 item 1: every fixtures/render pair, byte for byte.
 *
 * Each NN-name.md is read as bytes, parsed, serialised to the canonical form
 * and compared with NN-name.tree, read as bytes. An .md with no .tree, or a
 * .tree with no .md, is a failure. README.md is documentation, not a fixture.
 *
 * In HaikuCode the fixtures are vendored in third_party/markedly/fixtures/
 * render and the §8 text codec is not, so the files are compared exactly as
 * they are on disk; they must hold no CR (the codec would have turned CR LF
 * into LF), which .gitattributes keeps true on every checkout.
 *
 * The fixtures are owned by the specification: a failure here is reported to
 * the orchestrator, never fixed by editing the fixture or the serializer.
 */


#include <cstddef>
#include <dirent.h>
#include <exception>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>

#include <markedlykit/CanonicalText.h>
#include <markedlykit/MarkdownParser.h>

#include "MarkedlyTestSupport.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace markedlykit;
using namespace HaikuCodeTest;


static const char* kFixturesDirectory = "third_party/markedly/fixtures/render";
static const size_t kFixtureCount = 16;


static bool
IsRegularFile(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode);
}


static bool
HasSuffix(const std::string& text, const std::string& suffix)
{
	return text.size() >= suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


// Collects the stems of the .md and .tree files in the fixture directory.
static bool
ListFixtures(std::set<std::string>& markdown, std::set<std::string>& trees)
{
	std::string directory = SourcePath(kFixturesDirectory);
	DIR* dir = opendir(directory.c_str());
	EXPECT_TRUE_MSG(dir != nullptr,
		"fixtures directory can be listed: " + directory);
	if (dir == nullptr)
		return false;

	while (dirent* entry = readdir(dir)) {
		std::string name = entry->d_name;
		if (name == "README.md" || !IsRegularFile(directory + "/" + name))
			continue;
		if (HasSuffix(name, ".md"))
			markdown.insert(name.substr(0, name.size() - 3));
		else if (HasSuffix(name, ".tree"))
			trees.insert(name.substr(0, name.size() - 5));
	}
	closedir(dir);
	return true;
}


// Reads a whole file. Returns false when it cannot be opened or read.
static bool
ReadWholeFile(const std::string& path, std::string& outContents)
{
	std::ifstream in(path.c_str(), std::ios::binary);
	if (!in)
		return false;
	std::ostringstream buffer;
	buffer << in.rdbuf();
	if (in.bad())
		return false;
	outContents = buffer.str();
	return true;
}


// The first line where the two texts differ, for the failure message.
static std::string
FirstDifference(const std::string& expected, const std::string& actual)
{
	size_t line = 1;
	size_t e = 0;
	size_t a = 0;
	while (e < expected.size() || a < actual.size()) {
		size_t eEnd = expected.find('\n', e);
		size_t aEnd = actual.find('\n', a);
		std::string eLine = e < expected.size()
			? expected.substr(e, eEnd == std::string::npos ? std::string::npos
				: eEnd - e) : std::string("<end>");
		std::string aLine = a < actual.size()
			? actual.substr(a, aEnd == std::string::npos ? std::string::npos
				: aEnd - a) : std::string("<end>");
		if (eLine != aLine) {
			return "line " + std::to_string((unsigned long)line)
				+ "\n            expected: " + eLine
				+ "\n            actual:   " + aLine;
		}
		e = eEnd == std::string::npos ? expected.size() : eEnd + 1;
		a = aEnd == std::string::npos ? actual.size() : aEnd + 1;
		line++;
	}
	return "only in the final newline";
}


TEST(MarkedlyFixturesArePaired)
{
	std::set<std::string> markdown;
	std::set<std::string> trees;
	if (!ListFixtures(markdown, trees))
		return;

	EXPECT_TRUE_MSG(!markdown.empty(), "at least one fixture was found");
	EXPECT_EQ(markdown.size(), kFixtureCount);

	// Pairing, both ways.
	for (std::set<std::string>::const_iterator i = markdown.begin();
			i != markdown.end(); ++i) {
		EXPECT_TRUE_MSG(trees.count(*i) == 1, *i + ".md has a matching .tree");
	}
	for (std::set<std::string>::const_iterator i = trees.begin();
			i != trees.end(); ++i) {
		EXPECT_TRUE_MSG(markdown.count(*i) == 1,
			*i + ".tree has a matching .md");
	}
}


TEST(MarkedlyFixturesMatchByteForByte)
{
	std::set<std::string> markdown;
	std::set<std::string> trees;
	if (!ListFixtures(markdown, trees))
		return;

	std::string directory = SourcePath(kFixturesDirectory);
	size_t passed = 0;
	for (std::set<std::string>::const_iterator i = markdown.begin();
			i != markdown.end(); ++i) {
		if (trees.count(*i) == 0)
			continue;
		const std::string& stem = *i;

		std::string markdownBytes;
		std::string treeBytes;
		bool readMarkdown = ReadWholeFile(directory + "/" + stem + ".md",
			markdownBytes);
		bool readTree = ReadWholeFile(directory + "/" + stem + ".tree",
			treeBytes);
		EXPECT_TRUE_MSG(readMarkdown && readTree,
			stem + ": both files readable");
		if (!readMarkdown || !readTree)
			continue;

		EXPECT_TRUE_MSG(markdownBytes.find('\r') == std::string::npos
			&& treeBytes.find('\r') == std::string::npos,
			stem + ": both files have LF line ends only");

		std::string actual;
		try {
			actual = canonicalText(parse(markdownBytes));
		} catch (const std::exception& exception) {
			EXPECT_TRUE_MSG(false, stem + ": parse threw: " + exception.what());
			continue;
		}

		bool same = actual == treeBytes;
		EXPECT_TRUE_MSG(same, stem + ": canonical tree matches "
			+ (same ? std::string() : FirstDifference(treeBytes, actual)));
		if (same)
			passed++;
	}

	EXPECT_EQ(passed, kFixtureCount);
	if (passed != kFixtureCount) {
		std::cout << "      " << passed << " of " << markdown.size()
			<< " fixtures match byte for byte" << std::endl;
	}
}
