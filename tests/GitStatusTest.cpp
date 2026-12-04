/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GitStatusTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "GitStatus.h"
#include "TestPrinters.h"


using namespace HiLo;


static const char* kSampleHash = "1234567890abcdef1234567890abcdef12345678";


// A "1" entry with the given XY and path.
static std::string
OrdinaryEntry(const std::string& xy, const std::string& path)
{
	return "1 " + xy + " N... 100644 100644 100644 " + kSampleHash + " "
		+ kSampleHash + " " + path + "\n";
}


static ChangedFile
ParseOne(const std::string& line)
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus(line, status));
	CPPUNIT_ASSERT_EQUAL(size_t(1), status.files.size());
	return status.files[0];
}


static bool
IsKind(const ChangedFile& file, ChangeKind kind)
{
	return file.kind == kind;
}


static ChangeKind
KindOf(const std::string& xy)
{
	return ParseOne(OrdinaryEntry(xy, "file.c")).kind;
}


GitStatusTest::GitStatusTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
GitStatusTest::TestFullSample()
{
	std::string output = std::string()
		+ "# branch.oid 0a81e3a1234567890abcdef1234567890abcdef0\n"
		+ "# branch.head main\n"
		+ "# branch.upstream origin/main\n"
		+ "# branch.ab +2 -1\n"
		+ OrdinaryEntry(".M", "src/core/GitStatus.cpp")
		+ OrdinaryEntry("A.", "src/core/New.h")
		+ "? notes.txt\n"
		+ "? build/\n";

	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus(output, status));
	CPPUNIT_ASSERT_EQUAL(std::string("main"), status.branch);
	CPPUNIT_ASSERT_EQUAL(std::string("origin/main"), status.upstream);
	CPPUNIT_ASSERT_EQUAL(2, status.ahead);
	CPPUNIT_ASSERT_EQUAL(1, status.behind);
	CPPUNIT_ASSERT_EQUAL(size_t(4), status.files.size());

	CPPUNIT_ASSERT_EQUAL(std::string("src/core/GitStatus.cpp"),
		status.files[0].path);
	CPPUNIT_ASSERT_EQUAL('.', status.files[0].indexStatus);
	CPPUNIT_ASSERT_EQUAL('M', status.files[0].workTreeStatus);
	CPPUNIT_ASSERT(IsKind(status.files[0], ChangeKind::Modified));
	CPPUNIT_ASSERT_EQUAL(std::string(""), status.files[0].originalPath);
	CPPUNIT_ASSERT_EQUAL(std::string("src/core/New.h"), status.files[1].path);
	CPPUNIT_ASSERT(IsKind(status.files[1], ChangeKind::Added));
	CPPUNIT_ASSERT_EQUAL(std::string("notes.txt"), status.files[2].path);
	CPPUNIT_ASSERT(IsKind(status.files[2], ChangeKind::Untracked));
	CPPUNIT_ASSERT_EQUAL(std::string("build/"), status.files[3].path);
	CPPUNIT_ASSERT(IsKind(status.files[3], ChangeKind::Untracked));
}


void
GitStatusTest::TestInitialCommit()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("# branch.oid (initial)\n# branch.head dev\n"
		"? main.cpp\n", status));
	CPPUNIT_ASSERT_EQUAL(std::string("dev"), status.branch);
	CPPUNIT_ASSERT_EQUAL(std::string(""), status.upstream);
	CPPUNIT_ASSERT_EQUAL(0, status.ahead);
	CPPUNIT_ASSERT_EQUAL(0, status.behind);
	CPPUNIT_ASSERT_EQUAL(size_t(1), status.files.size());
}


void
GitStatusTest::TestDetachedHead()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus(std::string("# branch.oid ") + kSampleHash
		+ "\n# branch.head (detached)\n", status));
	CPPUNIT_ASSERT_EQUAL(std::string("(detached)"), status.branch);
	CPPUNIT_ASSERT_EQUAL(std::string(""), status.upstream);
	CPPUNIT_ASSERT(status.files.empty());
}


void
GitStatusTest::TestEmptyOutput()
{
	RepositoryStatus status;
	status.branch = "stale";
	CPPUNIT_ASSERT(ParseGitStatus("", status));
	CPPUNIT_ASSERT_EQUAL(std::string(""), status.branch);
	CPPUNIT_ASSERT(status.files.empty());
}


void
GitStatusTest::TestPathWithSpaces()
{
	ChangedFile file = ParseOne(OrdinaryEntry("MM", "docs/read me  now.txt"));
	CPPUNIT_ASSERT_EQUAL(std::string("docs/read me  now.txt"), file.path);
	CPPUNIT_ASSERT_EQUAL('M', file.indexStatus);
	CPPUNIT_ASSERT_EQUAL('M', file.workTreeStatus);
}


void
GitStatusTest::TestRenameEntry()
{
	ChangedFile file = ParseOne(std::string("2 R. N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash
		+ " R100 src/new name.cpp\tsrc/old name.cpp\n");
	CPPUNIT_ASSERT(IsKind(file, ChangeKind::Renamed));
	CPPUNIT_ASSERT_EQUAL(std::string("src/new name.cpp"), file.path);
	CPPUNIT_ASSERT_EQUAL(std::string("src/old name.cpp"), file.originalPath);
	CPPUNIT_ASSERT_EQUAL('R', file.indexStatus);
	CPPUNIT_ASSERT_EQUAL('.', file.workTreeStatus);

	ChangedFile copy = ParseOne(std::string("2 C. N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash + " C75 b.c\ta.c");
	CPPUNIT_ASSERT(IsKind(copy, ChangeKind::Copied));
	CPPUNIT_ASSERT_EQUAL(std::string("b.c"), copy.path);
	CPPUNIT_ASSERT_EQUAL(std::string("a.c"), copy.originalPath);
}


void
GitStatusTest::TestRenameWithoutTab()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(
		!ParseGitStatus(std::string("2 R. N... 100644 100644 100644 ")
			+ kSampleHash + " " + kSampleHash + " R100 new.c old.c\n", status));
}


void
GitStatusTest::TestUnmergedEntry()
{
	ChangedFile file = ParseOne(std::string("u UU N... 100644 100644 100644 ")
		+ "100644 " + kSampleHash + " " + kSampleHash + " " + kSampleHash
		+ " src/conflict file.cpp\n");
	CPPUNIT_ASSERT(IsKind(file, ChangeKind::Unmerged));
	CPPUNIT_ASSERT_EQUAL(std::string("src/conflict file.cpp"), file.path);
	CPPUNIT_ASSERT_EQUAL('U', file.indexStatus);
	CPPUNIT_ASSERT_EQUAL('U', file.workTreeStatus);
}


void
GitStatusTest::TestUntrackedAndIgnored()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("? new file.c\n! objects.x86_64/\n", status));
	CPPUNIT_ASSERT_EQUAL(size_t(2), status.files.size());
	CPPUNIT_ASSERT_EQUAL(std::string("new file.c"), status.files[0].path);
	CPPUNIT_ASSERT_EQUAL('?', status.files[0].indexStatus);
	CPPUNIT_ASSERT_EQUAL('?', status.files[0].workTreeStatus);
	CPPUNIT_ASSERT(IsKind(status.files[0], ChangeKind::Untracked));
	CPPUNIT_ASSERT_EQUAL(std::string("objects.x86_64/"), status.files[1].path);
	CPPUNIT_ASSERT_EQUAL('!', status.files[1].indexStatus);
	CPPUNIT_ASSERT(IsKind(status.files[1], ChangeKind::Ignored));
}


void
GitStatusTest::TestQuotedPath()
{
	ChangedFile file = ParseOne("? \"tab\\there \\\"q\\\" caf\\303\\251"
		"\\\\x.c\"\n");
	CPPUNIT_ASSERT_EQUAL(std::string("tab\there \"q\" caf\xC3\xA9\\x.c"),
		file.path);

	ChangedFile renamed = ParseOne(std::string("2 R. N... 100644 100644 ")
		+ "100644 " + kSampleHash + " " + kSampleHash
		+ " R90 \"new\\nline.c\"\t\"old\\001.c\"\n");
	CPPUNIT_ASSERT_EQUAL(std::string("new\nline.c"), renamed.path);
	CPPUNIT_ASSERT_EQUAL(std::string("old\001.c"), renamed.originalPath);
}


void
GitStatusTest::TestUnquoteGitPath()
{
	CPPUNIT_ASSERT_EQUAL(std::string("plain.c"), UnquoteGitPath("plain.c"));
	CPPUNIT_ASSERT_EQUAL(std::string(""), UnquoteGitPath("\"\""));
	CPPUNIT_ASSERT_EQUAL(std::string("\""), UnquoteGitPath("\""));
	CPPUNIT_ASSERT_EQUAL(std::string("a\tb.c"), UnquoteGitPath("\"a\\tb.c\""));
	CPPUNIT_ASSERT_EQUAL(std::string("\\\"\r"),
		UnquoteGitPath("\"\\\\\\\"\\r\""));
	CPPUNIT_ASSERT_EQUAL(std::string("A1"), UnquoteGitPath("\"\\1011\""));
	CPPUNIT_ASSERT_EQUAL(std::string("end\\"), UnquoteGitPath("\"end\\\""));
}


void
GitStatusTest::TestUnknownHeaderIgnored()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("# branch.head main\n# stash 3\n"
		"# future.header some value\n#\n" + OrdinaryEntry(".M", "a.c"),
		status));
	CPPUNIT_ASSERT_EQUAL(std::string("main"), status.branch);
	CPPUNIT_ASSERT_EQUAL(size_t(1), status.files.size());
}


void
GitStatusTest::TestMalformedLines()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(!ParseGitStatus("1 .M N... 100644 100644\n", status));
	CPPUNIT_ASSERT(
		!ParseGitStatus(std::string("1 .M N... 100644 100644 100644 ")
			+ kSampleHash + " " + kSampleHash + "\n", status));
	CPPUNIT_ASSERT(!ParseGitStatus(std::string("1 M N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash + " a.c\n", status));
	CPPUNIT_ASSERT(!ParseGitStatus("?\n", status));
	CPPUNIT_ASSERT(!ParseGitStatus("x something\n", status));
	CPPUNIT_ASSERT(!ParseGitStatus("# branch.ab ahead behind\n", status));
}


void
GitStatusTest::TestCarriageReturns()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("# branch.head main\r\n? a.c\r\n", status));
	CPPUNIT_ASSERT_EQUAL(std::string("main"), status.branch);
	CPPUNIT_ASSERT_EQUAL(size_t(1), status.files.size());
	CPPUNIT_ASSERT_EQUAL(std::string("a.c"), status.files[0].path);
}


void
GitStatusTest::TestKindTable()
{
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Modified, KindOf(".M"));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Modified, KindOf("M."));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Modified, KindOf("MM"));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Added, KindOf("A."));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Added, KindOf("AM"));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Deleted, KindOf("AD"));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Deleted, KindOf(".D"));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Deleted, KindOf("D."));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Renamed, KindOf("R."));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Renamed, KindOf("RM"));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Copied, KindOf("C."));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::TypeChanged, KindOf("T."));
	CPPUNIT_ASSERT_EQUAL(ChangeKind::TypeChanged, KindOf(".T"));
}


void
GitStatusTest::TestChangeBadge()
{
	CPPUNIT_ASSERT_EQUAL('M', ChangeBadge(ChangeKind::Modified));
	CPPUNIT_ASSERT_EQUAL('A', ChangeBadge(ChangeKind::Added));
	CPPUNIT_ASSERT_EQUAL('D', ChangeBadge(ChangeKind::Deleted));
	CPPUNIT_ASSERT_EQUAL('R', ChangeBadge(ChangeKind::Renamed));
	CPPUNIT_ASSERT_EQUAL('C', ChangeBadge(ChangeKind::Copied));
	CPPUNIT_ASSERT_EQUAL('T', ChangeBadge(ChangeKind::TypeChanged));
	CPPUNIT_ASSERT_EQUAL('?', ChangeBadge(ChangeKind::Untracked));
	CPPUNIT_ASSERT_EQUAL('!', ChangeBadge(ChangeKind::Ignored));
	CPPUNIT_ASSERT_EQUAL('U', ChangeBadge(ChangeKind::Unmerged));
}


void
GitStatusTest::TestCommands()
{
	Command root = GitRootCommand("/boot/home/project");
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/project"),
		root.workingDirectory);
	CPPUNIT_ASSERT(root.arguments == std::vector<std::string>(
		{"git", "rev-parse", "--show-toplevel"}));

	Command status = GitStatusCommand("/boot/home/project/sub");
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/project/sub"),
		status.workingDirectory);
	CPPUNIT_ASSERT(status.arguments == std::vector<std::string>({"git", "-c",
		"core.quotepath=off", "status", "--porcelain=v2", "--branch",
		"--untracked-files=normal"}));

	Command add = GitAddCommand("/boot/home/repo", {"a b.c", "dir/"});
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/repo"), add.workingDirectory);
	CPPUNIT_ASSERT(add.arguments == std::vector<std::string>(
		{"git", "add", "-A", "--", "a b.c", "dir/"}));

	Command commit = GitCommitCommand("/boot/home/repo",
		"Fix \"quoted\" things", {"-dash.c", "x.c"});
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/repo"),
		commit.workingDirectory);
	CPPUNIT_ASSERT(commit.arguments == std::vector<std::string>({"git",
		"commit", "-m", "Fix \"quoted\" things", "--", "-dash.c", "x.c"}));
}


// git leaves branch.ab out when the upstream branch no longer exists.
void
GitStatusTest::TestUpstreamGone()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("# branch.head main\n"
		"# branch.upstream origin/gone\n", status));
	CPPUNIT_ASSERT_EQUAL(std::string("origin/gone"), status.upstream);
	CPPUNIT_ASSERT(status.upstreamGone);
	CPPUNIT_ASSERT_EQUAL(0, status.ahead);
	CPPUNIT_ASSERT_EQUAL(0, status.behind);
}


void
GitStatusTest::TestUpstreamWithCountsIsNotGone()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("# branch.head main\n"
		"# branch.upstream origin/main\n# branch.ab +0 -0\n", status));
	CPPUNIT_ASSERT(!status.upstreamGone);
}


void
GitStatusTest::TestNoUpstreamIsNotGone()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("# branch.head main\n", status));
	CPPUNIT_ASSERT(!status.upstreamGone);
	CPPUNIT_ASSERT_EQUAL(std::string(""), status.upstream);
}


// Porcelain v2 leaves spaces in a path unquoted.
void
GitStatusTest::TestUntrackedPathWithSpaces()
{
	RepositoryStatus status;
	CPPUNIT_ASSERT(ParseGitStatus("? docs/my notes.txt\n", status));
	CPPUNIT_ASSERT_EQUAL(size_t(1), status.files.size());
	CPPUNIT_ASSERT_EQUAL(std::string("docs/my notes.txt"),
		status.files[0].path);
	CPPUNIT_ASSERT_EQUAL(ChangeKind::Untracked, status.files[0].kind);
}


void
GitStatusTest::TestRepositoryCommands()
{
	Command pull = GitPullCommand("/boot/home/repo");
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/repo"),
		pull.workingDirectory);
	CPPUNIT_ASSERT(pull.arguments == std::vector<std::string>(
		{"git", "pull", "--no-edit"}));
	CPPUNIT_ASSERT_EQUAL(size_t(1), pull.environment.size());
	CPPUNIT_ASSERT_EQUAL(std::string("GIT_TERMINAL_PROMPT"),
		pull.environment[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("0"), pull.environment[0].value);

	Command push = GitPushCommand("/boot/home/repo");
	CPPUNIT_ASSERT(push.arguments == std::vector<std::string>(
		{"git", "push"}));
	CPPUNIT_ASSERT_EQUAL(size_t(1), push.environment.size());

	CPPUNIT_ASSERT(GitBranchesCommand("/r").arguments
		== std::vector<std::string>({"git", "for-each-ref",
			"--format=%(refname:short)", "refs/heads"}));
	CPPUNIT_ASSERT(GitSwitchCommand("/r", "fix/find").arguments
		== std::vector<std::string>({"git", "switch", "fix/find"}));
	CPPUNIT_ASSERT_EQUAL(std::string("/r"),
		GitSwitchCommand("/r", "main").workingDirectory);

	CPPUNIT_ASSERT(GitStashCommand("/r").arguments
		== std::vector<std::string>(
			{"git", "stash", "push", "--include-untracked"}));
	CPPUNIT_ASSERT(GitStashPopCommand("/r").arguments
		== std::vector<std::string>({"git", "stash", "pop"}));
	CPPUNIT_ASSERT(GitRemoveCommand("/r", {"-a.c", "dir/"}).arguments
		== std::vector<std::string>(
			{"git", "rm", "-r", "-f", "--", "-a.c", "dir/"}));
	CPPUNIT_ASSERT(GitCleanCommand("/r", {"new file.c"}).arguments
		== std::vector<std::string>(
			{"git", "clean", "-f", "-d", "-x", "--", "new file.c"}));
}


void
GitStatusTest::TestIgnorePattern()
{
	CPPUNIT_ASSERT_EQUAL(std::string("/build/"), GitIgnorePattern("build/"));
	CPPUNIT_ASSERT_EQUAL(std::string("/src/a b.o"),
		GitIgnorePattern("src/a b.o"));
	CPPUNIT_ASSERT_EQUAL(std::string("/odd\\*name\\?\\[1].c"),
		GitIgnorePattern("odd*name?[1].c"));
	CPPUNIT_ASSERT_EQUAL(std::string("/#notes"), GitIgnorePattern("#notes"));
	CPPUNIT_ASSERT_EQUAL(std::string("/trail\\ \\ "),
		GitIgnorePattern("trail  "));
}


void
GitStatusTest::TestAddIgnorePattern()
{
	CPPUNIT_ASSERT_EQUAL(std::string("/a.o\n"), AddGitIgnorePattern("", "/a.o"));
	CPPUNIT_ASSERT_EQUAL(std::string("*.o\n/a.o\n"),
		AddGitIgnorePattern("*.o", "/a.o"));
	CPPUNIT_ASSERT_EQUAL(std::string("*.o\n/a.o\n"),
		AddGitIgnorePattern("*.o\n", "/a.o"));
	CPPUNIT_ASSERT_EQUAL(std::string("x\r\n/a.o\r\ny\n"),
		AddGitIgnorePattern("x\r\n/a.o\r\ny\n", "/a.o"));
}


void
GitStatusTest::TestSshRemoteUrl()
{
	CPPUNIT_ASSERT(IsSshRemoteUrl("git@github.com:Druware/HiLo.git"));
	CPPUNIT_ASSERT(IsSshRemoteUrl("git@github.com:Druware/HiLo\n"));
	CPPUNIT_ASSERT(IsSshRemoteUrl("host:repo.git"));
	CPPUNIT_ASSERT(IsSshRemoteUrl("ssh://git@host/repo.git"));
	CPPUNIT_ASSERT(IsSshRemoteUrl("git+ssh://host/repo.git"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl("https://github.com/a/b.git"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl("git://host/repo.git"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl("file:///boot/home/repo"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl("/boot/home/repo"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl("../repo:x"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl("origin"));
	CPPUNIT_ASSERT(!IsSshRemoteUrl(""));
}


void
GitStatusTest::TestRemoteUrlCommand()
{
	Command command = GitRemoteUrlCommand("/r");
	CPPUNIT_ASSERT_EQUAL(std::string("/r"), command.workingDirectory);
	CPPUNIT_ASSERT(command.arguments == std::vector<std::string>(
		{"git", "ls-remote", "--get-url"}));
}


void
GitStatusTest::TestPullRequestUrl()
{
	const std::string expected
		= "https://github.com/Druware/HiLo/pull/new/fix/find";
	CPPUNIT_ASSERT_EQUAL(expected, GitHubPullRequestUrl(
		"git@github.com:Druware/HiLo.git\n", "fix/find"));
	CPPUNIT_ASSERT_EQUAL(expected, GitHubPullRequestUrl(
		"git@github.com:Druware/HiLo", "fix/find"));
	CPPUNIT_ASSERT_EQUAL(expected, GitHubPullRequestUrl(
		"ssh://git@github.com:22/Druware/HiLo.git", "fix/find"));
	CPPUNIT_ASSERT_EQUAL(expected, GitHubPullRequestUrl(
		"https://github.com/Druware/HiLo.git", "fix/find"));
	CPPUNIT_ASSERT_EQUAL(expected, GitHubPullRequestUrl(
		"https://user@github.com/Druware/HiLo/", "fix/find"));

	// Characters outside the safe set are escaped.
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://github.com/a/b/pull/new/x%23%20y"),
		GitHubPullRequestUrl("git@github.com:a/b.git", "x# y"));

	// Not GitHub, not owner/repo, or no branch.
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"git@gitlab.com:a/b.git", "main"));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"https://github.com.evil.example/a/b", "main"));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"git@github.com:a", "main"));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"git@github.com:a/b/c.git", "main"));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"/boot/home/repo", "main"));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl("origin", "main"));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"git@github.com:a/b.git", ""));
	CPPUNIT_ASSERT_EQUAL(std::string(), GitHubPullRequestUrl(
		"git@github.com:a/b.git", "(detached)"));
}


void
GitStatusTest::TestAskPassScript()
{
	const std::string script = GitAskPassScript();
	CPPUNIT_ASSERT_EQUAL(size_t(0), script.find("#!/bin/sh\n"));
	// The password is read from the environment, never written into the
	// script.
	CPPUNIT_ASSERT(script.find(kGitPasswordVariable) != std::string::npos);
	CPPUNIT_ASSERT(script.find("echo no") != std::string::npos);
}


void
GitStatusTest::TestAddGitPassword()
{
	Command command = GitPushCommand("/r");
	AddGitPassword(command, "/tmp/askpass", "s3cret");
	CPPUNIT_ASSERT_EQUAL(size_t(4), command.environment.size());
	CPPUNIT_ASSERT_EQUAL(std::string("GIT_TERMINAL_PROMPT"),
		command.environment[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("SSH_ASKPASS"),
		command.environment[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("/tmp/askpass"),
		command.environment[1].value);
	CPPUNIT_ASSERT_EQUAL(std::string("SSH_ASKPASS_REQUIRE"),
		command.environment[2].name);
	CPPUNIT_ASSERT_EQUAL(std::string("force"), command.environment[2].value);
	CPPUNIT_ASSERT_EQUAL(std::string(kGitPasswordVariable),
		command.environment[3].name);
	CPPUNIT_ASSERT_EQUAL(std::string("s3cret"), command.environment[3].value);
	// Never in the arguments, where ps and the Console would show it.
	CPPUNIT_ASSERT(command.arguments == std::vector<std::string>(
		{"git", "push"}));
}


void
GitStatusTest::TestAuthenticationFailed()
{
	CPPUNIT_ASSERT(GitAuthenticationFailed({"git@host: Permission denied "
		"(publickey).", "fatal: Could not read from remote repository."}));
	CPPUNIT_ASSERT(GitAuthenticationFailed({"Load key \"k\": incorrect "
		"passphrase supplied to decrypt private key"}));
	CPPUNIT_ASSERT(GitAuthenticationFailed({"remote: Authentication failed"}));
	CPPUNIT_ASSERT(!GitAuthenticationFailed({"CONFLICT (content): Merge "
		"conflict in a.c"}));
	CPPUNIT_ASSERT(!GitAuthenticationFailed({}));
}


CppUnit::Test*
GitStatusTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("GitStatusTest");
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("FullSample",
		&GitStatusTest::TestFullSample));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("InitialCommit",
		&GitStatusTest::TestInitialCommit));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("DetachedHead",
		&GitStatusTest::TestDetachedHead));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("EmptyOutput",
		&GitStatusTest::TestEmptyOutput));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("PathWithSpaces",
		&GitStatusTest::TestPathWithSpaces));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("RenameEntry",
		&GitStatusTest::TestRenameEntry));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("RenameWithoutTab",
		&GitStatusTest::TestRenameWithoutTab));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("UnmergedEntry",
		&GitStatusTest::TestUnmergedEntry));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("UntrackedAndIgnored",
		&GitStatusTest::TestUntrackedAndIgnored));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("QuotedPath",
		&GitStatusTest::TestQuotedPath));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("UnquoteGitPath",
		&GitStatusTest::TestUnquoteGitPath));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>(
		"UnknownHeaderIgnored", &GitStatusTest::TestUnknownHeaderIgnored));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("MalformedLines",
		&GitStatusTest::TestMalformedLines));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("CarriageReturns",
		&GitStatusTest::TestCarriageReturns));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("KindTable",
		&GitStatusTest::TestKindTable));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("ChangeBadge",
		&GitStatusTest::TestChangeBadge));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("Commands",
		&GitStatusTest::TestCommands));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("UpstreamGone",
		&GitStatusTest::TestUpstreamGone));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>(
		"UpstreamWithCountsIsNotGone",
		&GitStatusTest::TestUpstreamWithCountsIsNotGone));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("NoUpstreamIsNotGone",
		&GitStatusTest::TestNoUpstreamIsNotGone));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>(
		"UntrackedPathWithSpaces",
		&GitStatusTest::TestUntrackedPathWithSpaces));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>(
		"RepositoryCommands", &GitStatusTest::TestRepositoryCommands));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("IgnorePattern",
		&GitStatusTest::TestIgnorePattern));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("AddIgnorePattern",
		&GitStatusTest::TestAddIgnorePattern));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("SshRemoteUrl",
		&GitStatusTest::TestSshRemoteUrl));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("RemoteUrlCommand",
		&GitStatusTest::TestRemoteUrlCommand));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("PullRequestUrl",
		&GitStatusTest::TestPullRequestUrl));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("AskPassScript",
		&GitStatusTest::TestAskPassScript));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>("AddGitPassword",
		&GitStatusTest::TestAddGitPassword));
	suite->addTest(new CppUnit::TestCaller<GitStatusTest>(
		"AuthenticationFailed", &GitStatusTest::TestAuthenticationFailed));
	return suite;
}
