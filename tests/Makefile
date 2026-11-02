# Builds and runs the HaikuCode core unit tests on the host:
#	make -C tests check

ROOT := ..
BUILDDIR := $(ROOT)/build/host
OBJDIR := $(BUILDDIR)/objects
SCRATCHDIR := $(abspath $(BUILDDIR))/scratch
BINARY := $(BUILDDIR)/core_tests

CXX ?= c++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -g

TEST_CPPFLAGS := -I$(ROOT)/src/core \
	-DHAIKUCODE_SOURCE_DIR=\"$(abspath $(ROOT))\" \
	-DHAIKUCODE_TEST_DIR=\"$(SCRATCHDIR)\"

CORE_SOURCES := $(wildcard $(ROOT)/src/core/*.cpp)
TEST_SOURCES := $(wildcard *.cpp)
OBJECTS := $(addprefix $(OBJDIR)/, \
	$(notdir $(CORE_SOURCES:.cpp=.o) $(TEST_SOURCES:.cpp=.o)))

.PHONY: all check clean

all: $(BINARY)

check: $(BINARY)
	mkdir -p $(SCRATCHDIR)
	$(BINARY)

$(BINARY): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS)

$(OBJDIR)/%.o: $(ROOT)/src/core/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(TEST_CPPFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR):
	mkdir -p $@

clean:
	rm -rf $(BUILDDIR)

-include $(OBJECTS:.o=.d)
