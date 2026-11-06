/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SymbolIndexTest.h"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "SymbolIndex.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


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


SymbolIndexTest::SymbolIndexTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
SymbolIndexTest::TestParsesUniversalCtagsLines()
{
	CPPUNIT_ASSERT_EQUAL(std::string("MainWindow class src/ui/MainWindow.h:42"),
		ParsedLine("MainWindow\tsrc/ui/MainWindow.h\t42;\"\tclass"
			"\tline:42"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("MainWindow::_Log function src/ui/MainWindow.cpp:120"),
		ParsedLine("_Log\tsrc/ui/MainWindow.cpp\t120;\"\tfunction"
			"\tline:120\tclass:MainWindow\ttyperef:typename:void"));
	CPPUNIT_ASSERT_EQUAL(std::string("Foo::fCount member src/ui/Foo.h:12"),
		ParsedLine("fCount\tsrc/ui/Foo.h\t12;\"\tmember\tline:12"
			"\tclass:Foo\ttyperef:typename:int32\taccess:private"));
	CPPUNIT_ASSERT_EQUAL(std::string("MAX_SIZE macro src/core/X.h:7"),
		ParsedLine("MAX_SIZE\tsrc/core/X.h\t7;\"\tmacro\tline:7"
			"\tfile:"));

	// The header kind is parsed; ParseCtagsOutput() drops it.
	CPPUNIT_ASSERT_EQUAL(std::string("stdio.h header src/main.c:3"),
		ParsedLine("stdio.h\tsrc/main.c\t3;\"\theader\tline:3"));
}


void
SymbolIndexTest::TestAnonymousScopeIsEmpty()
{
	IndexedSymbol symbol;
	CPPUNIT_ASSERT(ParseCtagsLine("kMsgRun\tsrc/app/Messages.h\t20;\""
		"\tenumerator\tline:20\tenum:__anon1234abcd0103", symbol));
	CPPUNIT_ASSERT_EQUAL(std::string("kMsgRun"), symbol.name);
	CPPUNIT_ASSERT_EQUAL(std::string("enumerator"), symbol.kind);
	CPPUNIT_ASSERT_EQUAL(std::string(""), symbol.scope);
	CPPUNIT_ASSERT_EQUAL(std::string("src/app/Messages.h"), symbol.path);
	CPPUNIT_ASSERT_EQUAL(20, symbol.line);
}


void
SymbolIndexTest::TestParsesExuberantCtagsLines()
{
	// A single-letter kind and a search pattern instead of a line number.
	CPPUNIT_ASSERT_EQUAL(std::string("main function src/main.c:5"),
		ParsedLine("main\tsrc/main.c\t/^main(int argc, char** argv)$/;\""
			"\tf\tline:5"));

	// "kind:" and a pattern that contains a raw tab.
	IndexedSymbol symbol;
	CPPUNIT_ASSERT(ParseCtagsLine("Run\tsrc/a.cpp\t/^\tRun();$/;\""
		"\tkind:function\tline:9\tclass:App", symbol));
	CPPUNIT_ASSERT_EQUAL(std::string("Run"), symbol.name);
	CPPUNIT_ASSERT_EQUAL(std::string("function"), symbol.kind);
	CPPUNIT_ASSERT_EQUAL(std::string("App"), symbol.scope);
	CPPUNIT_ASSERT_EQUAL(std::string("src/a.cpp"), symbol.path);
	CPPUNIT_ASSERT_EQUAL(9, symbol.line);

	CPPUNIT_ASSERT_EQUAL(std::string("Data struct src/a.h:4"),
		ParsedLine("Data\tsrc/a.h\t/^struct Data {$/;\"\ts\tline:4"));
	CPPUNIT_ASSERT_EQUAL(std::string("Odd q src/a.h:4"),
		ParsedLine("Odd\tsrc/a.h\t4;\"\tq"));
}


void
SymbolIndexTest::TestLineNumberSources()
{
	// Without "line:" the numeric ex command gives the line.
	CPPUNIT_ASSERT_EQUAL(std::string("Foo class src/a.h:17"),
		ParsedLine("Foo\tsrc/a.h\t17;\"\tclass"));
	// --format=1: no ;" and no extension fields, so no kind either.
	CPPUNIT_ASSERT_EQUAL(std::string("Foo  src/a.h:17"),
		ParsedLine("Foo\tsrc/a.h\t17"));
	// "line:" wins over the ex command.
	CPPUNIT_ASSERT_EQUAL(std::string("Foo class src/a.h:18"),
		ParsedLine("Foo\tsrc/a.h\t17;\"\tclass\tline:18"));
	// A pattern and no "line:" field: no usable line number.
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("Foo\tsrc/a.h\t/^class Foo$/;\"\tclass"));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("Foo\tsrc/a.h\t0;\"\tclass"));
	// An unusable "line:" falls back to the ex command.
	CPPUNIT_ASSERT_EQUAL(std::string("Foo class src/a.h:7"),
		ParsedLine("Foo\tsrc/a.h\t7;\"\tclass\tline:x"));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("Foo\tsrc/a.h\t/^class Foo$/;\"\tclass\tline:x"));
}


void
SymbolIndexTest::TestScopeField()
{
	CPPUNIT_ASSERT_EQUAL(std::string("Outer::Middle::Inner class src/a.h:3"),
		ParsedLine("Inner\tsrc/a.h\t3;\"\tclass\tline:3"
			"\tscope:namespace:Outer::Middle"));
	CPPUNIT_ASSERT_EQUAL(std::string("Outer::Data::Value member src/a.h:5"),
		ParsedLine("Value\tsrc/a.h\t5;\"\tmember\tline:5"
			"\tstruct:Outer::Data"));
	CPPUNIT_ASSERT_EQUAL(std::string("Value member src/a.h:5"),
		ParsedLine("Value\tsrc/a.h\t5;\"\tmember\tline:5"
			"\tunion:__anon99"));
	CPPUNIT_ASSERT_EQUAL(std::string("Run::Step local src/a.cpp:8"),
		ParsedLine("Step\tsrc/a.cpp\t8;\"\tlocal\tline:8"
			"\tfunction:Run"));

	// Anonymous parts inside a scope are removed too.
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo::kRed enumerator src/a.h:28"),
		ParsedLine("kRed\tsrc/a.h\t28;\"\tenumerator\tline:28"
			"\tenum:HiLo::__anon6870ab340103"));
	CPPUNIT_ASSERT_EQUAL(std::string("Outer::Inner::x member src/a.h:9"),
		ParsedLine("x\tsrc/a.h\t9;\"\tmember\tline:9"
			"\tunion:Outer::__anon1a2b::__anon3c4d::Inner"));
}


void
SymbolIndexTest::TestDropsAnonymousSymbols()
{
	// Universal Ctags 6.1 lines for an anonymous enum, its enumerator and a
	// lambda in a constructor.
	CPPUNIT_ASSERT_EQUAL(
		std::string("kNavigatorPane enumerator src/ui/MainWindow.cpp:58; "
		"MainWindow::MainWindow function src/ui/MainWindow.cpp:128"),
		Describe(ParseCtagsOutput(
			"__anonf4de8f970103\tsrc/ui/MainWindow.cpp\t57;\"\tenum\tline:57"
				"\tfile:\n"
			"kNavigatorPane\tsrc/ui/MainWindow.cpp\t58;\"\tenumerator\tline:58"
				"\tenum:__anonf4de8f970103\tfile:\n"
			"MainWindow\tsrc/ui/MainWindow.cpp\t128;\"\tfunction\tline:128"
				"\tclass:MainWindow\n"
			"__anonf4de8f970302\tsrc/ui/MainWindow.cpp\t187;\"\tfunction"
				"\tline:187\tfunction:MainWindow::MainWindow\tfile:\n")));

	// ParseCtagsLine() itself still parses them.
	CPPUNIT_ASSERT_EQUAL(std::string("__anon99 struct src/a.h:3"),
		ParsedLine("__anon99\tsrc/a.h\t3;\"\tstruct\tline:3"));
}


void
SymbolIndexTest::TestRejectsMalformedLines()
{
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"), ParsedLine(""));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("!_TAG_FILE_SORTED\t0\t/0=unsorted/"));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("ctags: Warning: cannot open input file"));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"), ParsedLine("Foo\tsrc/a.h"));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("\tsrc/a.h\t3;\"\tclass"));
	CPPUNIT_ASSERT_EQUAL(std::string("(rejected)"),
		ParsedLine("Foo\t\t3;\"\tclass"));
	CPPUNIT_ASSERT_EQUAL(std::string("Foo class src/a.h:3"),
		ParsedLine("Foo\tsrc/a.h\t3;\"\tclass\r"));
}


void
SymbolIndexTest::TestParsesWholeOutput()
{
	std::vector<IndexedSymbol> symbols = ParseCtagsOutput(kSampleOutput);
	CPPUNIT_ASSERT_EQUAL(std::string("MainWindow class src/ui/MainWindow.h:42; "
		"MainWindow::_Log function src/ui/MainWindow.cpp:120; "
		"kMsgRun enumerator src/app/Messages.h:20; "
		"Foo::fCount member src/ui/Foo.h:12; "
		"MAX_SIZE macro src/core/X.h:7; "
		"main function src/main.c:5; "
		"App::Run function src/a.cpp:9"),
		Describe(symbols));

	CPPUNIT_ASSERT_EQUAL(std::string("Run function src/a.cpp:6"),
		Describe(ParseCtagsOutput(
			"Step\tsrc/a.cpp\t8;\"\tl\tline:8\tfunction:Run\n"
			"Run\tsrc/a.cpp\t6;\"\tfunction\tline:6\n"
			"string\tsrc/a.cpp\t1;\"\th\tline:1")));
	CPPUNIT_ASSERT(ParseCtagsOutput("").empty());
}


void
SymbolIndexTest::TestSourceFiles()
{
	std::vector<std::string> paths = { "src/main.cpp", "Makefile",
		"README.md", "src/a.c", "src/b.cc", "src/c.cxx", "inc/d.h",
		"inc/e.hh", "inc/f.hpp", "inc/g.hxx", "resources/App.rdef",
		"src.cpp/notes", "src/main.cpp.orig", "docs/x.H" };
	std::vector<std::string> expected = { "src/main.cpp", "src/a.c",
		"src/b.cc", "src/c.cxx", "inc/d.h", "inc/e.hh", "inc/f.hpp",
		"inc/g.hxx" };
	CPPUNIT_ASSERT(SymbolSourceFiles(paths) == expected);
	CPPUNIT_ASSERT(SymbolSourceFiles({}).empty());
}


void
SymbolIndexTest::TestCtagsCommand()
{
	Command command = CtagsCommand("/boot/home/Project",
		{ "src/a.cpp", "src/a.h" });
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/Project"),
		command.workingDirectory);
	std::vector<std::string> expected = { "ctags", "-n", "--fields=+nKa",
		"--sort=no", "-f", "-", "src/a.cpp", "src/a.h" };
	CPPUNIT_ASSERT(command.arguments == expected);
	CPPUNIT_ASSERT_EQUAL(command.arguments.size(), expected.size());

	Command headers = HeaderCtagsCommand("/boot/system/develop/headers/os",
		"/tmp/headers.tags");
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/system/develop/headers/os"),
		headers.workingDirectory);
	CPPUNIT_ASSERT(headers.arguments == (std::vector<std::string>{ "ctags",
		"-R", "-n", "--fields=+nKSa", "--kinds-C++=+p", "--sort=no",
		"--languages=C++", "--langmap=C++:+.h", "-f", "/tmp/headers.tags",
		"." }));

	// Its lines, as Universal Ctags 6.1 wrote them for the Haiku headers.
	IndexedSymbol symbol;
	CPPUNIT_ASSERT(ParseCtagsLine("SetTitle\tinterface/Window.h\t207;\"\t"
		"prototype\tline:207\tclass:BWindow\ttyperef:typename:void\t"
		"access:public\tsignature:(const char * title)", symbol));
	CPPUNIT_ASSERT_EQUAL(std::string("public"), symbol.access);
	CPPUNIT_ASSERT_EQUAL(std::string("SetTitle"), symbol.name);
	CPPUNIT_ASSERT_EQUAL(std::string("prototype"), symbol.kind);
	CPPUNIT_ASSERT_EQUAL(std::string("BWindow"), symbol.scope);
	CPPUNIT_ASSERT_EQUAL(std::string("interface/Window.h"), symbol.path);
	CPPUNIT_ASSERT_EQUAL(207, (int)symbol.line);
	CPPUNIT_ASSERT(ParseCtagsLine("B_TITLED_WINDOW\tinterface/Window.h\t"
		"29;\"\tenumerator\tline:29\tenum:window_type", symbol));
	CPPUNIT_ASSERT_EQUAL(std::string("enumerator"), symbol.kind);
	CPPUNIT_ASSERT_EQUAL(std::string("window_type"), symbol.scope);
	CPPUNIT_ASSERT_EQUAL(std::string(""), symbol.access);
	CPPUNIT_ASSERT(ParseCtagsLine("fTitle\tinterface/Window.h\t371;\"\t"
		"member\tline:371\tclass:BWindow\ttyperef:typename:char *\t"
		"access:private", symbol));
	CPPUNIT_ASSERT_EQUAL(std::string("private"), symbol.access);
}


void
SymbolIndexTest::TestFilter()
{
	std::vector<IndexedSymbol> symbols = {
		MakeSymbol("MessageReceived", "MainWindow", "src/a.cpp", 10),
		MakeSymbol("_Log", "MainWindow", "src/a.cpp", 20),
		MakeSymbol("Helper", "", "src/b.cpp", 5),
		MakeSymbol("Inner", "Outer", "src/c.h", 3)
	};

	CPPUNIT_ASSERT_EQUAL(size_t(4), FilterSymbols(symbols, "").size());
	CPPUNIT_ASSERT_EQUAL(
		std::string("MainWindow::MessageReceived function src/a.cpp:10; "
		"MainWindow::_Log function src/a.cpp:20"),
		Describe(FilterSymbols(symbols, "mainwindow")));
	CPPUNIT_ASSERT_EQUAL(std::string("MainWindow::_Log function src/a.cpp:20"),
		Describe(FilterSymbols(symbols, "w::_l")));
	CPPUNIT_ASSERT_EQUAL(std::string("Helper function src/b.cpp:5"),
		Describe(FilterSymbols(symbols, "HELP")));
	CPPUNIT_ASSERT_EQUAL(std::string("Outer::Inner function src/c.h:3"),
		Describe(FilterSymbols(symbols, "r::i")));
	CPPUNIT_ASSERT(FilterSymbols(symbols, "::Helper").empty());
	CPPUNIT_ASSERT(FilterSymbols(symbols, "src").empty());
}


void
SymbolIndexTest::TestSort()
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
	CPPUNIT_ASSERT_EQUAL(std::string("_under function src/a.cpp:1; "
		"ALPHA function src/a.cpp:2; "
		"alpha function src/a.cpp:30; "
		"Alpha function src/b.cpp:9; "
		"alphabet function src/a.cpp:1; "
		"Scope::Beta function src/a.cpp:7; "
		"beta function src/b.cpp:4"),
		Describe(symbols));
}


void
SymbolIndexTest::TestScanFilesFallback()
{
	std::string directory = FreshDirectory("SymbolIndexScan");
	CPPUNIT_ASSERT(!directory.empty());
	std::string command = "mkdir -p '" + directory + "/src'";
	CPPUNIT_ASSERT_EQUAL(0, std::system(command.c_str()));

	CPPUNIT_ASSERT(WriteFile(directory + "/src/Widget.h",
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
	CPPUNIT_ASSERT(WriteFile(directory + "/src/main.c",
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
	CPPUNIT_ASSERT_EQUAL(std::string("WIDGET_H macro src/Widget.h:2; "
		"Toolkit namespace src/Widget.h:5; "
		"Widget class src/Widget.h:8; "
		"Point struct src/main.c:4; "
		"main function src/main.c:10"),
		Describe(symbols));
	for (const IndexedSymbol& symbol : symbols)
		CPPUNIT_ASSERT(symbol.scope.empty());

	CPPUNIT_ASSERT(ScanFilesForSymbols(directory, { "src/missing.cpp" })
		.empty());
}


static IndexedSymbol
Symbol(const char* name, const char* kind, const char* scope,
	const char* path, int32_t line)
{
	IndexedSymbol symbol;
	symbol.name = name;
	symbol.kind = kind;
	symbol.scope = scope;
	symbol.path = path;
	symbol.line = line;
	return symbol;
}


void
SymbolIndexTest::TestOutline()
{
	// In name order, as the navigator keeps them.
	std::vector<IndexedSymbol> symbols = {
		Symbol("_Log", "function", "App", "src/App.cpp", 30),
		Symbol("App", "class", "", "src/App.h", 5),
		Symbol("App", "function", "App", "src/App.cpp", 10),
		Symbol("Count", "function", "App::Inner", "src/App.h", 14),
		Symbol("fName", "member", "App", "src/App.h", 20),
		Symbol("Inner", "struct", "App", "src/App.h", 12),
		Symbol("main", "function", "", "src/App.cpp", 50),
		Symbol("Run", "function", "App", "src/App.h", 8)
	};
	const std::vector<SymbolNode> outline = BuildSymbolOutline(symbols);

	// The class of the header and the scope of the out-of-line members in
	// the .cpp are one node, beside main, in name order.
	CPPUNIT_ASSERT_EQUAL((size_t)2, outline.size());
	const SymbolNode& app = outline[0];
	CPPUNIT_ASSERT_EQUAL(std::string("App"), app.name);
	CPPUNIT_ASSERT(app.hasSymbol);
	CPPUNIT_ASSERT_EQUAL(std::string("class"), app.symbol.kind);
	CPPUNIT_ASSERT_EQUAL(std::string("src/App.h"), app.path);
	CPPUNIT_ASSERT_EQUAL((int32_t)5, app.line);
	CPPUNIT_ASSERT_EQUAL(std::string("main"), outline[1].name);
	CPPUNIT_ASSERT(outline[1].children.empty());

	// Its members from both files, by name ignoring case; the struct with
	// its own member.
	CPPUNIT_ASSERT_EQUAL((size_t)5, app.children.size());
	const char* names[] = { "_Log", "App", "fName", "Inner", "Run" };
	for (size_t i = 0; i < 5; i++)
		CPPUNIT_ASSERT_EQUAL(std::string(names[i]), app.children[i].name);
	CPPUNIT_ASSERT_EQUAL(std::string("src/App.cpp"), app.children[1].path);
	CPPUNIT_ASSERT_EQUAL((int32_t)10, app.children[1].line);
	CPPUNIT_ASSERT_EQUAL((size_t)1, app.children[3].children.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Count"),
		app.children[3].children[0].name);

	// A namespace in two files is one node with the first definition; a
	// function of its name stays beside it; a scope without a symbol goes
	// where its first member goes.
	const std::vector<SymbolNode> merged = BuildSymbolOutline({
		Symbol("Core", "namespace", "", "b.h", 1),
		Symbol("Core", "namespace", "", "a.h", 2),
		Symbol("Parse", "function", "Core", "a.h", 5),
		Symbol("Load", "function", "Core", "b.h", 3),
		Symbol("Core", "function", "", "c.cpp", 9),
		Symbol("y", "member", "Q", "d.h", 4)
	});
	CPPUNIT_ASSERT_EQUAL((size_t)3, merged.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Core"), merged[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("namespace"), merged[0].symbol.kind);
	CPPUNIT_ASSERT_EQUAL(std::string("a.h"), merged[0].path);
	CPPUNIT_ASSERT_EQUAL((size_t)2, merged[0].children.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Load"), merged[0].children[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("Parse"), merged[0].children[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("Core"), merged[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("function"), merged[1].symbol.kind);
	CPPUNIT_ASSERT(merged[1].children.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("Q"), merged[2].name);
	CPPUNIT_ASSERT(!merged[2].hasSymbol);
	CPPUNIT_ASSERT_EQUAL(std::string("d.h"), merged[2].path);
	CPPUNIT_ASSERT_EQUAL((int32_t)4, merged[2].line);

	CPPUNIT_ASSERT(BuildSymbolOutline({}).empty());
}


CppUnit::Test*
SymbolIndexTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("SymbolIndexTest");
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>(
		"ParsesUniversalCtagsLines",
		&SymbolIndexTest::TestParsesUniversalCtagsLines));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>(
		"AnonymousScopeIsEmpty", &SymbolIndexTest::TestAnonymousScopeIsEmpty));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>(
		"ParsesExuberantCtagsLines",
		&SymbolIndexTest::TestParsesExuberantCtagsLines));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("LineNumberSources",
		&SymbolIndexTest::TestLineNumberSources));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("ScopeField",
		&SymbolIndexTest::TestScopeField));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>(
		"DropsAnonymousSymbols", &SymbolIndexTest::TestDropsAnonymousSymbols));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>(
		"RejectsMalformedLines", &SymbolIndexTest::TestRejectsMalformedLines));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("ParsesWholeOutput",
		&SymbolIndexTest::TestParsesWholeOutput));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("SourceFiles",
		&SymbolIndexTest::TestSourceFiles));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("CtagsCommand",
		&SymbolIndexTest::TestCtagsCommand));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("Filter",
		&SymbolIndexTest::TestFilter));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("Sort",
		&SymbolIndexTest::TestSort));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("ScanFilesFallback",
		&SymbolIndexTest::TestScanFilesFallback));
	suite->addTest(new CppUnit::TestCaller<SymbolIndexTest>("Outline",
		&SymbolIndexTest::TestOutline));
	return suite;
}
