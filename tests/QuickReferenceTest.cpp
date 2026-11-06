/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "QuickReferenceTest.h"

#include <map>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "QuickReference.h"


using namespace HiLo;


typedef std::vector<std::string> Strings;


// HiLo's style for definitions: the comment above the return type, which
// has a line of its own.
static const char* kDefinition =
	"#include \"MainWindow.h\"\n"
	"\n"
	"\n"
	"// Shows the store and saves it.\n"
	"void\n"
	"MainWindow::_RefreshBreakpoints()\n"
	"{\n"
	"\t// Not the declaration's comment.\n"
	"\t_ShowBreakpoints();\n"
	"}\n";

// HiLo's style for headers: comments below the declaration, indented
// further.
static const char* kHeader =
	"class InspectorView : public BGroupView {\n"
	"public:\n"
	"\t\t\tvoid\t\t\t\tSetProjectFile(\n"
	"\t\t\t\t\t\t\t\t\tconst HiLo::Project* project,\n"
	"\t\t\t\t\t\t\t\t\tconst char* relativePath);\n"
	"\t\t\t\t\t\t\t\t\t// One check box per target under\n"
	"\t\t\t\t\t\t\t\t\t// Target Membership; NULL removes them.\n"
	"\t\t\tvoid\t\t\t\tClear();\n"
	"};\n";

// A Doxygen comment above a prototype with defaults, and an enum.
static const char* kSystemHeader =
	"enum window_type {\n"
	"\tB_TITLED_WINDOW = 1, // a window with a tab\n"
	"\tB_MODAL_WINDOW = 3\n"
	"};\n"
	"\n"
	"class BWindow : public BLooper {\n"
	"public:\n"
	"/*!\tSets the title.\n"
	"\t\\param title The new title.\n"
	"*/\n"
	"\tvoid\tSetTitle(const char* title, uint32 flags = 0,\n"
	"\t\t\t\twindow_type type = B_TITLED_WINDOW);\n"
	"};\n";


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


QuickReferenceTest::QuickReferenceTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
QuickReferenceTest::TestReferenceAt()
{
	const std::string call = "fWindow->SetTitle(\"x\");";
	SymbolReference reference = ReferenceAt(call, call.find("Title"));
	CPPUNIT_ASSERT_EQUAL(std::string("SetTitle"), reference.name);
	CPPUNIT_ASSERT_EQUAL(std::string(""), reference.qualifier);

	// The caret just after the name counts.
	reference = ReferenceAt(call, call.find('('));
	CPPUNIT_ASSERT_EQUAL(std::string("SetTitle"), reference.name);

	const std::string qualified = "x = HiLo::Settings::Load();";
	reference = ReferenceAt(qualified, qualified.find("Load") + 2);
	CPPUNIT_ASSERT_EQUAL(std::string("Load"), reference.name);
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo::Settings"), reference.qualifier);
	reference = ReferenceAt(qualified, qualified.find("Settings"));
	CPPUNIT_ASSERT_EQUAL(std::string("Settings"), reference.name);
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo"), reference.qualifier);

	// Keywords, numbers, punctuation and offsets past the end.
	CPPUNIT_ASSERT(ReferenceAt("return x;", 2).name.empty());
	CPPUNIT_ASSERT(ReferenceAt("a = 42;", 5).name.empty());
	CPPUNIT_ASSERT(ReferenceAt("a = b ;", 6).name.empty());
	CPPUNIT_ASSERT(ReferenceAt("", 0).name.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("end"),
		ReferenceAt("the end", 99).name);

	SymbolReference same;
	same.name = "Load";
	same.qualifier = "HiLo::Settings";
	CPPUNIT_ASSERT(ReferenceAt(qualified, qualified.find("Load")) == same);
}


void
QuickReferenceTest::TestDeclarations()
{
	Declaration definition = ReadDeclaration(kDefinition, 6, true);
	CPPUNIT_ASSERT_EQUAL(std::string("void MainWindow::_RefreshBreakpoints()"),
		definition.text);
	CPPUNIT_ASSERT_EQUAL(std::string("Shows the store and saves it."),
		definition.comment);
	CPPUNIT_ASSERT(definition.parameters.empty());

	Declaration header = ReadDeclaration(kHeader, 3, true);
	CPPUNIT_ASSERT_EQUAL(std::string("void SetProjectFile(const HiLo::Project* "
		"project, const char* relativePath)"), header.text);
	CPPUNIT_ASSERT(header.parameters == Strings({
		"const HiLo::Project* project", "const char* relativePath" }));
	CPPUNIT_ASSERT_EQUAL(std::string("One check box per target under\n"
		"Target Membership; NULL removes them."), header.comment);

	// The comment above belongs to the declaration before.
	Declaration clear = ReadDeclaration(kHeader, 8, true);
	CPPUNIT_ASSERT_EQUAL(std::string("void Clear()"), clear.text);
	CPPUNIT_ASSERT_EQUAL(std::string(""), clear.comment);

	Declaration prototype = ReadDeclaration(kSystemHeader, 11, true);
	CPPUNIT_ASSERT_EQUAL(std::string("void SetTitle(const char* title, "
		"uint32 flags = 0, window_type type = B_TITLED_WINDOW)"),
		prototype.text);
	CPPUNIT_ASSERT_EQUAL(std::string("Sets the title.\n"
		"\\param title The new title."), prototype.comment);
	CPPUNIT_ASSERT_EQUAL(size_t(3), prototype.parameters.size());

	Declaration enumerator = ReadDeclaration(kSystemHeader, 2, false);
	CPPUNIT_ASSERT_EQUAL(std::string("B_TITLED_WINDOW = 1"), enumerator.text);
	Declaration type = ReadDeclaration(kSystemHeader, 6, false);
	CPPUNIT_ASSERT_EQUAL(std::string("class BWindow : public BLooper"),
		type.text);

	CPPUNIT_ASSERT(ReadDeclaration(kSystemHeader, 0, true).text.empty());
	CPPUNIT_ASSERT(ReadDeclaration(kSystemHeader, 99, true).text.empty());
}


void
QuickReferenceTest::TestParameters()
{
	CPPUNIT_ASSERT(SplitParameters("void f(std::map<int, std::string> m, "
		"int (*hook)(int, int), const char* s = \"a, b\", char c = ',')")
		== Strings({ "std::map<int, std::string> m",
			"int (*hook)(int, int)", "const char* s = \"a, b\"",
			"char c = ','" }));
	CPPUNIT_ASSERT(SplitParameters("void f()").empty());
	CPPUNIT_ASSERT(SplitParameters("void f(void)").empty());
	CPPUNIT_ASSERT(SplitParameters("int x").empty());

	std::vector<IndexedSymbol> symbols = {
		Symbol("B_TITLED_WINDOW", "enumerator", "window_type", "a.h", 1),
		Symbol("window_type", "enum", "", "a.h", 1),
		Symbol("B_MODAL_WINDOW", "enumerator", "window_type", "a.h", 2),
		Symbol("kInner", "enumerator", "BView::mode", "b.h", 3),
		Symbol("kOther", "enumerator", "other_type", "b.h", 4)
	};
	CPPUNIT_ASSERT(EnumeratorsOf(symbols, "window_type")
		== Strings({ "B_TITLED_WINDOW", "B_MODAL_WINDOW" }));
	CPPUNIT_ASSERT(EnumeratorsOf(symbols, "mode") == Strings({ "kInner" }));
	CPPUNIT_ASSERT(EnumeratorsOf(symbols, "").empty());
}


void
QuickReferenceTest::TestLinks()
{
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/docs/api/classBWindow.html"),
		HaikuBookUrl(Symbol("BWindow", "class", "", "interface/Window.h",
			93)));
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/docs/api/classBWindow.html"),
		HaikuBookUrl(Symbol("SetTitle", "prototype", "BWindow",
			"interface/Window.h", 207)));
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/docs/api/Window_8h.html"),
		HaikuBookUrl(Symbol("B_TITLED_WINDOW", "enumerator", "window_type",
			"interface/Window.h", 29)));
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/docs/api/structapp__info.html"),
		HaikuBookUrl(Symbol("app_info", "struct", "", "app/Roster.h", 30)));
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/docs/api/support__defs_8h.html"),
		HaikuBookUrl(Symbol("status_t", "typedef", "",
			"support/support_defs.h", 20)));

	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/legacy-docs/bebook/BWindow.html"),
		BeBookUrl(Symbol("SetTitle", "prototype", "BWindow",
			"interface/Window.h", 207)));
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/legacy-docs/bebook/BView.html"),
		BeBookUrl(Symbol("BView", "class", "", "interface/View.h", 1)));
	CPPUNIT_ASSERT(BeBookUrl(Symbol("B_TITLED_WINDOW", "enumerator",
		"window_type", "interface/Window.h", 29)).empty());
	CPPUNIT_ASSERT(BeBookUrl(Symbol("Foo", "function", "BPrivate::Link",
		"a.h", 1)).empty());
}


void
QuickReferenceTest::TestFind()
{
	std::map<std::string, std::string> files = {
		{ "/project/src/MainWindow.cpp", kDefinition },
		{ "/project/src/MyWindow.cpp",
			"// The project's own.\nvoid\nMyWindow::SetTitle(int x)\n{\n}\n" },
		{ "/project/docs/guide.md",
			"# Guide\nCall SetTitle() to name it.\nNot SetTitleBar.\n" },
		{ "/headers/interface/Window.h", kSystemHeader }
	};
	QuickReferenceRequest request;
	request.readFile = [&files](const std::string& path, std::string& text) {
		auto found = files.find(path);
		if (found == files.end())
			return false;
		text = found->second;
		return true;
	};
	std::vector<IndexedSymbol> project = {
		Symbol("_RefreshBreakpoints", "function", "MainWindow",
			"src/MainWindow.cpp", 6)
	};
	std::vector<IndexedSymbol> system = {
		Symbol("window_type", "enum", "", "interface/Window.h", 1),
		// An anonymous enum in a class has the class as its scope.
		Symbol("kSecret", "enumerator", "uint32", "interface/Window.h", 9),
		Symbol("B_TITLED_WINDOW", "enumerator", "window_type",
			"interface/Window.h", 2),
		Symbol("B_MODAL_WINDOW", "enumerator", "window_type",
			"interface/Window.h", 3),
		Symbol("SetTitle", "prototype", "BWindow", "interface/Window.h", 11)
	};
	request.projectSymbols = &project;
	request.projectDirectory = "/project";
	request.systemSymbols = &system;
	request.systemDirectory = "/headers";
	request.documents = { "docs/guide.md" };

	// Nothing for no name.
	QuickReferenceResult result = FindQuickReference(request);
	CPPUNIT_ASSERT(result.entries.empty());
	CPPUNIT_ASSERT(result.documentMatches.empty());

	// Not in the project: the Haiku headers, with links and the options of
	// the enum parameter.
	request.reference.name = "SetTitle";
	result = FindQuickReference(request);
	CPPUNIT_ASSERT_EQUAL(size_t(1), result.entries.size());
	const ReferenceEntry& entry = result.entries[0];
	CPPUNIT_ASSERT(entry.system);
	CPPUNIT_ASSERT_EQUAL(std::string("Sets the title.\n"
		"\\param title The new title."), entry.declaration.comment);
	CPPUNIT_ASSERT_EQUAL(size_t(3), entry.parameters.size());
	CPPUNIT_ASSERT(entry.parameters[0].options.empty());
	// "uint32 flags = 0": uint32 is no enum.
	CPPUNIT_ASSERT(entry.parameters[1].options.empty());
	CPPUNIT_ASSERT(entry.parameters[2].options
		== Strings({ "B_TITLED_WINDOW", "B_MODAL_WINDOW" }));
	CPPUNIT_ASSERT_EQUAL(
		std::string("https://www.haiku-os.org/docs/api/classBWindow.html"),
		entry.haikuBookUrl);
	CPPUNIT_ASSERT(!entry.beBookUrl.empty());

	// The whole word only.
	CPPUNIT_ASSERT_EQUAL(size_t(1), result.documentMatches.size());
	CPPUNIT_ASSERT_EQUAL(std::string("docs/guide.md"),
		result.documentMatches[0].path);
	CPPUNIT_ASSERT_EQUAL(2, (int)result.documentMatches[0].line);
	CPPUNIT_ASSERT_EQUAL(std::string("Call SetTitle() to name it."),
		result.documentMatches[0].text);

	// The project's own comes first, unless the scope written before the
	// name is found in the Haiku headers only.
	project.push_back(Symbol("SetTitle", "function", "MyWindow",
		"src/MyWindow.cpp", 3));
	result = FindQuickReference(request);
	CPPUNIT_ASSERT_EQUAL(size_t(1), result.entries.size());
	CPPUNIT_ASSERT(!result.entries[0].system);
	CPPUNIT_ASSERT_EQUAL(std::string("void MyWindow::SetTitle(int x)"),
		result.entries[0].declaration.text);
	CPPUNIT_ASSERT_EQUAL(std::string("The project's own."),
		result.entries[0].declaration.comment);
	CPPUNIT_ASSERT(result.entries[0].haikuBookUrl.empty());

	request.reference.qualifier = "BWindow";
	result = FindQuickReference(request);
	CPPUNIT_ASSERT_EQUAL(size_t(1), result.entries.size());
	CPPUNIT_ASSERT(result.entries[0].system);

	// At most kMaxReferenceEntries, the others counted.
	request.reference.qualifier = "";
	for (int i = 0; i < 8; i++) {
		project.push_back(Symbol("SetTitle", "function", "Other",
			"src/missing.cpp", i + 1));
	}
	result = FindQuickReference(request);
	CPPUNIT_ASSERT_EQUAL(kMaxReferenceEntries, result.entries.size());
	CPPUNIT_ASSERT_EQUAL(size_t(3), result.moreEntries);
	// A file that cannot be read gives the bare name.
	CPPUNIT_ASSERT_EQUAL(std::string("SetTitle"),
		result.entries[1].declaration.text);

	// Private and protected members come after the others, private last,
	// so that the limit drops them first.
	project.clear();
	const char* accesses[] = { "private", "", "protected", "public",
		"private", "public", "public", "public", "public" };
	for (int i = 0; i < 9; i++) {
		IndexedSymbol member = Symbol("SetTitle", "prototype", "Other",
			"src/missing.h", i + 1);
		member.access = accesses[i];
		project.push_back(member);
	}
	result = FindQuickReference(request);
	CPPUNIT_ASSERT_EQUAL(kMaxReferenceEntries, result.entries.size());
	CPPUNIT_ASSERT_EQUAL(size_t(3), result.moreEntries);
	for (const ReferenceEntry& shown : result.entries) {
		CPPUNIT_ASSERT(shown.symbol.access == ""
			|| shown.symbol.access == "public");
	}
	// In their order otherwise.
	CPPUNIT_ASSERT_EQUAL(2, (int)result.entries[0].symbol.line);
	CPPUNIT_ASSERT_EQUAL(4, (int)result.entries[1].symbol.line);

	request.reference.name = "SetTitle";
	project.resize(3);
	result = FindQuickReference(request);
	CPPUNIT_ASSERT_EQUAL(size_t(3), result.entries.size());
	CPPUNIT_ASSERT_EQUAL(std::string(""), result.entries[0].symbol.access);
	CPPUNIT_ASSERT_EQUAL(std::string("protected"),
		result.entries[1].symbol.access);
	CPPUNIT_ASSERT_EQUAL(std::string("private"),
		result.entries[2].symbol.access);
}


void
QuickReferenceTest::TestEscape()
{
	CPPUNIT_ASSERT_EQUAL(std::string("a\\*b\\_c\\` \\#1 \\<x\\> \\!\\[l\\] !"),
		EscapeMarkdown("a*b_c` #1 <x> ![l] !"));
	CPPUNIT_ASSERT_EQUAL(std::string("plain text"),
		EscapeMarkdown("plain text"));
}


CppUnit::Test*
QuickReferenceTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("QuickReferenceTest");
	suite->addTest(new CppUnit::TestCaller<QuickReferenceTest>(
		"ReferenceAt", &QuickReferenceTest::TestReferenceAt));
	suite->addTest(new CppUnit::TestCaller<QuickReferenceTest>(
		"Declarations", &QuickReferenceTest::TestDeclarations));
	suite->addTest(new CppUnit::TestCaller<QuickReferenceTest>(
		"Parameters", &QuickReferenceTest::TestParameters));
	suite->addTest(new CppUnit::TestCaller<QuickReferenceTest>("Links",
		&QuickReferenceTest::TestLinks));
	suite->addTest(new CppUnit::TestCaller<QuickReferenceTest>("Find",
		&QuickReferenceTest::TestFind));
	suite->addTest(new CppUnit::TestCaller<QuickReferenceTest>("Escape",
		&QuickReferenceTest::TestEscape));
	return suite;
}
