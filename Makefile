## HaikuCode: Haiku Generic Makefile v2.6 ##
#
# Copyright 2026, HaikuCode contributors.
# All rights reserved. Distributed under the terms of the MIT License.
#
# Builds the HaikuCode application on Haiku with the standard
# makefile-engine. "make test" runs the portable core unit tests
# (see Makefile.host).

NAME = HaikuCode
TYPE = APP
APP_MIME_SIG = application/x-vnd.HaikuCode

SRCS = \
	src/app/App.cpp \
	src/app/BreakpointStore.cpp \
	src/app/BuildRunner.cpp \
	src/app/Settings.cpp \
	src/app/main.cpp \
	src/core/BuildPlanner.cpp \
	src/core/DebugSession.cpp \
	src/core/Diagnostic.cpp \
	src/core/GdbMi.cpp \
	src/core/GitStatus.cpp \
	src/core/HaikuCodeIcon.cpp \
	src/core/HvifSvg.cpp \
	src/core/HvifWriter.cpp \
	src/core/MakefileGenerator.cpp \
	src/core/NavigatorIcons.cpp \
	src/core/ProcessRunner.cpp \
	src/core/Project.cpp \
	src/core/ProjectEdit.cpp \
	src/core/ProjectFile.cpp \
	src/core/ProjectSearch.cpp \
	src/core/ProjectTemplates.cpp \
	src/core/SymbolIndex.cpp \
	src/core/SymbolScanner.cpp \
	src/core/SyntaxHighlighter.cpp \
	src/core/TestOutput.cpp \
	src/core/ToolBarIcons.cpp \
	src/ui/BreakpointItem.cpp \
	src/ui/BreakpointsNavigatorView.cpp \
	src/ui/DebugAreaView.cpp \
	src/ui/DebugNavigatorView.cpp \
	src/ui/DocumentView.cpp \
	src/ui/EditorAreaView.cpp \
	src/ui/FileIcons.cpp \
	src/ui/FindBar.cpp \
	src/ui/FindNavigatorView.cpp \
	src/ui/GutterView.cpp \
	src/ui/InspectorView.cpp \
	src/ui/IssueItem.cpp \
	src/ui/IssuesNavigatorView.cpp \
	src/ui/MainWindow.cpp \
	src/ui/NamePromptWindow.cpp \
	src/ui/NavigatorView.cpp \
	src/ui/NewProjectWindow.cpp \
	src/ui/ProjectEditorView.cpp \
	src/ui/ProjectItem.cpp \
	src/ui/ProjectNavigatorView.cpp \
	src/ui/SourceControlNavigatorView.cpp \
	src/ui/SourceTextView.cpp \
	src/ui/SymbolsNavigatorView.cpp \
	src/ui/SyntaxTheme.cpp \
	src/ui/ToolBarView.cpp

RDEFS = resources/HaikuCode.rdef

# The Locale Kit is part of libbe; liblocalestub provides the
# per-application catalog used by B_TRANSLATE(); libtracker provides
# BFilePanel.
LIBS = be localestub tracker $(STDCPPLIBS)

LOCAL_INCLUDE_PATHS = src src/core src/app src/ui

LOCALES = en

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
