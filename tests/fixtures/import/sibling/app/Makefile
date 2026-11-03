# Compiles the library sources in ../lib into the app; for ProjectImportTest.

NAME = SiblingApp
TYPE = APP
APP_MIME_SIG = application/x-vnd.HaikuCode-SiblingApp

LIB_DIR = ../lib
LIB_SRCS = $(filter-out %/Skip.cpp,$(wildcard $(LIB_DIR)/src/*.cpp))

ifeq ($(strip $(LIB_SRCS)),)
$(error Library sources not found at $(LIB_DIR)/src -- \
	is ../lib present?)
endif

SRCS = \
	$(LIB_SRCS) \
	src/App.cpp

RDEFS = SiblingApp.rdef
LIBS = be $(STDCPPLIBS) ../prebuilt/libhelper.a
LIBPATHS = ../lib/build
SYSTEM_INCLUDE_PATHS = \
	$(LIB_DIR)/include \
	/boot/system/develop/headers/private/interface
LOCAL_INCLUDE_PATHS = src
OPTIMIZE := FULL
WARNINGS = ALL
COMPILER_FLAGS = -std=c++17

DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
