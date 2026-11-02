/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <string>
#include <vector>

#include "GitStatus.h"
#include "TestHarness.h"


using namespace HaikuCode;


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
	EXPECT_TRUE(ParseGitStatus(line, status));
	EXPECT_EQ(status.files.size(), 1u);
	if (status.files.size() != 1)
		return ChangedFile();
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


TEST(GitStatusFullSample)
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
	EXPECT_TRUE(ParseGitStatus(output, status));
	EXPECT_EQ(status.branch, "main");
	EXPECT_EQ(status.upstream, "origin/main");
	EXPECT_EQ(status.ahead, 2);
	EXPECT_EQ(status.behind, 1);
	EXPECT_EQ(status.files.size(), 4u);
	if (status.files.size() != 4)
		return;

	EXPECT_EQ(status.files[0].path, "src/core/GitStatus.cpp");
	EXPECT_EQ(status.files[0].indexStatus, '.');
	EXPECT_EQ(status.files[0].workTreeStatus, 'M');
	EXPECT_TRUE(IsKind(status.files[0], ChangeKind::Modified));
	EXPECT_EQ(status.files[0].originalPath, "");
	EXPECT_EQ(status.files[1].path, "src/core/New.h");
	EXPECT_TRUE(IsKind(status.files[1], ChangeKind::Added));
	EXPECT_EQ(status.files[2].path, "notes.txt");
	EXPECT_TRUE(IsKind(status.files[2], ChangeKind::Untracked));
	EXPECT_EQ(status.files[3].path, "build/");
	EXPECT_TRUE(IsKind(status.files[3], ChangeKind::Untracked));
}


TEST(GitStatusInitialCommit)
{
	RepositoryStatus status;
	EXPECT_TRUE(ParseGitStatus("# branch.oid (initial)\n# branch.head dev\n"
		"? main.cpp\n", status));
	EXPECT_EQ(status.branch, "dev");
	EXPECT_EQ(status.upstream, "");
	EXPECT_EQ(status.ahead, 0);
	EXPECT_EQ(status.behind, 0);
	EXPECT_EQ(status.files.size(), 1u);
}


TEST(GitStatusDetachedHead)
{
	RepositoryStatus status;
	EXPECT_TRUE(ParseGitStatus(std::string("# branch.oid ") + kSampleHash
		+ "\n# branch.head (detached)\n", status));
	EXPECT_EQ(status.branch, "(detached)");
	EXPECT_EQ(status.upstream, "");
	EXPECT_TRUE(status.files.empty());
}


TEST(GitStatusEmptyOutput)
{
	RepositoryStatus status;
	status.branch = "stale";
	EXPECT_TRUE(ParseGitStatus("", status));
	EXPECT_EQ(status.branch, "");
	EXPECT_TRUE(status.files.empty());
}


TEST(GitStatusPathWithSpaces)
{
	ChangedFile file = ParseOne(OrdinaryEntry("MM", "docs/read me  now.txt"));
	EXPECT_EQ(file.path, "docs/read me  now.txt");
	EXPECT_EQ(file.indexStatus, 'M');
	EXPECT_EQ(file.workTreeStatus, 'M');
}


TEST(GitStatusRenameEntry)
{
	ChangedFile file = ParseOne(std::string("2 R. N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash
		+ " R100 src/new name.cpp\tsrc/old name.cpp\n");
	EXPECT_TRUE(IsKind(file, ChangeKind::Renamed));
	EXPECT_EQ(file.path, "src/new name.cpp");
	EXPECT_EQ(file.originalPath, "src/old name.cpp");
	EXPECT_EQ(file.indexStatus, 'R');
	EXPECT_EQ(file.workTreeStatus, '.');

	ChangedFile copy = ParseOne(std::string("2 C. N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash + " C75 b.c\ta.c");
	EXPECT_TRUE(IsKind(copy, ChangeKind::Copied));
	EXPECT_EQ(copy.path, "b.c");
	EXPECT_EQ(copy.originalPath, "a.c");
}


TEST(GitStatusRenameWithoutTab)
{
	RepositoryStatus status;
	EXPECT_FALSE(ParseGitStatus(std::string("2 R. N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash + " R100 new.c old.c\n", status));
}


TEST(GitStatusUnmergedEntry)
{
	ChangedFile file = ParseOne(std::string("u UU N... 100644 100644 100644 ")
		+ "100644 " + kSampleHash + " " + kSampleHash + " " + kSampleHash
		+ " src/conflict file.cpp\n");
	EXPECT_TRUE(IsKind(file, ChangeKind::Unmerged));
	EXPECT_EQ(file.path, "src/conflict file.cpp");
	EXPECT_EQ(file.indexStatus, 'U');
	EXPECT_EQ(file.workTreeStatus, 'U');
}


TEST(GitStatusUntrackedAndIgnored)
{
	RepositoryStatus status;
	EXPECT_TRUE(ParseGitStatus("? new file.c\n! objects.x86_64/\n", status));
	EXPECT_EQ(status.files.size(), 2u);
	if (status.files.size() != 2)
		return;
	EXPECT_EQ(status.files[0].path, "new file.c");
	EXPECT_EQ(status.files[0].indexStatus, '?');
	EXPECT_EQ(status.files[0].workTreeStatus, '?');
	EXPECT_TRUE(IsKind(status.files[0], ChangeKind::Untracked));
	EXPECT_EQ(status.files[1].path, "objects.x86_64/");
	EXPECT_EQ(status.files[1].indexStatus, '!');
	EXPECT_TRUE(IsKind(status.files[1], ChangeKind::Ignored));
}


TEST(GitStatusQuotedPath)
{
	ChangedFile file = ParseOne("? \"tab\\there \\\"q\\\" caf\\303\\251"
		"\\\\x.c\"\n");
	EXPECT_EQ(file.path, "tab\there \"q\" caf\xC3\xA9\\x.c");

	ChangedFile renamed = ParseOne(std::string("2 R. N... 100644 100644 ")
		+ "100644 " + kSampleHash + " " + kSampleHash
		+ " R90 \"new\\nline.c\"\t\"old\\001.c\"\n");
	EXPECT_EQ(renamed.path, "new\nline.c");
	EXPECT_EQ(renamed.originalPath, "old\001.c");
}


TEST(GitStatusUnquoteGitPath)
{
	EXPECT_EQ(UnquoteGitPath("plain.c"), "plain.c");
	EXPECT_EQ(UnquoteGitPath("\"\""), "");
	EXPECT_EQ(UnquoteGitPath("\""), "\"");
	EXPECT_EQ(UnquoteGitPath("\"a\\tb.c\""), "a\tb.c");
	EXPECT_EQ(UnquoteGitPath("\"\\\\\\\"\\r\""), "\\\"\r");
	EXPECT_EQ(UnquoteGitPath("\"\\1011\""), "A1");
	EXPECT_EQ(UnquoteGitPath("\"end\\\""), "end\\");
}


TEST(GitStatusUnknownHeaderIgnored)
{
	RepositoryStatus status;
	EXPECT_TRUE(ParseGitStatus("# branch.head main\n# stash 3\n"
		"# future.header some value\n#\n" + OrdinaryEntry(".M", "a.c"),
		status));
	EXPECT_EQ(status.branch, "main");
	EXPECT_EQ(status.files.size(), 1u);
}


TEST(GitStatusMalformedLines)
{
	RepositoryStatus status;
	EXPECT_FALSE(ParseGitStatus("1 .M N... 100644 100644\n", status));
	EXPECT_FALSE(ParseGitStatus(std::string("1 .M N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash + "\n", status));
	EXPECT_FALSE(ParseGitStatus(std::string("1 M N... 100644 100644 100644 ")
		+ kSampleHash + " " + kSampleHash + " a.c\n", status));
	EXPECT_FALSE(ParseGitStatus("?\n", status));
	EXPECT_FALSE(ParseGitStatus("x something\n", status));
	EXPECT_FALSE(ParseGitStatus("# branch.ab ahead behind\n", status));
}


TEST(GitStatusCarriageReturns)
{
	RepositoryStatus status;
	EXPECT_TRUE(ParseGitStatus("# branch.head main\r\n? a.c\r\n", status));
	EXPECT_EQ(status.branch, "main");
	EXPECT_EQ(status.files.size(), 1u);
	if (status.files.size() == 1)
		EXPECT_EQ(status.files[0].path, "a.c");
}


TEST(GitStatusKindTable)
{
	EXPECT_TRUE(KindOf(".M") == ChangeKind::Modified);
	EXPECT_TRUE(KindOf("M.") == ChangeKind::Modified);
	EXPECT_TRUE(KindOf("MM") == ChangeKind::Modified);
	EXPECT_TRUE(KindOf("A.") == ChangeKind::Added);
	EXPECT_TRUE(KindOf("AM") == ChangeKind::Added);
	EXPECT_TRUE(KindOf("AD") == ChangeKind::Deleted);
	EXPECT_TRUE(KindOf(".D") == ChangeKind::Deleted);
	EXPECT_TRUE(KindOf("D.") == ChangeKind::Deleted);
	EXPECT_TRUE(KindOf("R.") == ChangeKind::Renamed);
	EXPECT_TRUE(KindOf("RM") == ChangeKind::Renamed);
	EXPECT_TRUE(KindOf("C.") == ChangeKind::Copied);
	EXPECT_TRUE(KindOf("T.") == ChangeKind::TypeChanged);
	EXPECT_TRUE(KindOf(".T") == ChangeKind::TypeChanged);
}


TEST(GitStatusChangeBadge)
{
	EXPECT_EQ(ChangeBadge(ChangeKind::Modified), 'M');
	EXPECT_EQ(ChangeBadge(ChangeKind::Added), 'A');
	EXPECT_EQ(ChangeBadge(ChangeKind::Deleted), 'D');
	EXPECT_EQ(ChangeBadge(ChangeKind::Renamed), 'R');
	EXPECT_EQ(ChangeBadge(ChangeKind::Copied), 'C');
	EXPECT_EQ(ChangeBadge(ChangeKind::TypeChanged), 'T');
	EXPECT_EQ(ChangeBadge(ChangeKind::Untracked), '?');
	EXPECT_EQ(ChangeBadge(ChangeKind::Ignored), '!');
	EXPECT_EQ(ChangeBadge(ChangeKind::Unmerged), 'U');
}


TEST(GitStatusCommands)
{
	Command root = GitRootCommand("/boot/home/project");
	EXPECT_EQ(root.workingDirectory, "/boot/home/project");
	EXPECT_TRUE(root.arguments == std::vector<std::string>(
		{"git", "rev-parse", "--show-toplevel"}));

	Command status = GitStatusCommand("/boot/home/project/sub");
	EXPECT_EQ(status.workingDirectory, "/boot/home/project/sub");
	EXPECT_TRUE(status.arguments == std::vector<std::string>({"git", "-c",
		"core.quotepath=off", "status", "--porcelain=v2", "--branch",
		"--untracked-files=normal"}));

	Command add = GitAddCommand("/boot/home/repo", {"a b.c", "dir/"});
	EXPECT_EQ(add.workingDirectory, "/boot/home/repo");
	EXPECT_TRUE(add.arguments == std::vector<std::string>(
		{"git", "add", "-A", "--", "a b.c", "dir/"}));

	Command commit = GitCommitCommand("/boot/home/repo",
		"Fix \"quoted\" things", {"-dash.c", "x.c"});
	EXPECT_EQ(commit.workingDirectory, "/boot/home/repo");
	EXPECT_TRUE(commit.arguments == std::vector<std::string>({"git",
		"commit", "-m", "Fix \"quoted\" things", "--", "-dash.c", "x.c"}));
}
