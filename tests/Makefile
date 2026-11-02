# Builds and runs the HaikuCode core unit tests on the host:
#	make -C tests check

ROOT := ..
BUILDDIR := $(ROOT)/build/host
OBJDIR := $(BUILDDIR)/objects
SCRATCHDIR := $(abspath $(BUILDDIR))/scratch
BINARY := $(BUILDDIR)/core_tests

CXX ?= c++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -g

# The vendored Markedly kit (third_party/markedly, GPLv3 or commercial; see
# its PROVENANCE.md). md4c is C and is compiled with the C compiler.
KIT_DIR := $(ROOT)/third_party/markedly/kit
MD4C_DIR := $(KIT_DIR)/third_party/md4c
MD4C_CFLAGS := -std=c11 -Wall -Wextra -g

TEST_CPPFLAGS := -I$(ROOT)/src/core \
	-I$(KIT_DIR)/include \
	-DHAIKUCODE_SOURCE_DIR=\"$(abspath $(ROOT))\" \
	-DHAIKUCODE_TEST_DIR=\"$(SCRATCHDIR)\"

CORE_SOURCES := $(wildcard $(ROOT)/src/core/*.cpp)
KIT_SOURCES := $(wildcard $(KIT_DIR)/src/*.cpp)
MD4C_SOURCES := $(wildcard $(MD4C_DIR)/*.c)
TEST_SOURCES := $(wildcard *.cpp)
OBJECTS := $(addprefix $(OBJDIR)/, \
	$(notdir $(CORE_SOURCES:.cpp=.o) $(KIT_SOURCES:.cpp=.o) \
		$(MD4C_SOURCES:.c=.o) $(TEST_SOURCES:.cpp=.o)))

.PHONY: all check clean

all: $(BINARY)

check: $(BINARY)
	mkdir -p $(SCRATCHDIR)
	$(BINARY)

$(BINARY): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS)

$(OBJDIR)/%.o: $(ROOT)/src/core/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: $(KIT_DIR)/src/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: $(MD4C_DIR)/%.c | $(OBJDIR)
	$(CC) $(MD4C_CFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR):
	mkdir -p $@

clean:
	rm -rf $(BUILDDIR)

-include $(OBJECTS:.o=.d)
