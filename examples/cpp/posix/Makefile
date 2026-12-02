# xelp C++ example, POSIX.  `make` builds, `make run` runs.
# XELP points at the xelp src/ directory; change it if you copied this example.
XELP     ?= ../../../src
BUILD    ?= build
CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -std=c89 -Wall -Wextra -Os
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Wpedantic -Os -fno-exceptions -fno-rtti

$(BUILD)/xelp-example: platform.cpp commands.cpp commands.h $(BUILD)/xelp.o
	$(CXX) $(CXXFLAGS) -I$(XELP) -I. platform.cpp commands.cpp $(BUILD)/xelp.o -o $@

$(BUILD)/xelp.o: $(XELP)/xelp.c $(XELP)/xelp.h $(XELP)/xelpcfg.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -I$(XELP) -c $< -o $@

run: $(BUILD)/xelp-example
	$(BUILD)/xelp-example

clean:
	rm -rf $(BUILD)

.PHONY: run clean
