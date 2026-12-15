# Keep object files and test objects for each ABI in separate directories.
.DEFAULT_GOAL := all
.NOTPARALLEL:
.PHONY: all 32bit 64bit build-library test build-test clean

BUILD_TYPE = .build_type
BUILD_ARCH ?= $(or $(lastword $(filter 32bit 64bit,$(MAKECMDGOALS))),$(filter 64bit 32bit,$(shell cat $(BUILD_TYPE) 2>/dev/null)),32bit)
BUILD_DIR := .build/$(BUILD_ARCH)
CFLAGS = $(if $(filter 64bit,$(BUILD_ARCH)),$(CFLAGS_64),$(CFLAGS_32))
ARCH_OBJECTS := $(addprefix $(BUILD_DIR)/,$(OBJS))
BUILD_RULES := $(lastword $(MAKEFILE_LIST))

all: $(or $(ARCH_ALL_TARGET),32bit)

32bit 64bit:
	$(MAKE) BUILD_ARCH=$@ build-library

build-library: $(BUILD_DIR)/$(TARGET)
	cp $< $(TARGET).tmp
	mv -f $(TARGET).tmp $(TARGET)
	echo "$(BUILD_ARCH)" > $(BUILD_TYPE)

$(BUILD_DIR)/$(TARGET): $(ARCH_OBJECTS)
	$(AR) $(ARFLAGS) $@ $^

ifneq ($(strip $(TEST_PROGRAM)),)
test:
	$(MAKE) BUILD_ARCH=$(BUILD_ARCH) build-test

build-test: $(BUILD_DIR)/$(TEST_PROGRAM).o $(ARCH_OBJECTS) $(TEST_DEPS)
	$(CPP) $(CFLAGS) $(CPPFLAGS) -o $(TEST_PROGRAM) $(filter %.o,$^) $(LIBS)

-include $(BUILD_DIR)/$(TEST_PROGRAM).d
endif

$(BUILD_DIR)/%.o: %.cpp Makefile $(BUILD_RULES) | $(BUILD_DIR)
	$(CPP) $(CFLAGS) $(CPPFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

$(BUILD_DIR)/%.o: %.c Makefile $(BUILD_RULES) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -rf .build
	rm -f *.o $(TEST_PROGRAM) $(EXTRA_CLEAN) *~ $(TARGET) $(TARGET).tmp $(BUILD_TYPE)

-include $(ARCH_OBJECTS:.o=.d)
