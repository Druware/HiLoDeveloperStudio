/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "SymbolIndex.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


// Universal Ctags 6.1 output for -n --fields=+nK --sort=no, plus an
// Exuberant Ctags line with a single-letter kind and one with "kind:" and a
// search pattern that contains a tab.
static const char* const kSampleOutput =
	"!_TAG_FILE_FORMAT\t2\t/extended format; --format=1 will not append ;\" "
		"to lines/\n"
	"!_TAG_PROGRAM_NAME\tUniversal Ctags\t/Derived from Exuberant Ctags/\n"
	"MainWindow\tsrc/ui/MainWindow.h\t42;\"\tclass\tline:42\n"
	"_Log\tsrc/ui/MainWindow.cpp\t120;\"\tfunction\tline:120"
		"\tclass:MainWindow\ttyperef:typename:void\n"
	"kMsgRun\tsrc/app/Messages.h\t20;\"\tenumerator\tline:20"
		"\tenum:__anon1234abcd0103\n"
	"fCount\tsrc/ui/Foo.h\t12;\"\tmember\tline:12\tclass:Foo"
		"\ttyperef:typename:int32\taccess:private\n"
	"MAX_SIZE\tsrc/core/X.h\t7;\"\tmacro\tline:7\tfile:\n"
	"stdio.h\tsrc/main.c\t3;\"\theader\tline:3\n"
	"main\tsrc/main.c\t/^main(int argc, char** argv)$/;\"\tf\tline:5\n"
	"Run\tsrc/a.cpp\t/^\tRun();$/;\"\tkind:function\tline:9\tclass:App\n";


// "scope::name kind path:line", so failures print readably.
static std::string
Describe(const IndexedSymbol& symbol)
{
	std::string name = symbol.scope.empty()
		? symbol.name : symbol.scope + "::" + symbol.name;
	return name + " " + symbol.kind + " " + symbol.path + ":"
		+ std::to_string(symbol.line);
}


static std::string
Describe(const std::vector<IndexedSymbol>& symbols)
{
	std::string description;
	for (const IndexedSymbol& symbol : symbols) {
		if (!description.empty())
			description += "; ";
		description += Describe(symbol);
	}
	return description;
}


static std::string
ParsedLine(const std::string& line)
{
	IndexedSymbol symbol;
	if (!ParseCtagsLine(line, symbol))
		return "(rejected)";
	return Describe(symbol);
}


static IndexedSymbol
MakeSymbol(const char* name, const char* scope, const char* path,
	int32_t line)
{
	IndexedSymbol symbol;
	symbol.name = name;
	symbol.kind = "function";
	symbol.scope = scope;
	symbol.path = path;
	symbol.line = line;
	return symbol;
}


static bool
WriteFile(const std::string& path, const std::string& text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
	return file.good();
}


TEST(SymbolIndexParsesUniversalCtagsLines)
{
	EXPECT_EQ(ParsedLine("MainWindow\tsrc/ui/MainWindow.h\t42;\"\tclass"
		"\tline:42"), "MainWindow class src/ui/MainWindow.h:42");
	EXPECT_EQ(ParsedLine("_Log\tsrc/ui/MainWindow.cpp\t120;\"\tfunction"
		"\tline:120\tclass:MainWindow\ttyperef:typename:void"),
		"MainWindow::_Log function src/ui/MainWindow.cpp:120");
	EXPECT_EQ(ParsedLine("fCount\tsrc/ui/Foo.h\t12;\"\tmember\tline:12"
		"\tclass:Foo\ttyperef:typename:int32\taccess:private"),
		"Foo::fCount member src/ui/Foo.h:12");
	EXPECT_EQ(ParsedLine("MAX_SIZE\tsrc/core/X.h\t7;\"\tmacro\tline:7"
		"\tfile:"), "MAX_SIZE macro src/core/X.h:7");

	// The header kind is parsed; ParseCtagsOutput() drops it.
	EXPECT_EQ(ParsedLine("stdio.h\tsrc/main.c\t3;\"\theader\tline:3"),
		"stdio.h header src/main.c:3");
}


TEST(SymbolIndexAnonymousScopeIsEmpty)
{
	IndexedSymbol symbol;
	EXPECT_TRUE(ParseCtagsLine("kMsgRun\tsrc/app/Messages.h\t20;\""
		"\tenumerator\tline:20\tenum:__anon1234abcd0103", symbol));
	EXPECT_EQ(symbol.name, "kMsgRun");
	EXPECT_EQ(symbol.kind, "enumerator");
	EXPECT_EQ(symbol.scope, "");
	EXPECT_EQ(symbol.path, "src/app/Messages.h");
	EXPECT_EQ(symbol.line, 20);
}


TEST(SymbolIndexParsesExuberantCtagsLines)
{
	// A single-letter kind and a search pattern instead of a line number.
	EXPECT_EQ(ParsedLine("main\tsrc/main.c\t/^main(int argc, char** argv)$/;\""
		"\tf\tline:5"), "main function src/main.c:5");

	// "kind:" and a pattern that contains a raw tab.
	IndexedSymbol symbol;
	EXPECT_TRUE(ParseCtagsLine("Run\tsrc/a.cpp\t/^\tRun();$/;\""
		"\tkind:function\tline:9\tclass:App", symbol));
	EXPECT_EQ(symbol.name, "Run");
	EXPECT_EQ(symbol.kind, "function");
	EXPECT_EQ(symbol.scope, "App");
	EXPECT_EQ(symbol.path, "src/a.cpp");
	EXPECT_EQ(symbol.line, 9);

	EXPECT_EQ(ParsedLine("Data\tsrc/a.h\t/^struct Data {$/;\"\ts\tline:4"),
		"Data struct src/a.h:4");
	EXPECT_EQ(ParsedLine("Odd\tsrc/a.h\t4;\"\tq"), "Odd q src/a.h:4");
}


TEST(SymbolIndexLineNumberSources)
{
	// Without "line:" the numeric ex command gives the line.
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t17;\"\tclass"), "Foo class src/a.h:17");
	// --format=1: no ;" and no extension fields, so no kind either.
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t17"), "Foo  src/a.h:17");
	// "line:" wins over the ex command.
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t17;\"\tclass\tline:18"),
		"Foo class src/a.h:18");
	// A pattern and no "line:" field: no usable line number.
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t/^class Foo$/;\"\tclass"),
		"(rejected)");
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t0;\"\tclass"), "(rejected)");
	// An unusable "line:" falls back to the ex command.
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t7;\"\tclass\tline:x"),
		"Foo class src/a.h:7");
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t/^class Foo$/;\"\tclass\tline:x"),
		"(rejected)");
}


TEST(SymbolIndexScopeField)
{
	EXPECT_EQ(ParsedLine("Inner\tsrc/a.h\t3;\"\tclass\tline:3"
		"\tscope:namespace:Outer::Middle"),
		"Outer::Middle::Inner class src/a.h:3");
	EXPECT_EQ(ParsedLine("Value\tsrc/a.h\t5;\"\tmember\tline:5"
		"\tstruct:Outer::Data"), "Outer::Data::Value member src/a.h:5");
	EXPECT_EQ(ParsedLine("Value\tsrc/a.h\t5;\"\tmember\tline:5"
		"\tunion:__anon99"), "Value member src/a.h:5");
	EXPECT_EQ(ParsedLine("Step\tsrc/a.cpp\t8;\"\tlocal\tline:8"
		"\tfunction:Run"), "Run::Step local src/a.cpp:8");

	// Anonymous parts inside a scope are removed too.
	EXPECT_EQ(ParsedLine("kRed\tsrc/a.h\t28;\"\tenumerator\tline:28"
		"\tenum:HaikuCode::__anon6870ab340103"),
		"HaikuCode::kRed enumerator src/a.h:28");
	EXPECT_EQ(ParsedLine("x\tsrc/a.h\t9;\"\tmember\tline:9"
		"\tunion:Outer::__anon1a2b::__anon3c4d::Inner"),
		"Outer::Inner::x member src/a.h:9");
}


TEST(SymbolIndexDropsAnonymousSymbols)
{
	// Universal Ctags 6.1 lines for an anonymous enum, its enumerator and a
	// lambda in a constructor.
	EXPECT_EQ(Describe(ParseCtagsOutput(
		"__anonf4de8f970103\tsrc/ui/MainWindow.cpp\t57;\"\tenum\tline:57"
			"\tfile:\n"
		"kNavigatorPane\tsrc/ui/MainWindow.cpp\t58;\"\tenumerator\tline:58"
			"\tenum:__anonf4de8f970103\tfile:\n"
		"MainWindow\tsrc/ui/MainWindow.cpp\t128;\"\tfunction\tline:128"
			"\tclass:MainWindow\n"
		"__anonf4de8f970302\tsrc/ui/MainWindow.cpp\t187;\"\tfunction"
			"\tline:187\tfunction:MainWindow::MainWindow\tfile:\n")),
		"kNavigatorPane enumerator src/ui/MainWindow.cpp:58; "
		"MainWindow::MainWindow function src/ui/MainWindow.cpp:128");

	// ParseCtagsLine() itself still parses them.
	EXPECT_EQ(ParsedLine("__anon99\tsrc/a.h\t3;\"\tstruct\tline:3"),
		"__anon99 struct src/a.h:3");
}


TEST(SymbolIndexRejectsMalformedLines)
{
	EXPECT_EQ(ParsedLine(""), "(rejected)");
	EXPECT_EQ(ParsedLine("!_TAG_FILE_SORTED\t0\t/0=unsorted/"), "(rejected)");
	EXPECT_EQ(ParsedLine("ctags: Warning: cannot open input file"),
		"(rejected)");
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h"), "(rejected)");
	EXPECT_EQ(ParsedLine("\tsrc/a.h\t3;\"\tclass"), "(rejected)");
	EXPECT_EQ(ParsedLine("Foo\t\t3;\"\tclass"), "(rejected)");
	EXPECT_EQ(ParsedLine("Foo\tsrc/a.h\t3;\"\tclass\r"),
		"Foo class src/a.h:3");
}


TEST(SymbolIndexParsesWholeOutput)
{
	std::vector<IndexedSymbol> symbols = ParseCtagsOutput(kSampleOutput);
	EXPECT_EQ(Describe(symbols),
		"MainWindow class src/ui/MainWindow.h:42; "
		"MainWindow::_Log function src/ui/MainWindow.cpp:120; "
		"kMsgRun enumerator src/app/Messages.h:20; "
		"Foo::fCount member src/ui/Foo.h:12; "
		"MAX_SIZE macro src/core/X.h:7; "
		"main function src/main.c:5; "
		"App::Run function src/a.cpp:9");

	EXPECT_EQ(Describe(ParseCtagsOutput(
		"Step\tsrc/a.cpp\t8;\"\tl\tline:8\tfunction:Run\n"
		"Run\tsrc/a.cpp\t6;\"\tfunction\tline:6\n"
		"string\tsrc/a.cpp\t1;\"\th\tline:1")),
		"Run function src/a.cpp:6");
	EXPECT_TRUE(ParseCtagsOutput("").empty());
}


TEST(SymbolIndexSourceFiles)
{
	std::vector<std::string> paths = { "src/main.cpp", "Makefile",
		"README.md", "src/a.c", "src/b.cc", "src/c.cxx", "inc/d.h",
		"inc/e.hh", "inc/f.hpp", "inc/g.hxx", "resources/App.rdef",
		"src.cpp/notes", "src/main.cpp.orig", "docs/x.H" };
	std::vector<std::string> expected = { "src/main.cpp", "src/a.c",
		"src/b.cc", "src/c.cxx", "inc/d.h", "inc/e.hh", "inc/f.hpp",
		"inc/g.hxx" };
	EXPECT_TRUE(SymbolSourceFiles(paths) == expected);
	EXPECT_TRUE(SymbolSourceFiles({}).empty());
}


TEST(SymbolIndexCtagsCommand)
{
	Command command = CtagsCommand("/boot/home/Project",
		{ "src/a.cpp", "src/a.h" });
	EXPECT_EQ(command.workingDirectory, "/boot/home/Project");
	std::vector<std::string> expected = { "ctags", "-n", "--fields=+nK",
		"--sort=no", "-f", "-", "src/a.cpp", "src/a.h" };
	EXPECT_TRUE(command.arguments == expected);
	EXPECT_EQ(command.arguments.size(), expected.size());
}


TEST(SymbolIndexFilter)
{
	std::vector<IndexedSymbol> symbols = {
		MakeSymbol("MessageReceived", "MainWindow", "src/a.cpp", 10),
		MakeSymbol("_Log", "MainWindow", "src/a.cpp", 20),
		MakeSymbol("Helper", "", "src/b.cpp", 5),
		MakeSymbol("Inner", "Outer", "src/c.h", 3)
	};

	EXPECT_EQ(FilterSymbols(symbols, "").size(), 4u);
	EXPECT_EQ(Describe(FilterSymbols(symbols, "mainwindow")),
		"MainWindow::MessageReceived function src/a.cpp:10; "
		"MainWindow::_Log function src/a.cpp:20");
	EXPECT_EQ(Describe(FilterSymbols(symbols, "w::_l")),
		"MainWindow::_Log function src/a.cpp:20");
	EXPECT_EQ(Describe(FilterSymbols(symbols, "HELP")),
		"Helper function src/b.cpp:5");
	EXPECT_EQ(Describe(FilterSymbols(symbols, "r::i")),
		"Outer::Inner function src/c.h:3");
	EXPECT_TRUE(FilterSymbols(symbols, "::Helper").empty());
	EXPECT_TRUE(FilterSymbols(symbols, "src").empty());
}


TEST(SymbolIndexSort)
{
	std::vector<IndexedSymbol> symbols = {
		MakeSymbol("beta", "", "src/b.cpp", 4),
		MakeSymbol("Alpha", "", "src/b.cpp", 9),
		MakeSymbol("alpha", "", "src/a.cpp", 30),
		MakeSymbol("ALPHA", "", "src/a.cpp", 2),
		MakeSymbol("_under", "", "src/a.cpp", 1),
		MakeSymbol("Beta", "Scope", "src/a.cpp", 7),
		MakeSymbol("alphabet", "", "src/a.cpp", 1)
	};
	SortSymbols(symbols);
	// '_' sorts before the letters, as in ASCII.
	EXPECT_EQ(Describe(symbols),
		"_under function src/a.cpp:1; "
		"ALPHA function src/a.cpp:2; "
		"alpha function src/a.cpp:30; "
		"Alpha function src/b.cpp:9; "
		"alphabet function src/a.cpp:1; "
		"Scope::Beta function src/a.cpp:7; "
		"beta function src/b.cpp:4");
}


TEST(SymbolIndexScanFilesFallback)
{
	std::string directory = FreshDirectory("SymbolIndexScan");
	EXPECT_TRUE(!directory.empty());
	if (directory.empty())
		return;
	std::string command = "mkdir -p '" + directory + "/src'";
	EXPECT_EQ(std::system(command.c_str()), 0);

	EXPECT_TRUE(WriteFile(directory + "/src/Widget.h",
		"#ifndef WIDGET_H\n"
		"#define WIDGET_H\n"
		"\n"
		"\n"
		"namespace Toolkit {\n"
		"\n"
		"\n"
		"class Widget {\n"
		"public:\n"
		"\tvoid Draw();\n"
		"};\n"
		"\n"
		"\n"
		"} // namespace Toolkit\n"
		"\n"
		"\n"
		"#endif\n"));
	EXPECT_TRUE(WriteFile(directory + "/src/main.c",
		"#include <stdio.h>\n"
		"\n"
		"\n"
		"struct Point {\n"
		"\tint x;\n"
		"};\n"
		"\n"
		"\n"
		"int\n"
		"main(int argc, char** argv)\n"
		"{\n"
		"\treturn 0;\n"
		"}\n"));

	std::vector<IndexedSymbol> symbols = ScanFilesForSymbols(directory,
		{ "src/Widget.h", "src/missing.cpp", "src/main.c" });
	EXPECT_EQ(Describe(symbols),
		"WIDGET_H macro src/Widget.h:2; "
		"Toolkit namespace src/Widget.h:5; "
		"Widget class src/Widget.h:8; "
		"Point struct src/main.c:4; "
		"main function src/main.c:10");
	for (const IndexedSymbol& symbol : symbols)
		EXPECT_TRUE(symbol.scope.empty());

	EXPECT_TRUE(ScanFilesForSymbols(directory, { "src/missing.cpp" })
		.empty());
}
