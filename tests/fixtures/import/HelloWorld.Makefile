## Haiku Generic Makefile v2.6 ##
# HelloWorld: the makefile-engine template filled in, for ProjectImportTest.
# Copyright 2026, HiLo Developer Studio contributors. MIT License.

NAME = HelloWorld
TYPE = APP
APP_MIME_SIG = x-vnd.HiLo-HelloWorld

SOURCE_DIR = src

SRCS = \
	$(SOURCE_DIR)/App.cpp \
	${SOURCE_DIR}/MainWindow.cpp \
	src/util/Strings.c
SRCS += main.cpp

RDEFS = HelloWorld.rdef
RSRCS = Icons.rsrc

LIBS = be tracker localestub $(STDCPPLIBS)
LIBPATHS =
SYSTEM_INCLUDE_PATHS = $(SOURCE_DIR)/include
LOCAL_INCLUDE_PATHS = $(SOURCE_DIR) \
	$(SOURCE_DIR)/util
OPTIMIZE := FULL
LOCALES = en de
DEFINES = HELLO_VERSION=1 USE_COLOR
WARNINGS = ALL
SYMBOLS := TRUE
DEBUGGER := TRUE
COMPILER_FLAGS = -Wno-multichar
LINKER_FLAGS = -Wl,--as-needed
APP_VERSION :=
INSTALL_DIR =
TARGET_DIR =
DRIVER_PATH =

## Include the Makefile-Engine
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
