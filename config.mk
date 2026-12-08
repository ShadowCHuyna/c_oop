# Toolchain (override on the command line: make CC=clang)
CC      ?= gcc
CXX     ?= g++
AR      ?= ar

# Language / optimization
STD      ?= c23
CXXSTD   ?= c++11
OPT      ?= -O2
DEBUG    ?= 1

WARN     := -Wall -Wextra
INC_DIR  := .
INCLUDES := -I$(INC_DIR)

ifeq ($(DEBUG),1)
    DEBUGFLAGS := -g
else
    DEBUGFLAGS := -DNDEBUG -DOOP_NDEBUG
endif

CFLAGS   := $(WARN) -std=$(STD) $(OPT) $(DEBUGFLAGS) $(INCLUDES)
CXXFLAGS := $(WARN) -std=$(CXXSTD) $(OPT) $(DEBUGFLAGS) $(INCLUDES)
LDFLAGS  ?=

# Directory layout
BUILD_DIR       := build
BIN_DIR         := $(BUILD_DIR)/bin
EXAMPLE_BIN_DIR := $(BIN_DIR)/examples
TEST_BIN_DIR    := $(BUILD_DIR)/tests
SHARED_LIB_DIR  := $(BUILD_DIR)/shared_lib
IFACE_SCALE_DIR := $(BUILD_DIR)/iface_scale

EXAMPLE_DIR := example
TESTS_DIR   := tests
