/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "SymbolScanner.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char*
KindName(SymbolKind kind)
{
	switch (kind) {
		case SymbolKind::Function:
			return "Function";
		case SymbolKind::Class:
			return "Class";
		case SymbolKind::Struct:
			return "Struct";
		case SymbolKind::Enum:
			return "Enum";
		case SymbolKind::Namespace:
			return "Namespace";
		case SymbolKind::Macro:
			return "Macro";
		case SymbolKind::Heading:
			return "Heading";
	}
	return "?";
}


// "name:line:kind" for each symbol, so failures print readably.
static std::string
Describe(const std::vector<Symbol>& symbols)
{
	std::string description;
	for (const Symbol& symbol : symbols) {
		if (!description.empty())
			description += " ";
		description += symbol.name + ":" + std::to_string(symbol.line) + ":"
			+ KindName(symbol.kind);
	}
	return description;
}


// The 0-based line on which part starts.
static int32_t
LineOfText(const std::string& text, const std::string& part)
{
	size_t offset = text.find(part);
	if (offset == std::string::npos)
		return -1;
	return (int32_t)std::count(text.begin(), text.begin() + offset, '\n');
}


static std::string
Expect(const std::string& text, const std::string& name,
	const std::string& definition, const char* kind)
{
	return name + ":" + std::to_string(LineOfText(text, definition)) + ":"
		+ kind;
}


TEST(SymbolScannerHaikuStyleFunctions)
{
	std::string text =
		"/*\n"
		" * Header.\n"
		" */\n"
		"\n"
		"\n"
		"#include \"MainWindow.h\"\n"
		"\n"
		"\n"
		"void\n"
		"MainWindow::MessageReceived(BMessage* message)\n"
		"{\n"
		"\tswitch (message->what) {\n"
		"\t\tcase 1:\n"
		"\t\t\tHelper(message);\n"
		"\t\t\tbreak;\n"
		"\t}\n"
		"}\n"
		"\n"
		"\n"
		"MainWindow::~MainWindow()\n"
		"{\n"
		"}\n"
		"\n"
		"\n"
		"MainWindow::MainWindow(int value)\n"
		"\t:\n"
		"\tBWindow(BRect(0, 0, 1, 1), \"x\"),\n"
		"\tfValue{value}\n"
		"{\n"
		"}\n"
		"\n"
		"\n"
		"static void\n"
		"Helper(const std::string& text,\n"
		"\tint count)\n"
		"{\n"
		"\tif (text.empty())\n"
		"\t\treturn;\n"
		"\tHelper(text.substr(1), count);\n"
		"\tint value = Compute(count);\n"
		"\n"
		"\tFOR_EACH(item, list) {\n"
		"\t}\n"
		"}\n"
		"\n"
		"\n"
		"void\n"
		"Unindented(int a)\n"
		"{\n"
		"Call(a);\n"
		"LOOP(a)\n"
		"{\n"
		"}\n"
		"}\n"
		"\n"
		"\n"
		"[[noreturn]] static void\n"
		"Fail(const char* message)\n"
		"{\n"
		"}\n"
		"\n"
		"\n"
		"int main() { return 0; }\n"
		"\n"
		"\n"
		"void Helper();\n"
		"static int Count(int a);\n"
		"int Value() const override;\n";
	std::vector<Symbol> symbols = ScanSymbols(text,
		SourceLanguage::CPlusPlus);

	std::string expected
		= Expect(text, "MainWindow::MessageReceived",
			"MainWindow::MessageReceived", "Function")
		+ " " + Expect(text, "MainWindow::~MainWindow",
			"MainWindow::~MainWindow", "Function")
		+ " " + Expect(text, "MainWindow::MainWindow",
			"MainWindow::MainWindow(", "Function")
		+ " " + Expect(text, "Helper", "Helper(const", "Function")
		+ " " + Expect(text, "Unindented", "Unindented(", "Function")
		+ " " + Expect(text, "Fail", "Fail(", "Function")
		+ " " + Expect(text, "main", "int main", "Function");
	EXPECT_EQ(Describe(symbols), expected);
	EXPECT_EQ(LineOfText(text, "MainWindow::MessageReceived"), 9);

	if (!symbols.empty()) {
		EXPECT_EQ(symbols[0].offset,
			(int32_t)text.find("MainWindow::MessageReceived"));
	}
}


TEST(SymbolScannerIgnoresCommentsAndStrings)
{
	std::string text =
		"/*\n"
		"void\n"
		"Hidden(int a)\n"
		"{\n"
		"}\n"
		"class InComment {\n"
		"*/\n"
		"// int Commented() {\n"
		"const char* s = \"int Fake() {\";\n"
		"const char* r = R\"(\n"
		"void\n"
		"RawHidden()\n"
		"{\n"
		"}\n"
		")\";\n";
	EXPECT_EQ(Describe(ScanSymbols(text, SourceLanguage::CPlusPlus)), "");
}


TEST(SymbolScannerTypes)
{
	std::string text =
		"class Foo {\n"
		"};\n"
		"struct Bar\n"
		"{\n"
		"};\n"
		"enum class Baz {\n"
		"\tkOne\n"
		"};\n"
		"namespace HaikuCode {\n"
		"}\n"
		"union Value {\n"
		"};\n"
		"class Derived : public Foo, private Bar {\n"
		"};\n"
		"enum Small : uint8_t {\n"
		"};\n"
		"class Foo;\n"
		"struct Bar;\n"
		"enum class Baz : int;\n"
		"struct Foo* MakeFoo();\n"
		"enum {\n"
		"\tkAnonymous\n"
		"};\n"
		"namespace {\n"
		"}\n"
		"struct Foo MakeFoo(int x)\n"
		"{\n"
		"}\n";
	EXPECT_EQ(Describe(ScanSymbols(text, SourceLanguage::CPlusPlus)),
		"Foo:0:Class Bar:2:Struct Baz:5:Enum HaikuCode:8:Namespace "
		"Value:10:Struct Derived:12:Class Small:14:Enum "
		+ Expect(text, "MakeFoo", "MakeFoo(int", "Function"));
}


TEST(SymbolScannerMacros)
{
	std::string text =
		"#define LIMIT 10\n"
		"#define\n"
		"#  define SPACED(x) (x)\n"
		"#include \"Project.h\"\n"
		"// #define COMMENTED 1\n"
		"#define CONTINUED \\\n"
		"\t1\n"
		"#defined NOT_A_DEFINE\n";
	std::vector<Symbol> symbols = ScanSymbols(text,
		SourceLanguage::CPlusPlus);
	EXPECT_EQ(Describe(symbols),
		"LIMIT:0:Macro SPACED:2:Macro CONTINUED:5:Macro");
	if (!symbols.empty())
		EXPECT_EQ(symbols[0].offset, 8);
}


TEST(SymbolScannerLanguages)
{
	std::string text = "int\nmain(void)\n{\n\treturn 0;\n}\n";
	EXPECT_EQ(Describe(ScanSymbols(text, SourceLanguage::C)),
		"main:1:Function");
	EXPECT_EQ(Describe(ScanSymbols(text, SourceLanguage::CPlusPlus)),
		"main:1:Function");
	EXPECT_TRUE(ScanSymbols(text, SourceLanguage::None).empty());
	EXPECT_TRUE(ScanSymbols("", SourceLanguage::CPlusPlus).empty());

	// The C and C++ kinds have no level.
	std::string code = "#define A 1\nclass B {\n};\n\nint\nmain()\n{\n}\n";
	std::vector<Symbol> symbols = ScanSymbols(code,
		SourceLanguage::CPlusPlus);
	EXPECT_EQ(Describe(symbols), "A:0:Macro B:1:Class main:5:Function");
	for (const Symbol& symbol : symbols)
		EXPECT_EQ(symbol.level, 0);
	EXPECT_TRUE(ScanSymbols(code, SourceLanguage::Markdown).empty());
}


TEST(SymbolScannerMarkdownHeadings)
{
	std::string text =
		"# Title\n"
		"\n"
		"Intro with # hash and\n"
		"- # not at the line start\n"
		"## Section ##\n"
		"### Sub # with hash ###   \n"
		"```\n"
		"# not a heading\n"
		"```\n"
		"#### Deep#\n"
		"####### Seven\n"
		"#hashtag\n"
		"  ###### Six\n"
		"#\n"
		"## ##\n"
		"##### Last";
	std::vector<Symbol> symbols = ScanSymbols(text,
		SourceLanguageForPath("README.md"));
	EXPECT_EQ(Describe(symbols),
		"Title:0:Heading Section:4:Heading Sub # with hash:5:Heading "
		"Deep#:9:Heading Six:12:Heading Last:15:Heading");

	const int32_t levels[] = { 1, 2, 3, 4, 6, 5 };
	EXPECT_EQ(symbols.size(), sizeof(levels) / sizeof(levels[0]));
	for (size_t i = 0; i < symbols.size() && i < 6; i++)
		EXPECT_EQ(symbols[i].level, levels[i]);
	if (symbols.size() == 6) {
		EXPECT_EQ(symbols[0].offset, 0);
		EXPECT_EQ(symbols[4].offset, (int32_t)text.find("  ###### Six"));
		EXPECT_EQ(symbols[5].offset, (int32_t)text.find("##### Last"));
	}

	EXPECT_TRUE(ScanSymbols("Plain text\n- item\n", SourceLanguage::Markdown)
		.empty());
}


TEST(SymbolScannerHelloHaikuSource)
{
	std::string text = ReadTextFile(
		SourcePath("examples/HelloHaiku/src/main.cpp"));
	EXPECT_FALSE(text.empty());
	EXPECT_EQ(Describe(ScanSymbols(text, SourceLanguage::CPlusPlus)),
		Expect(text, "main", "main()", "Function"));
}


TEST(SymbolScannerMainWindowSource)
{
	std::string text = ReadTextFile(SourcePath("src/ui/MainWindow.cpp"));
	EXPECT_FALSE(text.empty());
	std::vector<Symbol> symbols = ScanSymbols(text,
		SourceLanguage::CPlusPlus);

	const char* expectedNames[] = { "MainWindow::MessageReceived",
		"MainWindow::_OpenProject", "MainWindow::_BuildFinished" };
	for (const char* name : expectedNames) {
		int32_t line = LineOfText(text, std::string("\n") + name + "(") + 1;
		EXPECT_TRUE(line > 0);
		bool found = false;
		for (const Symbol& symbol : symbols) {
			if (symbol.name == name && symbol.line == line
				&& symbol.kind == SymbolKind::Function)
				found = true;
		}
		EXPECT_TRUE(found);
		if (!found)
			std::cout << "      missing " << name << " at line " << line
				<< std::endl;
	}

	// AddMenuItem() is defined twice and called many times.
	int32_t addMenuItems = 0;
	for (const Symbol& symbol : symbols) {
		if (symbol.name == "AddMenuItem")
			addMenuItems++;
	}
	EXPECT_EQ(addMenuItems, 2);

	// Haiku style puts every definition at column 0.
	for (const Symbol& symbol : symbols) {
		size_t lineStart = text.rfind('\n', symbol.offset);
		lineStart = lineStart == std::string::npos ? 0 : lineStart + 1;
		bool atColumnZero = text[lineStart] != ' ' && text[lineStart] != '\t';
		EXPECT_TRUE(atColumnZero);
		if (!atColumnZero)
			std::cout << "      indented: " << symbol.name << std::endl;
	}
}
