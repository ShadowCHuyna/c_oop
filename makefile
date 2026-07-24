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
	-std=c11 \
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
	point	

all: figure

figure:          EXAMPLE_SRC := figure.c
point:           EXAMPLE_SRC := point.c

figure point:
	@mkdir -p $(dir $(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out)
	$(CC) \
		$(EXAMPLE_DIR)/$(EXAMPLE_SRC) \
		$(CFLAGS) \
		-o $(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out
	./$(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out

bench:
	@mkdir -p $(BUILD_DIR)/tests
	$(CC) $(CFLAGS) $(TESTS_DIR)/c_test.c -o $(BUILD_DIR)/tests/c_test
	$(CPP) $(CPPFLAGS) $(TESTS_DIR)/cpp_test.cpp -o $(BUILD_DIR)/tests/cpp_test
	@echo "--- C (oop.h) ---"
	@$(BUILD_DIR)/tests/c_test
	@echo "--- C++ (virtual) ---"
	@$(BUILD_DIR)/tests/cpp_test

clean:
	rm -rf $(BUILD_DIR)