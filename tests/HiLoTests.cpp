/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HiLoTests.h"

#include <cppunit/TestSuite.h>

#include "BreakpointTableTest.h"
#include "BuildPlannerTest.h"
#include "CatkeysTest.h"
#include "ChatCompletionsTest.h"
#include "ChatEndpointTest.h"
#include "ChatInstructionsTest.h"
#include "ChatModeTest.h"
#include "ChatProtocolTest.h"
#include "ChatReadAccessTest.h"
#include "ChatSessionTest.h"
#include "ChatSkillsTest.h"
#include "ChatToolsTest.h"
#include "ChatTransportTest.h"
#include "CompareCommandsTest.h"
#include "CompilationDatabaseTest.h"
#include "DebugSessionTest.h"
#include "DebuggerIntegrationTest.h"
#include "DiagnosticParserTest.h"
#include "DiffModelTest.h"
#include "DogfoodProjectTest.h"
#include "EditorPreferencesTest.h"
#include "FileChangeTest.h"
#include "GdbMiTest.h"
#include "GitChangesTest.h"
#include "GitStatusTest.h"
#include "HelpPathsTest.h"
#include "HvifSvgTest.h"
#include "HvifWriterTest.h"
#include "IssuesKitTest.h"
#include "JsonOutlineTest.h"
#include "JsonTest.h"
#include "KeyBindingsTest.h"
#include "KeyStoreIdentifiersTest.h"
#include "LanguageServerCatalogTest.h"
#include "LanguageServerPoolTest.h"
#include "LineDiffTest.h"
#include "LspClientTest.h"
#include "LspFramingTest.h"
#include "LspProtocolTest.h"
#include "LspSemanticTokensTest.h"
#include "LspSessionTest.h"
#include "MakefileGeneratorTest.h"
#include "MarkedlyAdapterTest.h"
#include "MarkedlyCanonicalTextTest.h"
#include "MarkedlyFixturesTest.h"
#include "MarkedlyLinkSafetyTest.h"
#include "MarkedlyPreviewTextTest.h"
#include "NavigatorIconsTest.h"
#include "PreviewSyncTest.h"
#include "ProcessRunnerTest.h"
#include "ProjectEditTest.h"
#include "ProjectFileTest.h"
#include "ProjectImportTest.h"
#include "ProjectSearchTest.h"
#include "ProjectTemplatesTest.h"
#include "QuickReferenceTest.h"
#include "RecentPathsTest.h"
#include "RunProcessTest.h"
#include "SchemeEditTest.h"
#include "SettingsDirectoryTest.h"
#include "SseParserTest.h"
#include "SymbolIndexTest.h"
#include "SymbolScannerTest.h"
#include "SyntaxHighlighterTest.h"
#include "TestOutputTest.h"
#include "TextDiffTest.h"
#include "ToolBarIconsTest.h"
#include "VariableTreeTest.h"
#include "VersionTest.h"


CppUnit::Test*
addonTestFunc()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("HiLoTests");
	suite->addTest(BreakpointTableTest::suite());
	suite->addTest(BuildPlannerTest::suite());
	suite->addTest(CatkeysTest::suite());
	suite->addTest(ChatCompletionsTest::suite());
	suite->addTest(ChatEndpointTest::suite());
	suite->addTest(ChatInstructionsTest::suite());
	suite->addTest(ChatModeTest::suite());
	suite->addTest(ChatProtocolTest::suite());
	suite->addTest(ChatReadAccessTest::suite());
	suite->addTest(ChatSessionTest::suite());
	suite->addTest(ChatSkillsTest::suite());
	suite->addTest(ChatToolsTest::suite());
	suite->addTest(ChatTransportTest::suite());
	suite->addTest(CompareCommandsTest::suite());
	suite->addTest(CompilationDatabaseTest::suite());
	suite->addTest(DebugSessionTest::suite());
	suite->addTest(DebuggerIntegrationTest::suite());
	suite->addTest(DiagnosticParserTest::suite());
	suite->addTest(DiffModelTest::suite());
	suite->addTest(DogfoodProjectTest::suite());
	suite->addTest(EditorPreferencesTest::suite());
	suite->addTest(FileChangeTest::suite());
	suite->addTest(GdbMiTest::suite());
	suite->addTest(GitChangesTest::suite());
	suite->addTest(GitStatusTest::suite());
	suite->addTest(HelpPathsTest::suite());
	suite->addTest(HvifSvgTest::suite());
	suite->addTest(HvifWriterTest::suite());
	suite->addTest(IssuesKitTest::suite());
	suite->addTest(JsonOutlineTest::suite());
	suite->addTest(JsonTest::suite());
	suite->addTest(KeyBindingsTest::suite());
	suite->addTest(KeyStoreIdentifiersTest::suite());
	suite->addTest(LanguageServerCatalogTest::suite());
	suite->addTest(LanguageServerPoolTest::suite());
	suite->addTest(LineDiffTest::suite());
	suite->addTest(LspClientTest::suite());
	suite->addTest(LspFramingTest::suite());
	suite->addTest(LspProtocolTest::suite());
	suite->addTest(LspSemanticTokensTest::suite());
	suite->addTest(LspSessionTest::suite());
	suite->addTest(MakefileGeneratorTest::suite());
	suite->addTest(MarkedlyAdapterTest::suite());
	suite->addTest(MarkedlyCanonicalTextTest::suite());
	suite->addTest(MarkedlyFixturesTest::suite());
	suite->addTest(MarkedlyLinkSafetyTest::suite());
	suite->addTest(MarkedlyPreviewTextTest::suite());
	suite->addTest(NavigatorIconsTest::suite());
	suite->addTest(PreviewSyncTest::suite());
	suite->addTest(ProcessRunnerTest::suite());
	suite->addTest(ProjectEditTest::suite());
	suite->addTest(ProjectFileTest::suite());
	suite->addTest(ProjectImportTest::suite());
	suite->addTest(ProjectSearchTest::suite());
	suite->addTest(ProjectTemplatesTest::suite());
	suite->addTest(QuickReferenceTest::suite());
	suite->addTest(RecentPathsTest::suite());
	suite->addTest(RunProcessTest::suite());
	suite->addTest(SchemeEditTest::suite());
	suite->addTest(SettingsDirectoryTest::suite());
	suite->addTest(SseParserTest::suite());
	suite->addTest(SymbolIndexTest::suite());
	suite->addTest(SymbolScannerTest::suite());
	suite->addTest(SyntaxHighlighterTest::suite());
	suite->addTest(TestOutputTest::suite());
	suite->addTest(TextDiffTest::suite());
	suite->addTest(ToolBarIconsTest::suite());
	suite->addTest(VariableTreeTest::suite());
	suite->addTest(VersionTest::suite());
	return suite;
}
