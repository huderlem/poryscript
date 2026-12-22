# Makefile for use as a subproject of pokeemerald, et al
# The enforced contract is to provide a default target to compile the tool and a
# "clean" target to sweep everything up

.PHONY: all check clean

TARGET := poryscript
ifeq ($(OS),Windows_NT)
    TARGET := $(TARGET).exe
endif

# Add any new packages to this variable to pick up underlying source files
PACKAGES := ast emitter lexer parser
GOFILES  := main.go $(foreach package,$(PACKAGES),$(wildcard $(package)/*.go))
SOURCES  := $(filter-out %_test.go,$(GOFILES))

$(TARGET): $(SOURCES)
	go build -o $@

all: $(TARGET)

clean:
	rm -rf build
	go clean
	rm -f $(TARGET)

# The C++ port. "make check" builds and runs its unit tests. Add STRICT=1 to turn
# warnings into errors, and SANITIZE=1 to catch memory errors and undefined
# behavior (not available with MinGW). See STYLE.md for why each flag is here.
CXX      ?= g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Werror=format

# Each configuration has its own build directory, so their objects never mix.
# pokeemerald's Makefile has an OBJ_DIR too, so "override" keeps one given on its
# command line from replacing ours.
override OBJ_DIR := build/release
ifeq ($(STRICT),1)
    override OBJ_DIR := build/strict
    CXXFLAGS += -Werror -Wpedantic -Wold-style-cast -Wnon-virtual-dtor -g -O1 -D_GLIBCXX_ASSERTIONS
endif
ifeq ($(SANITIZE),1)
    override OBJ_DIR := $(OBJ_DIR)-sanitize
    CXXFLAGS += -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

# src/main.cpp is left out because the test runner has its own main()
TEST_SOURCES := $(filter-out src/main.cpp,$(wildcard src/*.cpp)) $(wildcard tests/*.cpp) vendor/json11.cpp
TEST_OBJECTS := $(TEST_SOURCES:%.cpp=$(OBJ_DIR)/%.o)
TEST_RUNNER  := $(OBJ_DIR)/run_tests
ifeq ($(OS),Windows_NT)
    TEST_RUNNER := $(TEST_RUNNER).exe
endif

check: $(TEST_RUNNER)
	./$(TEST_RUNNER)

$(TEST_RUNNER): $(TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

# -MMD skips headers found through -isystem, so the vendored ones are listed here
$(TEST_OBJECTS): Makefile $(wildcard vendor/*.h vendor/*.hpp)

# Vendored code is built with warnings off (-w). json11.cpp uses uint8_t
# without including <cstdint>, which GCC 15 and later reject.
# This rule must come before the general one, or make 3.81 picks that instead.
$(OBJ_DIR)/vendor/%.o: vendor/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -w -include cstdint -MMD -MP -c -o $@ $<

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -Isrc -isystem vendor -c -o $@ $<

-include $(TEST_OBJECTS:.o=.d)
