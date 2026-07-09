CC := gcc
CPP := g++
AR := ar

BUILD_DIR := build
SRC_DIR := .
INC_DIR := .
EXAMPLE_DIR := example
TESTS_DIR := tests

OBJ_DIR := $(BUILD_DIR)/obj
BIN_DIR := $(BUILD_DIR)/bin
EXAMPLE_BIN_DIR := $(BIN_DIR)/examples

STATIC_LIB := $(BIN_DIR)/libpooplib.a
SHARED_LIB := $(BIN_DIR)/libpooplib.so

CFLAGS := \
	-Wall \
	-Wextra \
	-std=c11 \
	-O2 \
	-g \
	-fPIC \
	-I$(INC_DIR)

EXAMPLE_CFLAGS := \
	-Wall \
	-Wextra \
	-std=c11 \
	-O2 \
	-g \
	-I$(INC_DIR)

LDFLAGS := \
	-L$(BIN_DIR) \
	-Wl,-rpath=$(BIN_DIR)

LDLIBS := \
	-lpooplib


SRC := \
	$(SRC_DIR)/oop.h

OBJ := $(OBJ_DIR)/oop.o

$(OBJ_DIR)/oop.o: CFLAGS += -DOOP_IMPLEMENTATION

.PHONY: all clean pooplib \
	basic bench

all: pooplib

RELEASE_DIR := build/release
RELEASE_TAR := pooplib.tar.gz

pooplib: $(STATIC_LIB) $(SHARED_LIB) $(RELEASE_TAR)

$(RELEASE_TAR): $(STATIC_LIB) $(SHARED_LIB)
	rm -rf $(RELEASE_DIR)

	mkdir -p $(RELEASE_DIR)

	cp $(STATIC_LIB) $(RELEASE_DIR)/
	cp $(SHARED_LIB) $(RELEASE_DIR)/
	cp oop.h $(RELEASE_DIR)/oop.h

	tar -czf $@ -C $(RELEASE_DIR) .

	rm -rf $(RELEASE_DIR)

$(STATIC_LIB): $(OBJ)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(SHARED_LIB): $(OBJ)
	@mkdir -p $(dir $@)
	$(CC) -shared -o $@ $^ $(LIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -x c -c $< -o $@

#
# Examples
#

basic:           EXAMPLE_SRC := basic.c

basic: pooplib
	@mkdir -p $(dir $(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out)
	$(CC) \
		$(EXAMPLE_DIR)/$(EXAMPLE_SRC) \
		$(EXAMPLE_CFLAGS) \
		$(LDFLAGS) \
		-o $(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out \
		$(LDLIBS)
	./$(EXAMPLE_BIN_DIR)/$(basename $(EXAMPLE_SRC)).out

bench:
	@mkdir -p $(BUILD_DIR)/tests
	$(CC) -std=c11 -O3 -I. $(TESTS_DIR)/c_test.c -o $(BUILD_DIR)/tests/c_test
	$(CPP) -std=c++11 -O3 $(TESTS_DIR)/cpp_test.cpp -o $(BUILD_DIR)/tests/cpp_test
	@echo "--- C (oop.h) ---"
	@$(BUILD_DIR)/tests/c_test
	@echo "--- C++ (virtual) ---"
	@$(BUILD_DIR)/tests/cpp_test

clean:
	rm -rf $(BUILD_DIR)