/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatReadAccessTest.h"

#include <climits>
#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatMode.h"
#include "ChatReadAccess.h"
#include "Project.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static const ChatMode kModes[] = {
	ChatMode::Plan, ChatMode::Ask, ChatMode::Allow, ChatMode::Auto
};

// The modes that ask before reading outside the project.
static const ChatMode kAskingModes[] = {
	ChatMode::Plan, ChatMode::Ask, ChatMode::Allow
};


// A resolver without a file system: the lexically normalized path.
static bool
LexicalResolver(const std::string& absolutePath, std::string& physical,
	std::string& error)
{
	physical = NormalizeAbsolutePath(absolutePath);
	if (physical.empty()) {
		error = "not an absolute path";
		return false;
	}
	return true;
}


// The physical path as realpath(3) gives it, for the expected values: on
// macOS /tmp and /var are symbolic links.
static std::string
RealPath(const std::string& path)
{
	char* resolved = realpath(path.c_str(), nullptr);
	if (resolved == nullptr)
		return std::string();
	std::string result = resolved;
	free(resolved);
	return result;
}


static bool
WriteFile(const std::string& path)
{
	std::ofstream file(path, std::ios::binary);
	file << "text\n";
	return file.good();
}


// The tree the file system tests use, below a fresh directory; returns its
// physical path, or "" when it could not be made:
//	proj/src/main.cpp, proj/src/other.cpp
//	proj/link -> ../outside		(relative directory link)
//	proj/file-link -> <root>/outside/secret.txt
//	proj/inner-link -> src		(stays inside the project)
//	proj/chain1 -> chain2, proj/chain2 -> ../outside
//	proj/loop1 -> loop2, proj/loop2 -> loop1
//	proj/dangling -> <root>/nothing
//	proj-link -> proj
//	proj2/x
//	outside/secret.txt, outside/other.txt, outside/third.txt
//	outside-link -> outside
static std::string
MakeTree()
{
	const std::string fresh = FreshDirectory("chat-read-access");
	if (fresh.empty())
		return std::string();
	const std::string root = RealPath(fresh);
	if (root.empty())
		return std::string();

	const char* directories[] = { "proj", "proj/src", "proj2", "outside" };
	for (const char* directory : directories) {
		if (mkdir((root + "/" + directory).c_str(), 0755) != 0)
			return std::string();
	}
	const char* files[] = { "proj/src/main.cpp", "proj/src/other.cpp",
		"proj2/x", "outside/secret.txt", "outside/other.txt",
		"outside/third.txt" };
	for (const char* file : files) {
		if (!WriteFile(root + "/" + file))
			return std::string();
	}

	const std::vector<std::pair<std::string, std::string>> links = {
		{ "../outside", "proj/link" },
		{ root + "/outside/secret.txt", "proj/file-link" },
		{ "src", "proj/inner-link" },
		{ "chain2", "proj/chain1" },
		{ "../outside", "proj/chain2" },
		{ "loop2", "proj/loop1" },
		{ "loop1", "proj/loop2" },
		{ root + "/nothing", "proj/dangling" },
		{ "proj", "proj-link" },
		{ "outside", "outside-link" }
	};
	for (const auto& link : links) {
		if (symlink(link.first.c_str(), (root + "/" + link.second).c_str())
				!= 0) {
			return std::string();
		}
	}
	return root;
}


// A file outside the tree, in a fresh directory of its own: an absolute
// path elsewhere on the disk that needs no system file, as /etc differs
// between systems (on Haiku it is a link into /boot/system/settings).
// Returns the file's physical path, or "" when it could not be made.
static std::string
MakeElsewhereFile()
{
	const std::string fresh = FreshDirectory("chat-read-access-elsewhere");
	if (fresh.empty())
		return std::string();
	const std::string directory = RealPath(fresh);
	if (directory.empty() || !WriteFile(directory + "/far.txt"))
		return std::string();
	return directory + "/far.txt";
}


static Project
ProjectIn(const std::string& directory)
{
	Project project;
	project.name = "App";
	project.directory = directory;
	project.rootGroup.files = { "src/main.cpp" };
	return project;
}


static const char*
DecisionName(ReadDecision decision)
{
	switch (decision) {
		case ReadDecision::Read:
			return "Read";
		case ReadDecision::Ask:
			return "Ask";
		case ReadDecision::Refuse:
			return "Refuse";
	}
	return "?";
}


static const char*
BasisName(ReadBasis basis)
{
	switch (basis) {
		case ReadBasis::Project:
			return "Project";
		case ReadBasis::Listed:
			return "Listed";
		case ReadBasis::Granted:
			return "Granted";
		case ReadBasis::Auto:
			return "Auto";
	}
	return "?";
}


// "Read Project /a/b", "Ask /a/b" or "Refuse", to compare a check whole.
static std::string
CheckText(const ReadCheck& check)
{
	std::string text = DecisionName(check.decision);
	if (check.decision == ReadDecision::Read)
		text += std::string(" ") + BasisName(check.basis);
	if (check.decision != ReadDecision::Refuse)
		text += " " + check.path;
	return text;
}


static std::string
Expected(ReadDecision decision, ReadBasis basis, const std::string& path)
{
	ReadCheck check;
	check.decision = decision;
	check.basis = basis;
	check.path = path;
	return CheckText(check);
}


ChatReadAccessTest::ChatReadAccessTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatReadAccessTest::TestNormalizeAbsolutePath()
{
	CPPUNIT_ASSERT_EQUAL(std::string("/a/b/d"),
		NormalizeAbsolutePath("/a//b/./c/../d/"));
	CPPUNIT_ASSERT_EQUAL(std::string("/"), NormalizeAbsolutePath("/"));
	CPPUNIT_ASSERT_EQUAL(std::string("/"), NormalizeAbsolutePath("//"));
	CPPUNIT_ASSERT_EQUAL(std::string("/"), NormalizeAbsolutePath("/.."));
	CPPUNIT_ASSERT_EQUAL(std::string("/a"), NormalizeAbsolutePath("/../a"));
	CPPUNIT_ASSERT_EQUAL(std::string("/a/b"), NormalizeAbsolutePath("/a/b/"));
	CPPUNIT_ASSERT_EQUAL(std::string("/"), NormalizeAbsolutePath("/a/.."));
	CPPUNIT_ASSERT_EQUAL(std::string(), NormalizeAbsolutePath("a/b"));
	CPPUNIT_ASSERT_EQUAL(std::string(), NormalizeAbsolutePath(""));
}


void
ChatReadAccessTest::TestIsPathWithin()
{
	CPPUNIT_ASSERT(IsPathWithin("/a/b", "/a/b"));
	CPPUNIT_ASSERT(IsPathWithin("/a/b/c", "/a/b"));
	CPPUNIT_ASSERT(!IsPathWithin("/a/bc", "/a/b"));
	CPPUNIT_ASSERT(!IsPathWithin("/a", "/a/b"));
	CPPUNIT_ASSERT(!IsPathWithin("/b/a/b", "/a/b"));
	CPPUNIT_ASSERT(IsPathWithin("/", "/"));
	CPPUNIT_ASSERT(IsPathWithin("/anything/at/all", "/"));
	CPPUNIT_ASSERT(!IsPathWithin("/a", ""));
	CPPUNIT_ASSERT(!IsPathWithin("", "/"));
}


void
ChatReadAccessTest::TestResolveFileSystem()
{
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	const std::string proj = root + "/proj";

	const std::vector<std::pair<std::string, std::string>> cases = {
		// An existing file, also through the scratch directory's own
		// spelling.
		{ proj + "/src/main.cpp", proj + "/src/main.cpp" },
		{ TestDirectory() + "/chat-read-access/proj/src/main.cpp",
			proj + "/src/main.cpp" },
		// A relative directory link that leads outside, an absolute file
		// link, a link inside the project and a chain of two links.
		{ proj + "/link/secret.txt", root + "/outside/secret.txt" },
		{ proj + "/file-link", root + "/outside/secret.txt" },
		{ proj + "/inner-link/main.cpp", proj + "/src/main.cpp" },
		{ proj + "/chain1/secret.txt", root + "/outside/secret.txt" },
		// ".." after a link goes to the parent of the link's target.
		{ proj + "/link/../proj2/x", root + "/proj2/x" },
		// The part that does not exist is kept.
		{ proj + "/new/file", proj + "/new/file" },
		{ proj + "/nope/../src/main.cpp", proj + "/src/main.cpp" },
		// A ".." back into the part that exists is resolved again, so the
		// link after it is followed.
		{ proj + "/nope/../link/secret.txt", root + "/outside/secret.txt" },
		{ proj + "/new/../link/new.txt", root + "/outside/new.txt" },
		// Duplicate, "." and trailing slashes.
		{ proj + "//src/./main.cpp/", proj + "/src/main.cpp" },
		{ proj + "/src/", proj + "/src" },
		// Below a file.
		{ proj + "/src/main.cpp/x", proj + "/src/main.cpp/x" },
		{ "/", "/" }
	};
	for (const auto& entry : cases) {
		std::string physical;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(entry.first + ": " + error,
			ResolvePhysicalPath(entry.first, physical, error));
		CPPUNIT_ASSERT_EQUAL_MESSAGE(entry.first, entry.second, physical);
	}

	// A link loop, a link whose target does not exist and a relative path
	// are not resolved; the loop is not taken for a name that does not
	// exist.
	const std::string failures[] = { proj + "/loop1", proj + "/loop1/x",
		proj + "/dangling", proj + "/dangling/x", "src/main.cpp", "" };
	for (const std::string& path : failures) {
		std::string physical = "untouched";
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(path,
			!ResolvePhysicalPath(path, physical, error));
		CPPUNIT_ASSERT_MESSAGE(path, !error.empty());
		CPPUNIT_ASSERT_EQUAL(std::string("untouched"), physical);
	}
}


void
ChatReadAccessTest::TestCheckInside()
{
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	const std::string proj = root + "/proj";
	const std::string main = proj + "/src/main.cpp";

	// The project directory as the project file gives it, with a trailing
	// slash, and through a link.
	const std::string directories[] = { proj, proj + "/",
		root + "/proj-link" };
	const std::vector<std::pair<std::string, std::string>> cases = {
		{ "src/main.cpp", main },
		{ "src//main.cpp", main },
		{ "./src/main.cpp", main },
		{ "src/../src/main.cpp", main },
		{ main, main },
		{ "inner-link/main.cpp", main },
		{ "src/", proj + "/src" },
		{ ".", proj },
		{ "src/missing.cpp", proj + "/src/missing.cpp" }
	};
	const ChatReadGrants grants;
	for (const std::string& directory : directories) {
		const Project project = ProjectIn(directory);
		for (ChatMode mode : kModes) {
			for (const auto& entry : cases) {
				CPPUNIT_ASSERT_EQUAL_MESSAGE(directory + " " + entry.first,
					Expected(ReadDecision::Read, ReadBasis::Project,
						entry.second),
					CheckText(CheckReadPath(project, mode, grants,
						entry.first)));
			}
		}
	}
}


// The outside cases of the tree, with the physical path each asks about.
static std::vector<std::pair<std::string, std::string>>
OutsideCases(const std::string& root, const std::string& elsewhere)
{
	return {
		{ "../outside/secret.txt", root + "/outside/secret.txt" },
		{ root + "/outside/secret.txt", root + "/outside/secret.txt" },
		// A sibling whose name begins with the project's.
		{ "../proj2/x", root + "/proj2/x" },
		// An absolute path outside the tree.
		{ elsewhere, elsewhere },
		// Links inside the project that lead out of it.
		{ "link/secret.txt", root + "/outside/secret.txt" },
		{ "file-link", root + "/outside/secret.txt" },
		{ "chain1/other.txt", root + "/outside/other.txt" },
		{ "link/../proj2/x", root + "/proj2/x" },
		// Asked whether it exists or not.
		{ "../outside/missing.txt", root + "/outside/missing.txt" },
		{ "/no/such/dir/file", "/no/such/dir/file" }
	};
}


void
ChatReadAccessTest::TestCheckOutside()
{
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	const std::string elsewhere = MakeElsewhereFile();
	CPPUNIT_ASSERT_MESSAGE("the outside file could not be made",
		!elsewhere.empty());
	const Project project = ProjectIn(root + "/proj");
	const ChatReadGrants grants;

	for (ChatMode mode : kAskingModes) {
		for (const auto& entry : OutsideCases(root, elsewhere)) {
			const ReadCheck check = CheckReadPath(project, mode, grants,
				entry.first);
			CPPUNIT_ASSERT_EQUAL_MESSAGE(entry.first,
				Expected(ReadDecision::Ask, ReadBasis::Project, entry.second),
				CheckText(check));
			CPPUNIT_ASSERT(check.error.empty());
		}
	}

	// The root as the project directory holds everything; a directory
	// whose name the path only begins with does not.
	CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Read, ReadBasis::Project,
			"/etc/hosts"),
		CheckText(CheckReadPath(ProjectIn("/"), ChatMode::Ask, grants,
			"/etc/hosts", LexicalResolver)));
	CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Read, ReadBasis::Project,
			"/etc/hosts"),
		CheckText(CheckReadPath(ProjectIn("/"), ChatMode::Ask, grants,
			"etc/hosts", LexicalResolver)));
	CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Ask, ReadBasis::Project,
			"/ab/x"),
		CheckText(CheckReadPath(ProjectIn("/a"), ChatMode::Ask, grants,
			"/ab/x", LexicalResolver)));
}


void
ChatReadAccessTest::TestCheckAuto()
{
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	const std::string elsewhere = MakeElsewhereFile();
	CPPUNIT_ASSERT_MESSAGE("the outside file could not be made",
		!elsewhere.empty());
	const Project project = ProjectIn(root + "/proj");
	const ChatReadGrants grants;

	for (const auto& entry : OutsideCases(root, elsewhere)) {
		CPPUNIT_ASSERT_EQUAL_MESSAGE(entry.first,
			Expected(ReadDecision::Read, ReadBasis::Auto, entry.second),
			CheckText(CheckReadPath(project, ChatMode::Auto, grants,
				entry.first)));
	}
	CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Read, ReadBasis::Project,
			root + "/proj/src/main.cpp"),
		CheckText(CheckReadPath(project, ChatMode::Auto, grants,
			"src/main.cpp")));
}


void
ChatReadAccessTest::TestCheckListed()
{
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	Project project = ProjectIn(root + "/proj");
	// Relative, as File > Import keeps them; one through a link.
	Group library;
	library.name = "lib";
	library.files = { "../outside/secret.txt", "../outside-link/other.txt" };
	project.rootGroup.groups = { library };
	const ChatReadGrants grants;

	const std::string secret = root + "/outside/secret.txt";
	const std::vector<std::pair<std::string, std::string>> listed = {
		{ "../outside/secret.txt", secret },
		{ secret, secret },
		{ "../outside/./secret.txt", secret },
		{ "link/secret.txt", secret },
		{ "file-link", secret },
		{ "../outside/other.txt", root + "/outside/other.txt" },
		{ "../outside-link/other.txt", root + "/outside/other.txt" }
	};
	for (ChatMode mode : kModes) {
		for (const auto& entry : listed) {
			CPPUNIT_ASSERT_EQUAL_MESSAGE(entry.first,
				Expected(ReadDecision::Read, ReadBasis::Listed, entry.second),
				CheckText(CheckReadPath(project, mode, grants, entry.first)));
		}
	}

	// Another file next to a listed one, and names a listed one only
	// begins with or is the beginning of.
	const std::vector<std::pair<std::string, std::string>> others = {
		{ "../outside/third.txt", root + "/outside/third.txt" },
		{ "../outside/secret.tx", root + "/outside/secret.tx" },
		{ "../outside/secret.txt.bak", root + "/outside/secret.txt.bak" }
	};
	for (ChatMode mode : kAskingModes) {
		for (const auto& entry : others) {
			CPPUNIT_ASSERT_EQUAL_MESSAGE(entry.first,
				Expected(ReadDecision::Ask, ReadBasis::Project, entry.second),
				CheckText(CheckReadPath(project, mode, grants, entry.first)));
		}
	}

	// An absolute entry of the file list does not count as listed.
	project.rootGroup.files.push_back(root + "/outside/third.txt");
	CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Ask, ReadBasis::Project,
			root + "/outside/third.txt"),
		CheckText(CheckReadPath(project, ChatMode::Ask, grants,
			root + "/outside/third.txt")));
}


void
ChatReadAccessTest::TestCheckRefuse()
{
	const ChatReadGrants grants;
	const Project project = ProjectIn("/p/proj");
	const std::string refused[] = { "", "a\nb", std::string("a\0b", 3),
		"a\\b", "src/\x7f", "\t", std::string(PATH_MAX, 'a') };
	for (ChatMode mode : kModes) {
		for (const std::string& path : refused) {
			const ReadCheck check = CheckReadPath(project, mode, grants, path,
				LexicalResolver);
			CPPUNIT_ASSERT_EQUAL_MESSAGE(path, std::string("Refuse"),
				CheckText(check));
			CPPUNIT_ASSERT_MESSAGE(path,
				Contains(check.error, "\"" + path + "\" cannot be read"));
			CPPUNIT_ASSERT(check.path.empty());
		}
	}

	// A relative path needs a project directory; an absolute one does not.
	const ReadCheck relative = CheckReadPath(Project(), ChatMode::Allow,
		grants, "src/main.cpp", LexicalResolver);
	CPPUNIT_ASSERT_EQUAL(std::string("Refuse"), CheckText(relative));
	CPPUNIT_ASSERT(Contains(relative.error, "\"src/main.cpp\""));
	CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Ask, ReadBasis::Project,
			"/x/y"),
		CheckText(CheckReadPath(Project(), ChatMode::Allow, grants, "/x/y",
			LexicalResolver)));

	// The resolver's error is passed on.
	const PathResolver failing = [](const std::string&, std::string&,
		std::string& error) {
		error = "Too many levels of symbolic links";
		return false;
	};
	const ReadCheck loop = CheckReadPath(project, ChatMode::Auto, grants,
		"src/loop", failing);
	CPPUNIT_ASSERT_EQUAL(std::string("Refuse"), CheckText(loop));
	CPPUNIT_ASSERT_EQUAL(std::string("\"src/loop\" could not be resolved: "
		"Too many levels of symbolic links"), loop.error);

	// And with the file system.
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	const ReadCheck real = CheckReadPath(ProjectIn(root + "/proj"),
		ChatMode::Auto, grants, "loop1/x");
	CPPUNIT_ASSERT_EQUAL(std::string("Refuse"), CheckText(real));
	CPPUNIT_ASSERT_MESSAGE(real.error,
		Contains(real.error, "\"loop1/x\" could not be resolved: "));
}


void
ChatReadAccessTest::TestGrantsExact()
{
	ChatReadGrants grants;
	CPPUNIT_ASSERT_EQUAL((size_t)0, grants.Count());
	CPPUNIT_ASSERT(!grants.Covers("/a/b"));

	grants.Grant("/a/b");
	CPPUNIT_ASSERT(grants.Covers("/a/b"));
	const char* notCovered[] = { "/a/bc", "/a/b/c", "/a", "/a/b/", "/", "" };
	for (const char* path : notCovered)
		CPPUNIT_ASSERT_MESSAGE(path, !grants.Covers(path));

	grants.Grant("/a/b");
	CPPUNIT_ASSERT_EQUAL((size_t)1, grants.Count());
	grants.Grant("/x/y");
	CPPUNIT_ASSERT_EQUAL((size_t)2, grants.Count());
	CPPUNIT_ASSERT(grants.Covers("/a/b"));
	CPPUNIT_ASSERT(grants.Covers("/x/y"));

	grants.Clear();
	CPPUNIT_ASSERT_EQUAL((size_t)0, grants.Count());
	CPPUNIT_ASSERT(!grants.Covers("/a/b"));
	CPPUNIT_ASSERT(!grants.Covers("/x/y"));
}


void
ChatReadAccessTest::TestGrantsInCheck()
{
	const std::string root = MakeTree();
	CPPUNIT_ASSERT_MESSAGE("the test tree could not be made", !root.empty());
	const std::string proj = root + "/proj";
	const Project project = ProjectIn(proj);
	const std::string secret = root + "/outside/secret.txt";

	ChatReadGrants grants;
	grants.Grant(secret);
	const std::string spellings[] = { "../outside/secret.txt",
		"../outside/./secret.txt//", "link/secret.txt", secret, "file-link",
		"../outside-link/secret.txt" };
	for (ChatMode mode : kAskingModes) {
		for (const std::string& path : spellings) {
			CPPUNIT_ASSERT_EQUAL_MESSAGE(path,
				Expected(ReadDecision::Read, ReadBasis::Granted, secret),
				CheckText(CheckReadPath(project, mode, grants, path)));
		}
		// Another file of the same directory is asked about.
		CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Ask, ReadBasis::Project,
				root + "/outside/other.txt"),
			CheckText(CheckReadPath(project, mode, grants,
				"../outside/other.txt")));
	}

	// A grant does not make a refused path readable.
	grants.Grant(proj + "/a\\b");
	grants.Grant(proj + "/loop1");
	CPPUNIT_ASSERT_EQUAL(std::string("Refuse"),
		CheckText(CheckReadPath(project, ChatMode::Ask, grants, "a\\b")));
	CPPUNIT_ASSERT_EQUAL(std::string("Refuse"),
		CheckText(CheckReadPath(project, ChatMode::Ask, grants, "loop1")));

	grants.Clear();
	for (ChatMode mode : kAskingModes) {
		CPPUNIT_ASSERT_EQUAL(Expected(ReadDecision::Ask, ReadBasis::Project,
				secret),
			CheckText(CheckReadPath(project, mode, grants,
				"../outside/secret.txt")));
	}
}


void
ChatReadAccessTest::TestModeMatrix()
{
	Project project = ProjectIn("/p/proj");
	project.rootGroup.files.push_back("../lib/a.cpp");
	ChatReadGrants grants;
	grants.Grant("/x/granted.txt");

	for (ChatMode mode : kModes) {
		const bool asks = mode != ChatMode::Auto;
		const std::string name = ChatModeName(mode);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(name,
			Expected(ReadDecision::Read, ReadBasis::Project,
				"/p/proj/src/a.cpp"),
			CheckText(CheckReadPath(project, mode, grants, "src/a.cpp",
				LexicalResolver)));
		CPPUNIT_ASSERT_EQUAL_MESSAGE(name,
			Expected(ReadDecision::Read, ReadBasis::Listed, "/p/lib/a.cpp"),
			CheckText(CheckReadPath(project, mode, grants, "../lib/a.cpp",
				LexicalResolver)));
		CPPUNIT_ASSERT_EQUAL_MESSAGE(name,
			Expected(ReadDecision::Read, ReadBasis::Granted,
				"/x/granted.txt"),
			CheckText(CheckReadPath(project, mode, grants, "/x/granted.txt",
				LexicalResolver)));
		CPPUNIT_ASSERT_EQUAL_MESSAGE(name,
			asks ? Expected(ReadDecision::Ask, ReadBasis::Project, "/x/other")
				: Expected(ReadDecision::Read, ReadBasis::Auto, "/x/other"),
			CheckText(CheckReadPath(project, mode, grants, "/x/other",
				LexicalResolver)));
	}
}


CppUnit::Test*
ChatReadAccessTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatReadAccessTest");
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"NormalizeAbsolutePath",
		&ChatReadAccessTest::TestNormalizeAbsolutePath));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"IsPathWithin", &ChatReadAccessTest::TestIsPathWithin));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"ResolveFileSystem", &ChatReadAccessTest::TestResolveFileSystem));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"CheckInside", &ChatReadAccessTest::TestCheckInside));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"CheckOutside", &ChatReadAccessTest::TestCheckOutside));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"CheckAuto", &ChatReadAccessTest::TestCheckAuto));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"CheckListed", &ChatReadAccessTest::TestCheckListed));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"CheckRefuse", &ChatReadAccessTest::TestCheckRefuse));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"GrantsExact", &ChatReadAccessTest::TestGrantsExact));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"GrantsInCheck", &ChatReadAccessTest::TestGrantsInCheck));
	suite->addTest(new CppUnit::TestCaller<ChatReadAccessTest>(
		"ModeMatrix", &ChatReadAccessTest::TestModeMatrix));
	return suite;
}
