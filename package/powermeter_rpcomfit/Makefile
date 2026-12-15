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
PROGRAMS = srv_penpowermeter cln_powermeter test_penpower
DRIVER_LIB = libpenguin_power.a
WIRE_OBJECT = $(BUILD_DIR)/powermeterWire.o
OBJECTS = penguin_power.o powermeterWire.o $(addsuffix .o,$(PROGRAMS))
RPCOM_ARCH := $(shell cat $(RPCOM_DIR)/.build_type 2>/dev/null)

.PHONY: all srv cln test clean $(PROGRAMS) $(DRIVER_LIB)
all: $(PROGRAMS)
srv: srv_penpowermeter
cln: cln_powermeter
test: test_penpower

srv_penpowermeter test_penpower: | $(DRIVER_LIB)
$(PROGRAMS): %: $(BUILD_DIR)/%
	install -C $< $@

$(DRIVER_LIB): $(BUILD_DIR)/$(DRIVER_LIB)
	install -m 644 -C $< $@

$(BUILD_DIR)/$(DRIVER_LIB): $(BUILD_DIR)/penguin_power.o
	$(AR) rcs $@ $^

$(BUILD_DIR)/srv_penpowermeter: $(BUILD_DIR)/srv_penpowermeter.o $(WIRE_OBJECT) $(BUILD_DIR)/$(DRIVER_LIB) $(RPCOM_LIB)
$(BUILD_DIR)/cln_powermeter: $(BUILD_DIR)/cln_powermeter.o $(WIRE_OBJECT)
$(BUILD_DIR)/test_penpower: $(BUILD_DIR)/test_penpower.o $(BUILD_DIR)/$(DRIVER_LIB) $(RPCOM_LIB)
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
