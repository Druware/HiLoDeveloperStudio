## HiLo: Haiku Generic Makefile v2.6 ##
#
# Copyright 2026, HiLo Developer Studio contributors.
# All rights reserved. Distributed under the terms of the MIT License.
#
# Builds the HiLo application on Haiku with the standard
# makefile-engine. "make test" runs the portable core unit tests
# (see Makefile.host).

NAME = HiLo
TYPE = APP
APP_MIME_SIG = x-vnd.Druware-HiLo

SRCS = \
	src/app/ApiKeyStore.cpp \
	src/app/App.cpp \
	src/app/AtomicFile.cpp \
	src/app/BreakpointStore.cpp \
	src/app/BuildRunner.cpp \
	src/app/Settings.cpp \
	src/app/main.cpp \
	src/core/BreakpointTable.cpp \
	src/core/BuildPlanner.cpp \
	src/core/ChatCompletions.cpp \
	src/core/ChatEndpoint.cpp \
	src/core/ChatHistory.cpp \
	src/core/ChatInstructions.cpp \
	src/core/ChatMode.cpp \
	src/core/ChatProtocol.cpp \
	src/core/ChatReadAccess.cpp \
	src/core/ChatSession.cpp \
	src/core/ChatSkills.cpp \
	src/core/ChatTools.cpp \
	src/core/ChatTransport.cpp \
	src/core/CompareCommands.cpp \
	src/core/CompilationDatabase.cpp \
	src/core/DebugSession.cpp \
	src/core/Diagnostic.cpp \
	src/core/EditorPreferences.cpp \
	src/core/FileChange.cpp \
	src/core/GdbMi.cpp \
	src/core/GitChanges.cpp \
	src/core/GitStatus.cpp \
	src/core/HelpPaths.cpp \
	src/core/HiLoIcon.cpp \
	src/core/HvifSvg.cpp \
	src/core/HvifWriter.cpp \
	src/core/Json.cpp \
	src/core/JsonOutline.cpp \
	src/core/KeyBindings.cpp \
	src/core/KeyStoreIdentifiers.cpp \
	src/core/LanguageServerCatalog.cpp \
	src/core/LanguageServerPool.cpp \
	src/core/LineDiff.cpp \
	src/core/LspClient.cpp \
	src/core/LspFraming.cpp \
	src/core/LspProtocol.cpp \
	src/core/LspSemanticTokens.cpp \
	src/core/LspSession.cpp \
	src/core/MakefileGenerator.cpp \
	src/core/NavigatorIcons.cpp \
	src/core/PreviewSync.cpp \
	src/core/ProcessRunner.cpp \
	src/core/Project.cpp \
	src/core/ProjectEdit.cpp \
	src/core/ProjectFile.cpp \
	src/core/ProjectImport.cpp \
	src/core/ProjectSearch.cpp \
	src/core/ProjectTemplates.cpp \
	src/core/QuickReference.cpp \
	src/core/RecentPaths.cpp \
	src/core/SchemeEdit.cpp \
	src/core/SettingsDirectory.cpp \
	src/core/SseParser.cpp \
	src/core/SymbolIndex.cpp \
	src/core/SymbolScanner.cpp \
	src/core/SyntaxHighlighter.cpp \
	src/core/TestOutput.cpp \
	src/core/TextDiff.cpp \
	src/core/ToolBarIcons.cpp \
	src/core/VariableTree.cpp \
	src/core/Version.cpp \
	src/plugins/EditorPlugins.cpp \
	src/plugins/issues/IssuesEditorView.cpp \
	src/plugins/patchwork/CompareEditorView.cpp \
	src/ui/BreakpointItem.cpp \
	src/ui/BreakpointsNavigatorView.cpp \
	src/ui/ChatEndpointWindow.cpp \
	src/ui/ChatNavigatorView.cpp \
	src/ui/ChatSettingsView.cpp \
	src/ui/DebugAreaView.cpp \
	src/ui/DebugNavigatorView.cpp \
	src/ui/DiffView.cpp \
	src/ui/DocumentView.cpp \
	src/ui/EditorAreaView.cpp \
	src/ui/EditorPlugin.cpp \
	src/ui/EditorSettingsView.cpp \
	src/ui/FileIcons.cpp \
	src/ui/FindBar.cpp \
	src/ui/FindNavigatorView.cpp \
	src/ui/GutterView.cpp \
	src/ui/IconButtons.cpp \
	src/ui/IconTabView.cpp \
	src/ui/InspectorView.cpp \
	src/ui/IssueItem.cpp \
	src/ui/IssuesNavigatorView.cpp \
	src/ui/JsonPreviewView.cpp \
	src/ui/KeyBindingsView.cpp \
	src/ui/LanguageServers.cpp \
	src/ui/MainWindow.cpp \
	src/ui/MarkdownPreviewView.cpp \
	src/ui/NamePromptWindow.cpp \
	src/ui/NavigatorView.cpp \
	src/ui/NewProjectWindow.cpp \
	src/ui/PaneSplitView.cpp \
	src/ui/PluralText.cpp \
	src/ui/ProjectEditorView.cpp \
	src/ui/ProjectItem.cpp \
	src/ui/ProjectNavigatorView.cpp \
	src/ui/SchemeEditorWindow.cpp \
	src/ui/SchemeMenu.cpp \
	src/ui/SettingsWindow.cpp \
	src/ui/SourceControlNavigatorView.cpp \
	src/ui/SourceTextView.cpp \
	src/ui/SymbolsNavigatorView.cpp \
	src/ui/SyntaxTheme.cpp \
	src/ui/TestsNavigatorView.cpp \
	src/ui/ToolBarView.cpp \
	third_party/ihaveissues/haiku/src/ui/IssueDetailPane.cpp \
	third_party/ihaveissues/haiku/src/ui/IssueDetailView.cpp \
	third_party/ihaveissues/haiku/src/ui/IssueEditWindow.cpp \
	third_party/ihaveissues/haiku/src/ui/IssueListItem.cpp \
	third_party/ihaveissues/haiku/src/ui/IssuePresentation.cpp \
	third_party/ihaveissues/kit/src/IssueDate.cpp \
	third_party/ihaveissues/kit/src/IssueEnums.cpp \
	third_party/ihaveissues/kit/src/IssueModel.cpp \
	third_party/ihaveissues/kit/src/IssuesError.cpp \
	third_party/ihaveissues/kit/src/IssuesJsonCoder.cpp \
	third_party/ihaveissues/kit/src/JsonParser.cpp \
	third_party/ihaveissues/kit/src/JsonValue.cpp \
	third_party/ihaveissues/kit/src/StringUtils.cpp \
	third_party/ihaveissues/kit/src/Uuid.cpp \
	third_party/markedly/haiku/src/LinkOpener.cpp \
	third_party/markedly/haiku/src/PreviewRenderer.cpp \
	third_party/markedly/haiku/src/PreviewView.cpp \
	third_party/markedly/haiku/src/TextMargins.cpp \
	third_party/markedly/kit/src/CanonicalText.cpp \
	third_party/markedly/kit/src/LinkSafety.cpp \
	third_party/markedly/kit/src/Margins.cpp \
	third_party/markedly/kit/src/MarkdownParser.cpp \
	third_party/markedly/kit/src/PreviewText.cpp \
	third_party/markedly/kit/src/RenderTree.cpp \
	third_party/markedly/kit/third_party/md4c/entity.c \
	third_party/markedly/kit/third_party/md4c/md4c.c \
	third_party/patchwork/src/DiffModel.cpp \
	third_party/patchwork/src/RunProcess.cpp

RDEFS = resources/HiLo.rdef

# The Locale Kit is part of libbe; liblocalestub provides the
# per-application catalog used by B_TRANSLATE(); libtracker provides
# BFilePanel.
LIBS = be localestub tracker $(STDCPPLIBS)

# The vendored Markedly kit (third_party/markedly, MIT or commercial; see
# its PROVENANCE.md) is included as <markedlykit/X.h>. The engine compiles
# with LOCAL_INCLUDE_PATHS as -iquote, which <...> does not search, and
# SYSTEM_INCLUDE_PATHS as -isystem, which it does; its mkdepend step sees
# only LOCAL_INCLUDE_PATHS (as -I), so the directory is in both. Markedly's
# Haiku preview sources (third_party/markedly/haiku/src) are included as
# "PreviewView.h" and so need only LOCAL_INCLUDE_PATHS. The vendored I Have
# Issues kit (third_party/ihaveissues, see its PROVENANCE.md) is included as
# <issueskit/X.h> and its Haiku views as "IssueDetailPane.h", the same way.
# The vendored PatchWork model (third_party/patchwork, see its
# PROVENANCE.md) is included as "DiffModel.h"; PatchWork's AppMessages.h
# is not vendored, so the only "AppMessages.h" on these paths is I Have
# Issues'.
LOCAL_INCLUDE_PATHS = src src/core src/app src/ui \
	src/plugins src/plugins/issues src/plugins/patchwork \
	third_party/markedly/haiku/src third_party/markedly/kit/include \
	third_party/ihaveissues/haiku/src/ui third_party/ihaveissues/kit/include \
	third_party/patchwork/src
SYSTEM_INCLUDE_PATHS = third_party/markedly/kit/include \
	third_party/ihaveissues/kit/include

LOCALES = en de

WARNINGS = ALL

DEBUGGER = TRUE

# Not COMPILER_FLAGS: the engine adds those to CFLAGS as well, and CFLAGS is
# used to preprocess the rdef as C, where -std=c++17 is rejected (clang) or
# warned about (gcc).
CXXFLAGS += -std=c++17

## Include the Makefile-Engine
DEVEL_DIRECTORY := $(shell finddir B_SYSTEM_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine

# Defined after the engine so that its "default" target stays the default
# goal.
.PHONY: test
test:
	$(MAKE) -f Makefile.host test
