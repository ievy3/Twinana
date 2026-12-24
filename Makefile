# make ARCH=amd64 (this computer) or ARCH=arm64 (the handheld), after tools/setup-build.sh. Run it in WSL/Ubuntu 24.04.
ARCH ?= amd64
ENV_DIR ?= $(HOME)/.cache/banana-twitch
OUT = $(ENV_DIR)/obj-$(ARCH)
VERSION := $(shell cat VERSION)
COMMIT := $(shell git describe --always --dirty --exclude='*' 2>/dev/null || echo local)
ifeq ($(ARCH),arm64)
TRIPLET = aarch64-linux-gnu
CXX = aarch64-linux-gnu-g++
TUNE = -mcpu=cortex-a55
else
TRIPLET = x86_64-linux-gnu
CXX = g++
# a stand-in server for tests, on this computer only: never in the handheld's build
TUNE = -DTWINANA_TEST_HOOKS
endif
CLIENT_ID := $(shell tr -cd "a-z0-9" < CLIENT_ID 2>/dev/null)
ROOT = $(ENV_DIR)/$(ARCH)
FF = $(ENV_DIR)/ff-$(ARCH)
CPPFLAGS = -Isrc -I$(ROOT)/usr/include/SDL2 -I$(ROOT)/usr/include/$(TRIPLET) -I$(OUT)/inc -I$(FF)/include
CXXFLAGS = -std=c++17 -O2 -g $(TUNE) -Wall -Wextra -MMD -MP -pthread
LDFLAGS = -L$(OUT) -L$(ROOT)/usr/lib/$(TRIPLET) -L$(FF)/lib -Wl,--allow-shlib-undefined -Wl,-rpath,'$$ORIGIN/../lib' -pthread -rdynamic
LIBS = -lSDL2_ttf -lSDL2 -lcurl -lavformat -lavcodec -lswresample -lavutil

LOGIC = arabic menumem sound sha256 update emotes json http hls twitch chat store applog account helix keyboard touch lang pinyin levels
OBJS = $(patsubst src/%.cpp,$(OUT)/%.o,$(wildcard src/*.cpp)) $(OUT)/version.o $(OUT)/qrcodegen.o

all: $(OUT)/twinana
# (the helper it runs beside it is for the handheld alone: it handles its processor's registers)
ifeq ($(ARCH),arm64)
all: $(OUT)/menutrim
endif
test: $(OUT)/unit
	$(OUT)/unit
probe: $(OUT)/probe
signin: $(OUT)/signin

# curl's headers alone (its folder also holds the other architecture's C headers)
$(OUT)/inc/.stamp:
	mkdir -p $(OUT)/inc && ln -sfn $(ENV_DIR)/arm64/usr/include/aarch64-linux-gnu/curl $(OUT)/inc/curl && touch $@
# BananaOS's libcurl is used at run time. It's linked through an empty stand-in, so the binary asks for the functions by
# name only and not for the symbol versions of Ubuntu's build, which another build of libcurl doesn't have
$(OUT)/libcurl.so: Makefile
	mkdir -p $(OUT)
	for f in global_init easy_init easy_cleanup easy_reset easy_setopt easy_perform easy_strerror easy_getinfo easy_send easy_recv slist_append slist_free_all; do \
		echo "void curl_$$f(void){}"; done | $(CXX:g++=gcc) -x c -shared -fPIC -Wl,-soname,libcurl.so.4 -o $@ -
$(OUT)/version.cpp: VERSION REPOSITORY AUTHOR Makefile $(wildcard CLIENT_ID .git/HEAD .git/index)
	mkdir -p $(OUT)
	printf '#include "version.h"\nnamespace app { const char* const VERSION = "%s"; const char* const COMMIT = "%s"; const char* const CLIENT_ID = "%s"; const char* const REPOSITORY = "%s"; const char* const AUTHOR = "%s"; }\n' '$(VERSION)' '$(COMMIT)' '$(CLIENT_ID)' "$$(cat REPOSITORY)" "$$(cat AUTHOR)" > $@
$(OUT)/version.o: $(OUT)/version.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/qrcodegen.o: third_party/qrcodegen/qrcodegen.cpp $(OUT)/inc/.stamp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/%.o: src/%.cpp $(OUT)/inc/.stamp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/t_%.o: tests/%.cpp $(OUT)/inc/.stamp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/menutrim: src/menutrim.c
	$(CXX:g++=gcc) -O2 -Wall -s -o $@ $<
$(OUT)/twinana: $(OBJS) $(OUT)/libcurl.so
	$(CXX) $(OBJS) $(LDFLAGS) $(LIBS) -o $@
$(OUT)/unit: $(OUT)/t_unit.o $(LOGIC:%=$(OUT)/%.o) $(OUT)/version.o $(OUT)/libcurl.so
	$(CXX) $(filter %.o,$^) $(LDFLAGS) -lcurl -o $@
$(OUT)/signin: $(OUT)/t_signin.o $(LOGIC:%=$(OUT)/%.o) $(OUT)/version.o $(OUT)/libcurl.so
	$(CXX) $(filter %.o,$^) $(LDFLAGS) -lcurl -o $@
$(OUT)/probe: $(OUT)/t_probe.o $(LOGIC:%=$(OUT)/%.o) $(OUT)/player.o $(OUT)/version.o $(OUT)/libcurl.so
	$(CXX) $(filter %.o,$^) $(LDFLAGS) $(LIBS) -o $@
.SECONDARY:
-include $(wildcard $(OUT)/*.d)
