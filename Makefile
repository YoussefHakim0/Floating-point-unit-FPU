# Set SYSTEMC_HOME if SystemC is not installed in /usr/local
SYSTEMC_HOME ?= /usr/local
SYSTEMC_LIB  ?= $(firstword $(wildcard $(SYSTEMC_HOME)/lib-linux64 $(SYSTEMC_HOME)/lib))

CXX      ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra
CXXFLAGS += -std=c++14
CPPFLAGS += -Iinclude -isystem $(SYSTEMC_HOME)/include -MMD -MP
LDFLAGS  += -L$(SYSTEMC_LIB) -Wl,-rpath,$(SYSTEMC_LIB) -pthread
LDLIBS   += -lsystemc

BUILD := build
OBJS  := $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/*.cpp))
OPS   := add sub mul min max fma
MODES := nearest zero up down

all: $(BUILD)/test_fpu

$(BUILD)/test_fpu: $(OBJS) $(BUILD)/test_fpu.o
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: test/%.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

# One independent target per operation and rounding mode, e.g. test-fma-nearest.
# `make -k -j4 test` runs them in parallel.
test: $(foreach op,$(OPS),$(addprefix test-$(op)-,$(MODES)))
test-%: $(BUILD)/test_fpu
	@SYSTEMC_DISABLE_COPYRIGHT_MESSAGE=1 ./$< $(subst -, ,$*)

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
-include $(wildcard $(BUILD)/*.d)
