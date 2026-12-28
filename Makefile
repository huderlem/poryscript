# Makefile for use as a subproject of pokeemerald, et al
# The enforced contract is to provide a default target to compile the tool and a
# "clean" target to sweep everything up

.PHONY: all check clean FORCE

EXE :=
MANIFEST_OBJECT :=
ifeq ($(OS),Windows_NT)
    EXE := .exe
    # The tool must run outside an MSYS2 shell, without MinGW's DLLs
    LDFLAGS += -static
    # The manifest makes arguments and file names UTF-8, as they are everywhere else
    MANIFEST_OBJECT = $(OBJ_DIR)/src/poryscript.o
    WINDRES ?= windres
endif
TARGET := poryscript$(EXE)

# A static executable starts in about half the time, and a build runs the tool
# once for every script. macOS has no static C library, and the sanitizers don't
# support static linking.
STATIC :=
ifneq ($(OS),Windows_NT)
ifneq ($(shell uname -s),Darwin)
ifneq ($(SANITIZE),1)
    STATIC := -static
endif
endif
endif

# "make check" builds and runs the unit tests. Add STRICT=1 to turn warnings into
# errors, and SANITIZE=1 to catch memory errors and undefined behavior (not
# available with MinGW). Both also work without "check", to build the tool that
# way.
CXX      ?= g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter

override OBJ_DIR := build/release
ifeq ($(STRICT),1)
    override OBJ_DIR := build/strict
    CXXFLAGS += -Werror -Wpedantic -Wold-style-cast -Wnon-virtual-dtor -g -O1 -D_GLIBCXX_ASSERTIONS
endif
ifeq ($(SANITIZE),1)
    override OBJ_DIR := $(OBJ_DIR)-sanitize
    CXXFLAGS += -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer
endif
# The sanitizers make g++ 15 warn about uninitialized memory inside <regex>. clang++
# has no such warning, and must be told not to complain about the unknown option.
ifeq ($(STRICT)$(SANITIZE),11)
    CXXFLAGS += -Wno-maybe-uninitialized -Wno-unknown-warning-option
endif

SOURCES := $(wildcard src/*.cpp) vendor/json11.cpp
OBJECTS := $(SOURCES:%.cpp=$(OBJ_DIR)/%.o)

# src/main.cpp is left out because the test runner has its own main()
TEST_SOURCES := $(filter-out src/main.cpp,$(SOURCES)) $(wildcard tests/*.cpp)
TEST_OBJECTS := $(TEST_SOURCES:%.cpp=$(OBJ_DIR)/%.o)
TEST_RUNNER  := $(OBJ_DIR)/run_tests$(EXE)

# Some systems (Fedora, for one) don't install the static libraries by default,
# so a static link that fails is followed by a normal one.
$(TARGET): $(OBJECTS) $(MANIFEST_OBJECT) build/config
ifeq ($(STATIC),)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(MANIFEST_OBJECT) $(LDFLAGS)
else
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(LDFLAGS) $(STATIC) 2>/dev/null || $(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(LDFLAGS)
endif

all: $(TARGET)

# Every configuration builds the same $(TARGET), so this file changes, and
# $(TARGET) is linked again, only when the configuration does.
build/config: FORCE
	@mkdir -p $(@D)
	@[ "`cat $@ 2>/dev/null`" = "$(OBJ_DIR)" ] || echo $(OBJ_DIR) > $@

check: $(TEST_RUNNER)
	./$(TEST_RUNNER)

$(TEST_RUNNER): $(TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -rf build
	rm -f $(TARGET)

# -MMD skips headers found through -isystem, so the vendored ones are listed here
$(OBJECTS) $(TEST_OBJECTS): Makefile $(wildcard vendor/*.h vendor/*.hpp)

# Vendored code is built with warnings off (-w). json11.cpp uses uint8_t
# without including <cstdint>, which GCC 15 and later reject.
# This rule must come before the general one, or make 3.81 picks that instead.
$(OBJ_DIR)/vendor/%.o: vendor/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -w -include cstdint -MMD -MP -c -o $@ $<

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -Isrc -isystem vendor -c -o $@ $<

# Only used on Windows
$(OBJ_DIR)/src/poryscript.o: src/poryscript.rc src/poryscript.manifest Makefile
	@mkdir -p $(@D)
	$(WINDRES) $< $@

-include $(OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d)
