CC := gcc
CPP := g++

BUILD_DIR := build
SRC_DIR := .
INC_DIR := .
EXAMPLE_DIR := example
TESTS_DIR := tests

OBJ_DIR := $(BUILD_DIR)/obj
BIN_DIR := $(BUILD_DIR)/bin
EXAMPLE_BIN_DIR := $(BIN_DIR)/examples

CFLAGS := \
	-Wall \
	-Wextra \
	-std=c23 \
	-O2 \
	-g \
	-I$(INC_DIR)

CPPFLAGS := \
	-Wall \
	-Wextra \
	-std=c++11 \
	-O2 \
	-g \
	-I$(INC_DIR)

.PHONY: all clean bench \
	figure \
	point \
	multi_tu \
	ast \
	rpg \
	logger \
	state_machine \
	events \
	shared_lib \
	iface_scale

all: figure

figure:          EXAMPLE_SRC := figure.c
point:           EXAMPLE_SRC := point.c
ast:             EXAMPLE_SRC := ast.c
rpg:             EXAMPLE_SRC := rpg.c
logger:          EXAMPLE_SRC := logger.c
state_machine:   EXAMPLE_SRC := state_machine.c
events:          EXAMPLE_SRC := events.c

figure point ast rpg logger state_machine events:
	@mkdir -p $(dir $(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out)
	$(CC) \
		$(EXAMPLE_DIR)/$(EXAMPLE_SRC) \
		$(CFLAGS) \
		-o $(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out
	./$(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out

multi_tu:
	@mkdir -p $(BUILD_DIR)/multi_tu
	$(CC) $(CFLAGS) \
		$(TESTS_DIR)/multi_tu/player.c \
		$(TESTS_DIR)/multi_tu/main.c \
		-o $(BUILD_DIR)/multi_tu/multi_tu.out
	./$(BUILD_DIR)/multi_tu/multi_tu.out

bench:
	@mkdir -p $(BUILD_DIR)/tests
	$(CC) $(CFLAGS) $(TESTS_DIR)/c_test.c -o $(BUILD_DIR)/tests/c_test
	$(CPP) $(CPPFLAGS) $(TESTS_DIR)/cpp_test.cpp -o $(BUILD_DIR)/tests/cpp_test
	@echo "--- C (oop.h) ---"
	@$(BUILD_DIR)/tests/c_test
	@echo "--- C++ (virtual) ---"
	@$(BUILD_DIR)/tests/cpp_test

# How the number of interfaces affects dispatch speed:
# generates programs with K interfaces (K=1,10,100,1000), measures METHOD
# dispatch ns/call for each. Development iteration:
#   K_LIST="1 100 2000" make iface_scale
iface_scale:
	@mkdir -p $(BUILD_DIR)/iface_scale
	bash $(TESTS_DIR)/iface_scale/run.sh $(BUILD_DIR)/iface_scale $(INC_DIR) $(CC)

# Cross-boundary class library, "usual dll" pattern:
#   liboop.so   — the runtime: the single OOP_IMPLEMENTATION unit (interface
#                 registry + base Object). Any class library links against it.
#   libshape.so — classes/constructors/vtables, NO OOP_IMPLEMENTATION.
#   main        — executable, dispatches METHOD / GET_VTABLE across the
#                 .so/exe boundary. Interface ids come from the shared
#                 registry, so all sides agree by construction.
shared_lib:
	@mkdir -p $(BUILD_DIR)/shared_lib
	$(CC) $(CFLAGS) -fPIC -c \
		$(TESTS_DIR)/shared_lib/runtime.c \
		-o $(BUILD_DIR)/shared_lib/runtime.o
	$(CC) -shared \
		$(BUILD_DIR)/shared_lib/runtime.o \
		-o $(BUILD_DIR)/shared_lib/liboop.so
	$(CC) $(CFLAGS) -fPIC -c \
		$(TESTS_DIR)/shared_lib/shape.c \
		-o $(BUILD_DIR)/shared_lib/shape.o
	$(CC) -shared \
		$(BUILD_DIR)/shared_lib/shape.o \
		-L$(BUILD_DIR)/shared_lib -loop \
		-Wl,-rpath,'$$ORIGIN' \
		-o $(BUILD_DIR)/shared_lib/libshape.so
	$(CC) $(CFLAGS) \
		$(TESTS_DIR)/shared_lib/main.c \
		-L$(BUILD_DIR)/shared_lib -lshape -loop \
		-Wl,-rpath,'$$ORIGIN' \
		-o $(BUILD_DIR)/shared_lib/main
	@echo "--- shared library test (runtime + classes in .so, dispatch from exe) ---"
	./$(BUILD_DIR)/shared_lib/main

clean:
	rm -rf $(BUILD_DIR)