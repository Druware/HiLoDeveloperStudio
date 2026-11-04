/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "VersionTest.h"

#include <cstdlib>
#include <cctype>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "TestUtilities.h"
#include "Version.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char* kShortInfo = "HaikuCode";
static const char* kLongInfo = "HaikuCode: an Xcode-style IDE for Haiku";


VersionTest::VersionTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


static Version
MakeVersion(int major, int middle, int minor, VersionVariety variety,
	int internal)
{
	Version version;
	version.major = major;
	version.middle = middle;
	version.minor = minor;
	version.variety = variety;
	version.internal = internal;
	return version;
}


static Version
Parsed(const std::string& text)
{
	Version version;
	std::string error;
	bool parsed = ParseVersion(text, version, error);
	CPPUNIT_ASSERT_MESSAGE(text + ": " + error, parsed);
	CPPUNIT_ASSERT(error.empty());
	return version;
}


static void
AssertVersion(const Version& expected, const Version& actual)
{
	CPPUNIT_ASSERT_EQUAL(expected.major, actual.major);
	CPPUNIT_ASSERT_EQUAL(expected.middle, actual.middle);
	CPPUNIT_ASSERT_EQUAL(expected.minor, actual.minor);
	CPPUNIT_ASSERT_EQUAL((int)expected.variety, (int)actual.variety);
	CPPUNIT_ASSERT_EQUAL(expected.internal, actual.internal);
	CPPUNIT_ASSERT(expected == actual);
}


// The "resource app_version { ... };" block of an rdef text, or an empty
// string.
static std::string
AppVersionBlock(const std::string& rdefText)
{
	size_t start = rdefText.find("resource app_version {");
	if (start == std::string::npos)
		return std::string();
	size_t end = rdefText.find("};", start);
	if (end == std::string::npos)
		return std::string();
	return rdefText.substr(start, end + 2 - start);
}


static bool
WriteTextFile(const std::string& path, const std::string& text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
	return file.good();
}


static bool
FileExists(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0;
}


static std::string
Quoted(const std::string& text)
{
	return "'" + text + "'";
}


// Runs a shell command, its output going to outputPath, and returns its
// exit status, or -1 when it did not exit normally.
static int
Run(const std::string& command, const std::string& outputPath)
{
	int status = std::system((command + " > " + Quoted(outputPath)
		+ " 2>&1").c_str());
	if (status == -1 || !WIFEXITED(status))
		return -1;
	return WEXITSTATUS(status);
}


static std::string
Today()
{
	std::time_t now = std::time(nullptr);
	char text[16];
	std::strftime(text, sizeof(text), "%Y-%m-%d", std::localtime(&now));
	return text;
}


// The version in the repository's VERSION file.
static Version
RepositoryVersion()
{
	const std::string versionText = ReadTextFile(SourcePath("VERSION"));
	Version version;
	std::string error;
	bool parsed = ParseVersion(versionText, version, error);
	CPPUNIT_ASSERT_MESSAGE("VERSION: " + error, parsed);
	return version;
}


// Whether one line of text, its surrounding white space dropped and every
// run of white space inside it read as one space, is line.
static bool
HasLine(const std::string& text, const std::string& line)
{
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		std::string normalized;
		bool space = false;
		for (size_t i = start; i < end; i++) {
			if (std::isspace((unsigned char)text[i])) {
				space = true;
				continue;
			}
			if (space && !normalized.empty())
				normalized += ' ';
			space = false;
			normalized += text[i];
		}
		if (normalized == line)
			return true;
		start = end + 1;
	}
	return false;
}


void
VersionTest::TestParsesEveryVariety()
{
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Development, 0),
		Parsed("1.0.1-development"));
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Alpha, 0),
		Parsed("1.0.1-alpha"));
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Beta, 0),
		Parsed("1.0.1-beta"));
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Gamma, 0),
		Parsed("1.0.1-gamma"));
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::GoldenMaster, 0),
		Parsed("1.0.1-golden-master"));
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Final, 0),
		Parsed("1.0.1"));
	AssertVersion(MakeVersion(0, 0, 0, VersionVariety::Final, 0),
		Parsed("0.0.0"));
	AssertVersion(MakeVersion(12, 345, 6789, VersionVariety::Final, 0),
		Parsed("12.345.6789"));

	// In the order of Haiku's B_DEVELOPMENT_VERSION (0) to
	// B_FINAL_VERSION (5).
	CPPUNIT_ASSERT_EQUAL(0, (int)VersionVariety::Development);
	CPPUNIT_ASSERT_EQUAL(1, (int)VersionVariety::Alpha);
	CPPUNIT_ASSERT_EQUAL(2, (int)VersionVariety::Beta);
	CPPUNIT_ASSERT_EQUAL(3, (int)VersionVariety::Gamma);
	CPPUNIT_ASSERT_EQUAL(4, (int)VersionVariety::GoldenMaster);
	CPPUNIT_ASSERT_EQUAL(5, (int)VersionVariety::Final);
}


void
VersionTest::TestParsesInternalNumbers()
{
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Alpha, 2),
		Parsed("1.0.1-alpha.2"));
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Alpha, 0),
		Parsed("1.0.1-alpha.0"));
	AssertVersion(MakeVersion(2, 3, 4, VersionVariety::GoldenMaster, 17),
		Parsed("2.3.4-golden-master.17"));
	AssertVersion(MakeVersion(1, 0, 0, VersionVariety::Beta, 999999999),
		Parsed("1.0.0-beta.999999999"));
}


void
VersionTest::TestIgnoresSurroundingWhitespace()
{
	Version expected = MakeVersion(1, 0, 1, VersionVariety::Alpha, 0);
	AssertVersion(expected, Parsed("1.0.1-alpha\n"));
	AssertVersion(expected, Parsed("1.0.1-alpha\r\n"));
	AssertVersion(expected, Parsed("  \t1.0.1-alpha \n\n"));
}


void
VersionTest::TestRejectsMalformedVersions()
{
	const char* malformed[] = {
		"",
		"\n",
		"1.0",
		"1",
		"1.0.1-rc1",
		"v1.0.1",
		"1.0.1-alpha.x",
		"1.0.1-",
		"1.0.1-alpha.",
		"1.0.1-alpha.2.3",
		"1.0.1-alpha-2",
		"1.0.1-final",
		"1.0.1-Alpha",
		"1.0.1.2",
		"01.0.1",
		"1.00.1",
		"1.0.1-beta.01",
		"1..1",
		"1.0.1 alpha",
		"1.0.1~alpha",
		"1.0.-1",
		"1234567890.0.0"
	};
	for (const char* text : malformed) {
		Version version = MakeVersion(7, 8, 9, VersionVariety::Gamma, 3);
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(std::string("accepted: ") + text,
			!ParseVersion(text, version, error));
		CPPUNIT_ASSERT_MESSAGE(std::string("no message: ") + text,
			!error.empty());
		AssertVersion(MakeVersion(7, 8, 9, VersionVariety::Gamma, 3),
			version);
	}

	Version version;
	std::string error;
	ParseVersion("1.0.1-rc1", version, error);
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "\"rc1\""));
	ParseVersion("v1.0.1", version, error);
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "major"));
	ParseVersion("1.0.1-alpha.x", version, error);
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "internal"));
	ParseVersion("1.0", version, error);
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "three numbers"));
}


void
VersionTest::TestTextRoundTrips()
{
	const char* canonical[] = {
		"1.0.1-development",
		"1.0.1-alpha",
		"1.0.1-alpha.2",
		"1.0.1-beta",
		"1.0.1-gamma.3",
		"1.0.1-golden-master",
		"1.0.1-golden-master.1",
		"1.0.1",
		"0.0.0",
		"10.20.30-beta.40"
	};
	for (const char* text : canonical)
		CPPUNIT_ASSERT_EQUAL(std::string(text), VersionText(Parsed(text)));

	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1-alpha"),
		VersionText(Parsed(" 1.0.1-alpha.0\n")));
	// A final version has no suffix to carry an internal number.
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1"),
		VersionText(MakeVersion(1, 0, 1, VersionVariety::Final, 4)));
}


void
VersionTest::TestDisplayVersion()
{
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1 alpha"),
		DisplayVersion(Parsed("1.0.1-alpha")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1 alpha 2"),
		DisplayVersion(Parsed("1.0.1-alpha.2")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1"),
		DisplayVersion(Parsed("1.0.1")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1 golden master"),
		DisplayVersion(Parsed("1.0.1-golden-master")));
	CPPUNIT_ASSERT_EQUAL(std::string("2.0.0 development 5"),
		DisplayVersion(Parsed("2.0.0-development.5")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.2 beta 3"),
		DisplayVersion(Parsed("1.0.2-beta.3")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1 gamma"),
		DisplayVersion(Parsed("1.0.1-gamma")));
}


void
VersionTest::TestPackageVersion()
{
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1~alpha"),
		PackageVersion(Parsed("1.0.1-alpha")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1~alpha2"),
		PackageVersion(Parsed("1.0.1-alpha.2")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1"),
		PackageVersion(Parsed("1.0.1")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1~goldenmaster"),
		PackageVersion(Parsed("1.0.1-golden-master")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1~development"),
		PackageVersion(Parsed("1.0.1-development")));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.2~beta3"),
		PackageVersion(Parsed("1.0.2-beta.3")));
}


void
VersionTest::TestRdefVarietyNames()
{
	CPPUNIT_ASSERT_EQUAL(std::string("B_APPV_DEVELOPMENT"),
		std::string(RdefVarietyName(VersionVariety::Development)));
	CPPUNIT_ASSERT_EQUAL(std::string("B_APPV_ALPHA"),
		std::string(RdefVarietyName(VersionVariety::Alpha)));
	CPPUNIT_ASSERT_EQUAL(std::string("B_APPV_BETA"),
		std::string(RdefVarietyName(VersionVariety::Beta)));
	CPPUNIT_ASSERT_EQUAL(std::string("B_APPV_GAMMA"),
		std::string(RdefVarietyName(VersionVariety::Gamma)));
	CPPUNIT_ASSERT_EQUAL(std::string("B_APPV_GOLDEN_MASTER"),
		std::string(RdefVarietyName(VersionVariety::GoldenMaster)));
	CPPUNIT_ASSERT_EQUAL(std::string("B_APPV_FINAL"),
		std::string(RdefVarietyName(VersionVariety::Final)));
}


void
VersionTest::TestParsesRealRdef()
{
	Version version;
	std::string error;
	bool parsed = ParseRdefVersion(
		ReadTextFile(SourcePath("resources/HaikuCode.rdef")), version, error);
	CPPUNIT_ASSERT_MESSAGE(error, parsed);
	AssertVersion(RepositoryVersion(), version);
}


void
VersionTest::TestParsesSyntheticRdef()
{
	const std::string rdef =
		"resource app_signature \"application/x-vnd.Test\";\n"
		"// resource app_version is below\n"
		"resource  app_version\n"
		"{\n"
		"    internal=7, variety = B_APPV_GOLDEN_MASTER,\n"
		"    // the numbers\n"
		"    major = 3, middle = 14, minor = 159,\n"
		"    short_info = \"Short, with a comma\",\n"
		"    long_info = \"Long \\\"quoted\\\" text\"\n"
		"};\n"
		"resource app_flags B_SINGLE_LAUNCH;\n";
	Version version;
	std::string error;
	bool parsed = ParseRdefVersion(rdef, version, error);
	CPPUNIT_ASSERT_MESSAGE(error, parsed);
	AssertVersion(MakeVersion(3, 14, 159, VersionVariety::GoldenMaster, 7),
		version);

	// A block written by RdefVersionBlock reads back.
	for (const char* text : { "1.0.1", "1.0.2-beta.3", "4.5.6-development",
			"0.1.0-gamma.9" }) {
		Version expected = Parsed(text);
		parsed = ParseRdefVersion(RdefVersionBlock(expected, "A \"B\"",
			"C\\D"), version, error);
		CPPUNIT_ASSERT_MESSAGE(error, parsed);
		AssertVersion(expected, version);
	}
	CPPUNIT_ASSERT(Contains(RdefVersionBlock(Parsed("1.0.1"), "A \"B\"",
		"C\\D"), "short_info = \"A \\\"B\\\"\",\n\tlong_info = \"C\\\\D\"\n"));
}


void
VersionTest::TestRejectsBadRdef()
{
	const char* bad[] = {
		"resource app_flags B_SINGLE_LAUNCH;\n",
		"resource app_version {\n\tmajor = 1,\n\tmiddle = 0,\n\tminor = 1,\n"
			"\tinternal = 0\n};\n",
		"resource app_version {\n\tmajor = 1,\n\tmiddle = 0,\n\tminor = 1,\n"
			"\tvariety = B_APPV_RC,\n\tinternal = 0\n};\n",
		"resource app_version {\n\tmajor = one,\n\tmiddle = 0,\n"
			"\tminor = 1,\n\tvariety = B_APPV_FINAL,\n\tinternal = 0\n};\n",
		"resource app_version {\n\tmajor = 1\n\tmiddle = 0\n};\n",
		"resource app_version {\n\tmajor = 1,\n\tshort_info = \"open\n};\n"
	};
	for (const char* text : bad) {
		Version version;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(text, !ParseRdefVersion(text, version, error));
		CPPUNIT_ASSERT_MESSAGE(text, !error.empty());
	}
}


void
VersionTest::TestRdefBlockMatchesRealRdef()
{
	const std::string rdef
		= ReadTextFile(SourcePath("resources/HaikuCode.rdef"));
	const std::string block = AppVersionBlock(rdef);
	CPPUNIT_ASSERT(!block.empty());

	Version version;
	std::string error;
	bool parsed = ParseRdefVersion(rdef, version, error);
	CPPUNIT_ASSERT_MESSAGE(error, parsed);
	CPPUNIT_ASSERT_EQUAL(block,
		RdefVersionBlock(version, kShortInfo, kLongInfo));
}


void
VersionTest::TestChangelogHasVersion()
{
	const std::string changelog =
		"# Changelog\n"
		"\n"
		"Intro.\n"
		"\n"
		"## 1.0.2-beta.3 - 2026-12-01\n"
		"\n"
		"### Added\n"
		"\n"
		"## 1.0.1-alpha (the first release)\r\n"
		"\n"
		"## 0.9.0\n"
		"## 0.8.0 - \n"
		"### 0.7.0\n"
		"## 0.6.0-beta.2\n"
		"Text about ## 0.5.0\n"
		"## 0.4.0 (unclosed\n"
		"## 0.3.0";
	CPPUNIT_ASSERT(ChangelogHasVersion(changelog, Parsed("1.0.2-beta.3")));
	CPPUNIT_ASSERT(ChangelogHasVersion(changelog, Parsed("1.0.1-alpha")));
	CPPUNIT_ASSERT(ChangelogHasVersion(changelog, Parsed("0.9.0")));
	CPPUNIT_ASSERT(ChangelogHasVersion(changelog, Parsed("0.3.0")));
	CPPUNIT_ASSERT(ChangelogHasVersion(changelog, Parsed("0.6.0-beta.2")));

	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("1.0.2-beta")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("1.0.1")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("1.0.2-beta.30")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("0.8.0")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("0.7.0")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("0.6.0-beta")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("0.5.0")));
	CPPUNIT_ASSERT(!ChangelogHasVersion(changelog, Parsed("0.4.0")));
	CPPUNIT_ASSERT(!ChangelogHasVersion("", Parsed("1.0.1")));
}


void
VersionTest::TestVersionFromParts()
{
	AssertVersion(MakeVersion(1, 0, 1, VersionVariety::Alpha, 0),
		VersionFromParts(1, 0, 1, 1, 0));
	AssertVersion(MakeVersion(2, 3, 4, VersionVariety::Development, 5),
		VersionFromParts(2, 3, 4, 0, 5));
	AssertVersion(MakeVersion(2, 3, 4, VersionVariety::Final, 0),
		VersionFromParts(2, 3, 4, 5, 0));
	AssertVersion(MakeVersion(2, 3, 4, VersionVariety::GoldenMaster, 1),
		VersionFromParts(2, 3, 4, 4, 1));
	AssertVersion(MakeVersion(1, 0, 0, VersionVariety::Development, 0),
		VersionFromParts(1, 0, 0, 6, 0));
	AssertVersion(MakeVersion(1, 0, 0, VersionVariety::Development, 0),
		VersionFromParts(1, 0, 0, -1, 0));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.1 alpha"),
		DisplayVersion(VersionFromParts(1, 0, 1, 1, 0)));
}


// The registry test: VERSION is the source of truth, and the app_version
// resource and the changelog agree with it.
void
VersionTest::TestFilesAgree()
{
	const std::string versionText = ReadTextFile(SourcePath("VERSION"));
	Version version;
	std::string error;
	bool parsed = ParseVersion(versionText, version, error);
	CPPUNIT_ASSERT_MESSAGE("VERSION: " + error, parsed);
	CPPUNIT_ASSERT_EQUAL(VersionText(version) + "\n", versionText);

	Version rdefVersion;
	parsed = ParseRdefVersion(
		ReadTextFile(SourcePath("resources/HaikuCode.rdef")), rdefVersion,
		error);
	CPPUNIT_ASSERT_MESSAGE("resources/HaikuCode.rdef: " + error, parsed);
	CPPUNIT_ASSERT_EQUAL(VersionText(version), VersionText(rdefVersion));
	AssertVersion(version, rdefVersion);

	CPPUNIT_ASSERT_MESSAGE("CHANGELOG.md has no ## " + VersionText(version)
			+ " section",
		ChangelogHasVersion(ReadTextFile(SourcePath("CHANGELOG.md")),
			version));
}


void
VersionTest::TestBumpVersionTool()
{
	const std::string directory = FreshDirectory("BumpVersionTool");
	CPPUNIT_ASSERT(!directory.empty());
	const std::string script = SourcePath("tools/bump-version");
	const std::string copyCommand = "mkdir -p " + Quoted(directory + "/tools")
		+ " " + Quoted(directory + "/resources") + " "
		+ Quoted(directory + "/packaging") + " && cp -p " + Quoted(script)
		+ " " + Quoted(directory + "/tools/") + " && cp "
		+ Quoted(SourcePath("VERSION")) + " "
		+ Quoted(SourcePath("CHANGELOG.md")) + " " + Quoted(directory)
		+ " && cp " + Quoted(SourcePath("resources/HaikuCode.rdef")) + " "
		+ Quoted(directory + "/resources/");
	CPPUNIT_ASSERT_EQUAL(0, std::system(copyCommand.c_str()));

	const std::string versionPath = directory + "/VERSION";
	const std::string rdefPath = directory + "/resources/HaikuCode.rdef";
	const std::string changelogPath = directory + "/CHANGELOG.md";
	const Version oldVersion = RepositoryVersion();
	const std::string oldRecipeName = "haikucode-"
		+ PackageVersion(oldVersion) + ".recipe";
	const std::string oldRecipe = directory + "/packaging/" + oldRecipeName;
	const std::string newRecipe = directory
		+ "/packaging/haikucode-1.0.2~beta3.recipe";
	const std::string outputPath = directory + "/output.txt";
	CPPUNIT_ASSERT(WriteTextFile(oldRecipe, "SUMMARY=\"HaikuCode\"\n"));

	const std::string rdef = ReadTextFile(rdefPath);
	const std::string changelog = ReadTextFile(changelogPath);
	const std::string versionText = ReadTextFile(versionPath);

	// A bad version changes nothing, whether the root is given or found.
	for (const char* bad : { "1.0.2-rc1", "v1.0.2", "1.0", "1.0.2-beta.x",
			"" }) {
		const std::string command = Quoted(script) + " " + Quoted(bad) + " "
			+ Quoted(directory);
		int status = Run(command, outputPath);
		CPPUNIT_ASSERT_MESSAGE(command + ": "
			+ ReadTextFile(outputPath), status != 0 && status != -1);
	}
	CPPUNIT_ASSERT(Run(Quoted(directory + "/tools/bump-version") + " 1.0",
		outputPath) > 0);
	CPPUNIT_ASSERT(Run(Quoted(directory + "/tools/bump-version"), outputPath)
		> 0);
	CPPUNIT_ASSERT_EQUAL(versionText, ReadTextFile(versionPath));
	CPPUNIT_ASSERT_EQUAL(rdef, ReadTextFile(rdefPath));
	CPPUNIT_ASSERT_EQUAL(changelog, ReadTextFile(changelogPath));
	CPPUNIT_ASSERT(FileExists(oldRecipe));

	// The copy finds its repository root from its own location.
	const std::string command = Quoted(directory + "/tools/bump-version")
		+ " 1.0.2-beta.3";
	int status = Run(command, outputPath);
	const std::string output = ReadTextFile(outputPath);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(output, 0, status);

	Version version = Parsed("1.0.2-beta.3");
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.2-beta.3\n"),
		ReadTextFile(versionPath));

	std::string expectedRdef = rdef;
	const std::string oldBlock = AppVersionBlock(rdef);
	expectedRdef.replace(expectedRdef.find(oldBlock), oldBlock.size(),
		RdefVersionBlock(version, kShortInfo, kLongInfo));
	CPPUNIT_ASSERT_EQUAL(expectedRdef, ReadTextFile(rdefPath));

	const std::string section = "## 1.0.2-beta.3 - " + Today()
		+ "\n\n### Added\n\n### Changed\n\n";
	std::string expectedChangelog = changelog;
	expectedChangelog.insert(expectedChangelog.find("\n## ") + 1, section);
	const std::string newChangelog = ReadTextFile(changelogPath);
	CPPUNIT_ASSERT_EQUAL(expectedChangelog, newChangelog);
	CPPUNIT_ASSERT(ChangelogHasVersion(newChangelog, version));
	CPPUNIT_ASSERT(ChangelogHasVersion(newChangelog, oldVersion));

	CPPUNIT_ASSERT(!FileExists(oldRecipe));
	CPPUNIT_ASSERT_EQUAL(std::string("SUMMARY=\"HaikuCode\"\n"),
		ReadTextFile(newRecipe));

	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"VERSION: " + VersionText(oldVersion) + " -> 1.0.2-beta.3"));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		oldRecipeName + " -> packaging/haikucode-1.0.2~beta3.recipe"));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"git commit -m \"Version 1.0.2-beta.3\""));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"git tag -a v1.0.2-beta.3 -m \"HaikuCode 1.0.2 beta 3\""));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"git push --follow-tags"));

	// Again, with the root given: the changelog section is not doubled.
	status = Run(Quoted(script) + " 1.0.2-beta.3 " + Quoted(directory),
		outputPath);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(ReadTextFile(outputPath), 0, status);
	CPPUNIT_ASSERT_EQUAL(newChangelog, ReadTextFile(changelogPath));
	CPPUNIT_ASSERT_EQUAL(expectedRdef, ReadTextFile(rdefPath));
	CPPUNIT_ASSERT(FileExists(newRecipe));

	// A final version, written canonically, and the files agree.
	status = Run(Quoted(script) + " 1.0.2 " + Quoted(directory),
		outputPath);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(ReadTextFile(outputPath), 0, status);
	Version finalVersion;
	std::string error;
	CPPUNIT_ASSERT(ParseVersion(ReadTextFile(versionPath), finalVersion,
		error));
	AssertVersion(Parsed("1.0.2"), finalVersion);
	Version rdefVersion;
	CPPUNIT_ASSERT(ParseRdefVersion(ReadTextFile(rdefPath), rdefVersion,
		error));
	AssertVersion(finalVersion, rdefVersion);
	CPPUNIT_ASSERT(ChangelogHasVersion(ReadTextFile(changelogPath),
		finalVersion));
	CPPUNIT_ASSERT(FileExists(directory
		+ "/packaging/haikucode-1.0.2.recipe"));
}


void
VersionTest::TestRecipeNameAgrees()
{
	DIR* dir = opendir(SourcePath("packaging").c_str());
	CPPUNIT_ASSERT_MESSAGE("packaging", dir != nullptr);
	std::string recipes;
	int count = 0;
	while (dirent* entry = readdir(dir)) {
		const std::string name = entry->d_name;
		const std::string suffix = ".recipe";
		if (name.compare(0, 10, "haikucode-") == 0
			&& name.size() > 10 + suffix.size()
			&& name.compare(name.size() - suffix.size(), suffix.size(),
				suffix) == 0) {
			recipes += " " + name;
			count++;
		}
	}
	closedir(dir);

	CPPUNIT_ASSERT_EQUAL_MESSAGE(recipes, 1, count);
	const std::string expected = "haikucode-"
		+ PackageVersion(RepositoryVersion()) + ".recipe";
	CPPUNIT_ASSERT_EQUAL(" " + expected, recipes);

	// tools/make-package takes the package revision from this line.
	const std::string recipe = ReadTextFile(SourcePath("packaging/"
		+ expected));
	CPPUNIT_ASSERT(Contains(recipe, "\nREVISION=\""));

	// A build from source takes everything under the MIT License, the
	// vendored Markedly code included (docs/licensing.md).
	const std::string key = "\nLICENSE=\"";
	const size_t start = recipe.find(key);
	CPPUNIT_ASSERT_MESSAGE("LICENSE", start != std::string::npos);
	const size_t end = recipe.find('"', start + key.size());
	CPPUNIT_ASSERT_MESSAGE("LICENSE", end != std::string::npos);
	CPPUNIT_ASSERT_EQUAL(std::string("MIT"),
		recipe.substr(start + key.size(), end - start - key.size()));
	CPPUNIT_ASSERT(!Contains(recipe, "GPL"));
}


void
VersionTest::TestPackageInfoTemplate()
{
	const std::string text = ReadTextFile(SourcePath(
		"packaging/PackageInfo.in"));
	CPPUNIT_ASSERT(!text.empty());
	for (const char* line : { "name haikucode",
			"version @VERSION@-@REVISION@", "architecture x86_64",
			"haikucode = @VERSION@", "app:HaikuCode = @VERSION@",
			"\"MIT\"", "\"Markedly Commercial Licence\"" })
		CPPUNIT_ASSERT_MESSAGE(line, HasLine(text, line));
	// Markedly is MIT or commercial, and the binary takes it under the
	// commercial option (docs/licensing.md); no GPL name remains.
	CPPUNIT_ASSERT(!HasLine(text, "\"GNU GPL v3\""));

	// No version number written out: two digits around a dot.
	for (size_t i = 1; i + 1 < text.size(); i++) {
		CPPUNIT_ASSERT_MESSAGE(text.substr(i - 1, 3), text[i] != '.'
			|| !std::isdigit((unsigned char)text[i - 1])
			|| !std::isdigit((unsigned char)text[i + 1]));
	}
}


void
VersionTest::TestMakePackageTool()
{
	const std::string script = SourcePath("tools/make-package");
	const std::string directory = FreshDirectory("MakePackageTool");
	CPPUNIT_ASSERT(!directory.empty());
	const std::string outputPath = directory + "/output.txt";

	int status = Run("sh -n " + Quoted(script), outputPath);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(ReadTextFile(outputPath), 0, status);

	status = Run(Quoted(script) + " --print-version", outputPath);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(ReadTextFile(outputPath), 0, status);
	CPPUNIT_ASSERT_EQUAL(PackageVersion(RepositoryVersion()) + "\n",
		ReadTextFile(outputPath));

	// The licence named in packaging/PackageInfo.in ships as a file in the
	// package, or package create refuses the name.
	const std::string statement = ReadTextFile(SourcePath(
		"packaging/Markedly-Commercial-Licence.txt"));
	CPPUNIT_ASSERT(Contains(statement, "commercial licence"));
	CPPUNIT_ASSERT(!Contains(statement, "GPL"));
	CPPUNIT_ASSERT(Contains(ReadTextFile(script),
		"data/licenses/Markedly Commercial Licence"));

	// A copy finds its root from its own location; the version computation
	// agrees with PackageVersion().
	const std::string copyCommand = "mkdir -p "
		+ Quoted(directory + "/tools") + " && cp -p " + Quoted(script) + " "
		+ Quoted(directory + "/tools/");
	CPPUNIT_ASSERT_EQUAL(0, std::system(copyCommand.c_str()));
	const std::string copy = directory + "/tools/make-package";
	for (const char* text : { "1.0.1-alpha", "1.0.2-beta.3",
			"1.0.2-golden-master", "1.0.2-development", "2.10.0" }) {
		CPPUNIT_ASSERT(WriteTextFile(directory + "/VERSION",
			std::string(text) + "\n"));
		status = Run(Quoted(copy) + " --print-version", outputPath);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(ReadTextFile(outputPath), 0, status);
		CPPUNIT_ASSERT_EQUAL(PackageVersion(Parsed(text)) + "\n",
			ReadTextFile(outputPath));
	}
	CPPUNIT_ASSERT(WriteTextFile(directory + "/VERSION", "1.0.2-beta.3\n"));
	status = Run(Quoted(script) + " --print-version " + Quoted(directory),
		outputPath);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(ReadTextFile(outputPath), 0, status);
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.2~beta3\n"),
		ReadTextFile(outputPath));

	// A bad VERSION or a bad option fails.
	for (const char* bad : { "1.0.2-rc1", "1.0", "1.0.2-beta.x" }) {
		CPPUNIT_ASSERT(WriteTextFile(directory + "/VERSION",
			std::string(bad) + "\n"));
		status = Run(Quoted(copy) + " --print-version", outputPath);
		CPPUNIT_ASSERT_MESSAGE(std::string(bad) + ": "
			+ ReadTextFile(outputPath), status != 0 && status != -1);
	}
	CPPUNIT_ASSERT(Run(Quoted(script) + " --bogus", outputPath) > 0);
}


CppUnit::Test*
VersionTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("VersionTest");
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"ParsesEveryVariety", &VersionTest::TestParsesEveryVariety));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"ParsesInternalNumbers", &VersionTest::TestParsesInternalNumbers));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"IgnoresSurroundingWhitespace",
		&VersionTest::TestIgnoresSurroundingWhitespace));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"RejectsMalformedVersions",
		&VersionTest::TestRejectsMalformedVersions));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("TextRoundTrips",
		&VersionTest::TestTextRoundTrips));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("DisplayVersion",
		&VersionTest::TestDisplayVersion));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("PackageVersion",
		&VersionTest::TestPackageVersion));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("RdefVarietyNames",
		&VersionTest::TestRdefVarietyNames));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("ParsesRealRdef",
		&VersionTest::TestParsesRealRdef));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"ParsesSyntheticRdef", &VersionTest::TestParsesSyntheticRdef));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("RejectsBadRdef",
		&VersionTest::TestRejectsBadRdef));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"RdefBlockMatchesRealRdef",
		&VersionTest::TestRdefBlockMatchesRealRdef));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"ChangelogHasVersion", &VersionTest::TestChangelogHasVersion));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("VersionFromParts",
		&VersionTest::TestVersionFromParts));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("FilesAgree",
		&VersionTest::TestFilesAgree));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("BumpVersionTool",
		&VersionTest::TestBumpVersionTool));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("RecipeNameAgrees",
		&VersionTest::TestRecipeNameAgrees));
	suite->addTest(new CppUnit::TestCaller<VersionTest>(
		"PackageInfoTemplate", &VersionTest::TestPackageInfoTemplate));
	suite->addTest(new CppUnit::TestCaller<VersionTest>("MakePackageTool",
		&VersionTest::TestMakePackageTool));
	return suite;
}
