# Builds and runs the HiLo core unit tests on the host:
#	make -C tests check
#
# The tests are CppUnit test cases, one class per area, gathered by
# addonTestFunc() in HiLoTests.cpp and run by TestRunner.cpp, the
# runner HiLo generates for unit-test targets. Its output is one line
# "<Suite>/<Test>: OK|FAILED|ERROR (<n> us)" per test, the failures of a
# test that did not pass as "  <file>:<line>: <message>" and finally
# "Ran <N> tests, <P> passed, <F> failed, <E> errors"; the exit status is 0
# when every test passed and 1 otherwise. "$(BINARY) --list" prints the
# full names, "$(BINARY) NAME..." runs only the tests named NAME or below
# NAME/ (exit status 2 when a NAME matches no test).
#
# CppUnit: on Haiku its headers are in the default include path and
# libcppunit in /boot/system/lib. Elsewhere CPPUNIT_PREFIX defaults to
# Homebrew's cppunit, when there is one; its headers are included with
# -isystem so that -Werror applies to HiLo's own code only.

ROOT := ..
BUILDDIR := $(ROOT)/build/host
OBJDIR := $(BUILDDIR)/objects
SCRATCHDIR := $(abspath $(BUILDDIR))/scratch
BINARY := $(BUILDDIR)/core_tests

CXX ?= c++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -g

CPPUNIT_PREFIX ?= $(shell brew --prefix cppunit 2>/dev/null)
ifneq ($(CPPUNIT_PREFIX),)
CPPUNIT_CPPFLAGS := -isystem $(CPPUNIT_PREFIX)/include
CPPUNIT_LDFLAGS := -L$(CPPUNIT_PREFIX)/lib
endif
CPPUNIT_LIBS := -lcppunit

# The vendored Markedly kit (third_party/markedly, MIT or commercial; see
# its PROVENANCE.md). md4c is C and is compiled with the C compiler.
KIT_DIR := $(ROOT)/third_party/markedly/kit
MD4C_DIR := $(KIT_DIR)/third_party/md4c
MD4C_CFLAGS := -std=c11 -Wall -Wextra -g

# The vendored I Have Issues kit (third_party/ihaveissues; see its
# PROVENANCE.md).
ISSUESKIT_DIR := $(ROOT)/third_party/ihaveissues/kit

# The vendored PatchWork model (third_party/patchwork; see its
# PROVENANCE.md).
PATCHWORK_DIR := $(ROOT)/third_party/patchwork/src

TEST_CPPFLAGS := -I$(ROOT)/src/core \
	-I$(KIT_DIR)/include \
	-I$(ISSUESKIT_DIR)/include \
	-I$(PATCHWORK_DIR) \
	$(CPPUNIT_CPPFLAGS) \
	-DHILO_SOURCE_DIR=\"$(abspath $(ROOT))\" \
	-DHILO_TEST_DIR=\"$(SCRATCHDIR)\"
TEST_FILE_FLAGS := -fmacro-prefix-map=$(abspath $(ROOT))/=

CORE_SOURCES := $(wildcard $(ROOT)/src/core/*.cpp)
KIT_SOURCES := $(wildcard $(KIT_DIR)/src/*.cpp)
MD4C_SOURCES := $(wildcard $(MD4C_DIR)/*.c)
ISSUESKIT_SOURCES := $(wildcard $(ISSUESKIT_DIR)/src/*.cpp)
PATCHWORK_SOURCES := $(wildcard $(PATCHWORK_DIR)/*.cpp)
TEST_SOURCES := $(wildcard *.cpp)
OBJECTS := $(addprefix $(OBJDIR)/, \
	$(notdir $(CORE_SOURCES:.cpp=.o) $(KIT_SOURCES:.cpp=.o) \
		$(MD4C_SOURCES:.c=.o) $(ISSUESKIT_SOURCES:.cpp=.o) \
		$(PATCHWORK_SOURCES:.cpp=.o) $(TEST_SOURCES:.cpp=.o)))

.PHONY: all check clean

all: $(BINARY)

check: $(BINARY)
	mkdir -p $(SCRATCHDIR)
	$(BINARY)

$(BINARY): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(CPPUNIT_LDFLAGS) $(CPPUNIT_LIBS)

$(OBJDIR)/%.o: $(ROOT)/src/core/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: $(KIT_DIR)/src/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: $(ISSUESKIT_DIR)/src/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: $(PATCHWORK_DIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: $(MD4C_DIR)/%.c | $(OBJDIR)
	$(CC) $(MD4C_CFLAGS) -MMD -MP -c -o $@ $<

# By absolute path with the checkout's prefix mapped away, so that __FILE__,
# and with it the location of a failure, reads "tests/<file>": relative to
# the project directory, as the Tests navigator resolves it.
$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) $(TEST_FILE_FLAGS) -MMD -MP \
		-c -o $@ $(abspath $<)

$(OBJDIR):
	mkdir -p $@

clean:
	rm -rf $(BUILDDIR)

-include $(OBJECTS:.o=.d)
