CXXFLAGS ?= -O2 -g -Wall
LDLIBS += -pthread

BUILD_ARCH ?= 32bit
ifeq ($(BUILD_ARCH),32bit)
ABI_FLAGS = -m32
else ifeq ($(BUILD_ARCH),64bit)
ABI_FLAGS = -m64
else
$(error BUILD_ARCH must be 32bit or 64bit)
endif

.DEFAULT_GOAL := all
BUILD_DIR = .build/$(BUILD_ARCH)
RPCOM_DIR = ../rpcomfit
RPCOM_LIB = $(RPCOM_DIR)/librpcomfit.a
PROGRAMS = srv_penfrontend cln_penfrontend test_penfrontend
DRIVER_LIB = libpenguin_frontend.a
WIRE_OBJECT = $(BUILD_DIR)/frontendWire.o
DRIVER_OBJECTS = frontend.o lakeshore_rpcomfit.o vacgauge_rpcomfit.o
OBJECTS = $(DRIVER_OBJECTS) frontendWire.o $(addsuffix .o,$(PROGRAMS))
RPCOM_ARCH := $(shell cat $(RPCOM_DIR)/.build_type 2>/dev/null)

.PHONY: all srv cln test clean $(PROGRAMS) $(DRIVER_LIB)
all: $(PROGRAMS)
srv: srv_penfrontend
cln: cln_penfrontend
test: test_penfrontend

srv_penfrontend test_penfrontend: | $(DRIVER_LIB)
$(PROGRAMS): %: $(BUILD_DIR)/%
	install -C $< $@

$(DRIVER_LIB): $(BUILD_DIR)/$(DRIVER_LIB)
	install -m 644 -C $< $@

$(BUILD_DIR)/$(DRIVER_LIB): $(addprefix $(BUILD_DIR)/,$(DRIVER_OBJECTS))
	$(AR) rcs $@ $^

$(BUILD_DIR)/srv_penfrontend: $(BUILD_DIR)/srv_penfrontend.o $(WIRE_OBJECT) $(BUILD_DIR)/$(DRIVER_LIB) $(RPCOM_LIB)
$(BUILD_DIR)/cln_penfrontend: $(BUILD_DIR)/cln_penfrontend.o $(WIRE_OBJECT)
$(BUILD_DIR)/test_penfrontend: $(BUILD_DIR)/test_penfrontend.o $(WIRE_OBJECT) $(BUILD_DIR)/$(DRIVER_LIB) $(RPCOM_LIB)
$(addprefix $(BUILD_DIR)/,$(PROGRAMS)):
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(ABI_FLAGS) -o $@ $^ $(LDLIBS)

ifneq ($(RPCOM_ARCH),$(BUILD_ARCH))
.PHONY: rpcom-abi
$(RPCOM_LIB): rpcom-abi
endif
$(RPCOM_LIB): $(addprefix $(RPCOM_DIR)/,Makefile rpcomfit.cpp rpcomfit.h fitprot.cpp fitprot.h) ../arch-library.mk
	$(MAKE) -C $(RPCOM_DIR) $(BUILD_ARCH)

$(BUILD_DIR)/%.o: %.cpp Makefile | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(ABI_FLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -rf .build .deps
	rm -f *.o $(PROGRAMS) $(DRIVER_LIB)

-include $(addprefix $(BUILD_DIR)/,$(OBJECTS:.o=.d))
