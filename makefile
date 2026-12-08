include config.mk

EXAMPLE_NAMES := figure point ast rpg logger state_machine events

.PHONY: all clean $(EXAMPLE_NAMES) \
	multi_tu bench shared_lib iface_scale

.DEFAULT_GOAL := all
all: figure

# ============================== EXAMPLES ==============================
# Every example is built from example/<name>.c and then run.
$(EXAMPLE_NAMES): %: $(EXAMPLE_BIN_DIR)/%
	@./$<

$(EXAMPLE_BIN_DIR)/%: $(EXAMPLE_DIR)/%.c oop.h | $(EXAMPLE_BIN_DIR)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

$(EXAMPLE_BIN_DIR):
	@mkdir -p $@

# ============================== MULTI-TU ==============================
MULTI_TU_SRC := $(wildcard $(TESTS_DIR)/multi_tu/*.c)
MULTI_TU_HDR := $(wildcard $(TESTS_DIR)/multi_tu/*.h)

multi_tu: $(TEST_BIN_DIR)/multi_tu
	@./$<

$(TEST_BIN_DIR)/multi_tu: $(MULTI_TU_SRC) $(MULTI_TU_HDR) oop.h | $(TEST_BIN_DIR)
	$(CC) $(CFLAGS) $(MULTI_TU_SRC) -o $@ $(LDFLAGS)

# ================================ BENCH ================================
bench: $(TEST_BIN_DIR)/c_test $(TEST_BIN_DIR)/cpp_test
	@echo "--- C (oop.h) ---"
	@./$(TEST_BIN_DIR)/c_test
	@echo "--- C++ (virtual) ---"
	@./$(TEST_BIN_DIR)/cpp_test

$(TEST_BIN_DIR)/c_test: $(TESTS_DIR)/c_test.c oop.h | $(TEST_BIN_DIR)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

$(TEST_BIN_DIR)/cpp_test: $(TESTS_DIR)/cpp_test.cpp | $(TEST_BIN_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

$(TEST_BIN_DIR):
	@mkdir -p $@

# ============================ SHARED LIBRARY ============================
shared_lib: $(SHARED_LIB_DIR)/main
	@echo "--- shared library test (runtime + classes in .so, dispatch from exe) ---"
	@./$<

$(SHARED_LIB_DIR)/runtime.o: $(TESTS_DIR)/shared_lib/runtime.c oop.h | $(SHARED_LIB_DIR)
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

$(SHARED_LIB_DIR)/liboop.so: $(SHARED_LIB_DIR)/runtime.o
	$(CC) -shared $< -o $@ $(LDFLAGS)

$(SHARED_LIB_DIR)/shape.o: $(TESTS_DIR)/shared_lib/shape.c \
                           $(TESTS_DIR)/shared_lib/shape.h oop.h | $(SHARED_LIB_DIR)
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

$(SHARED_LIB_DIR)/libshape.so: $(SHARED_LIB_DIR)/shape.o $(SHARED_LIB_DIR)/liboop.so
	$(CC) -shared $< -L$(SHARED_LIB_DIR) -loop \
		-Wl,-rpath,'$$ORIGIN' -o $@ $(LDFLAGS)

$(SHARED_LIB_DIR)/main: $(TESTS_DIR)/shared_lib/main.c \
                        $(SHARED_LIB_DIR)/libshape.so $(SHARED_LIB_DIR)/liboop.so
	$(CC) $(CFLAGS) $< -L$(SHARED_LIB_DIR) -lshape -loop \
		-Wl,-rpath,'$$ORIGIN' -o $@ $(LDFLAGS)

$(SHARED_LIB_DIR):
	@mkdir -p $@

# ============================= IFACE SCALE =============================
iface_scale:
	@mkdir -p $(IFACE_SCALE_DIR)
	bash $(TESTS_DIR)/iface_scale/run.sh $(IFACE_SCALE_DIR) $(INC_DIR) $(CC)

clean:
	rm -rf $(BUILD_DIR)
