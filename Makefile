# PC build, host checks, and the camelCase / PascalCase naming check.
# The Arduino IDE builds the sketch. This file does not.

CXX ?= g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -I.
BUILD := build

PC_SOURCES := pc/pc_main.cpp sha1.cpp text.cpp date.cpp totp.cpp url.cpp
TEST_SOURCES := test/totp_test.cpp sha1.cpp text.cpp date.cpp totp.cpp url.cpp
HEADERS := sha1.h text.h date.h totp.h url.h clock.h

.PHONY: all test lint run once verify clean

all: $(BUILD)/totp

$(BUILD)/totp: $(PC_SOURCES) $(HEADERS)
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $(PC_SOURCES) -o $@

$(BUILD)/totp_test: $(TEST_SOURCES) $(HEADERS)
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $(TEST_SOURCES) -o $@

$(BUILD)/HardwareAuthenticator.cpp: HardwareAuthenticator.ino
	mkdir -p $(BUILD)
	cp $< $@

test: $(BUILD)/totp_test
	$(BUILD)/totp_test

run: $(BUILD)/totp
	$(BUILD)/totp $(if $(URL),"$(URL)")

once: $(BUILD)/totp
	$(BUILD)/totp --once $(if $(URL),"$(URL)")

verify:
	@test -n "$(SECRET)" || { echo "SECRET is required" >&2; exit 1; }
	@test -n "$(CODE)" || { echo "CODE is required" >&2; exit 1; }
	python3 -m pip install -r pc/requirements.txt --trusted-host pypi.org --trusted-host files.pythonhosted.org
	python3 pc/verify_totp.py "$(SECRET)" "$(CODE)" --digits $(if $(DIGITS),$(DIGITS),6)

lint: $(BUILD)/HardwareAuthenticator.cpp
	@command -v clang-tidy >/dev/null 2>&1 || { echo "clang-tidy is required for make lint" >&2; exit 1; }
	clang-tidy $(PC_SOURCES) $(TEST_SOURCES) clock.cpp display.cpp gps.cpp scanner.cpp button.cpp memory.cpp menu.cpp $(BUILD)/HardwareAuthenticator.cpp \
	  --warnings-as-errors=readability-identifier-naming -- \
	  -std=c++17 -I. -Ilint -include lint/Arduino.h

clean:
	rm -rf $(BUILD)
