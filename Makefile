SHELL := /bin/bash
.DELETE_ON_ERROR:

DEPS_DIR ?= $(CURDIR)/.deps/exts-linux
BUILD_DIR ?= $(CURDIR)/.build/linux-l4d2
DIST_DIR ?= $(CURDIR)/dist
SM = $(DEPS_DIR)/sourcemod-1.12
MMS = $(DEPS_DIR)/mmsource-1.12
HL2 = $(DEPS_DIR)/hl2sdk-l4d2
SAFETYHOOK = $(SM)/public/safetyhook
PYTHON ?= python3
SMX_DEPS_DIR ?= $(CURDIR)/.deps/smx
SPCOMP ?= $(SMX_DEPS_DIR)/spcomp64

TARGET = $(BUILD_DIR)/l4d2_hibernation.ext.2.l4d2.so
PLATFORM_FLAGS = -m32 -fPIC -fvisibility=hidden -fno-strict-aliasing -msse2
SDK_DEFINES = -D_LINUX -DLINUX -DPOSIX -DGNUC -DCOMPILER_GCC -DNDEBUG -DHAVE_STDINT_H \
              -DSE_ORANGEBOX=3 -DSE_LEFT4DEAD=13 -DSE_LEFT4DEAD2=16 -DSOURCE_ENGINE=16 \
              -Dstricmp=strcasecmp -D_stricmp=strcasecmp -D_snprintf=snprintf -D_vsnprintf=vsnprintf
SDK_HEADERS = $(SM)/public $(SM)/public/extensions $(SM)/sourcepawn/include \
              $(SM)/public/amtl $(SM)/public/amtl/amtl $(MMS)/core $(MMS)/core/sourcehook \
              $(HL2)/public $(HL2)/public/engine $(HL2)/public/tier0 $(HL2)/public/tier1 \
              $(HL2)/public/mathlib $(HL2)/public/vstdlib $(HL2)/common
SDK_INCLUDES = -Iextension $(foreach dir,$(SDK_HEADERS),-isystem "$(dir)")
SAFETY_INCLUDES = -I"$(SAFETYHOOK)/include" -I"$(SAFETYHOOK)/zydis"
SAFETY_SOURCES = allocator easy inline_hook mid_hook utility vmt_hook os.linux
SAFETY_OBJECTS = $(addprefix $(BUILD_DIR)/safetyhook/,$(addsuffix .o,$(SAFETY_SOURCES))) $(BUILD_DIR)/safetyhook/Zydis.o
OBJECTS = $(BUILD_DIR)/extension.o $(BUILD_DIR)/smsdk_ext.o $(BUILD_DIR)/convar.o $(SAFETY_OBJECTS)

.PHONY: help deps-exts-linux deps-smx build-exts-linux package-exts-linux release-linux validate-artifact-linux test-ci test-native test-api check-ci

help:
	@printf '%s\n' \
	  'make deps-exts-linux          Descargar SDK fijados en el proyecto' \
	  'make deps-smx                 Preparar el compilador SourcePawn' \
	  'make build-exts-linux         Compilar la extensión Linux x86' \
	  'make package-exts-linux       Preparar el árbol de instalación' \
	  'make release-linux            Generar el ZIP local' \
	  'make validate-artifact-linux  Comprobar el contenido y ELF del ZIP' \
	  'make test-ci                  Probar transiciones y compilar un consumidor SourcePawn'

deps-exts-linux:
	bash scripts/deps/fetch-linux.sh "$(DEPS_DIR)"

deps-smx:
	$(PYTHON) scripts/deps/fetch-sourcepawn.py "$(SMX_DEPS_DIR)"

build-exts-linux: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) -m32 -shared -Wl,--no-undefined -Wl,-rpath,'$$ORIGIN/../../../../bin' $^ \
	  "$(HL2)/lib/linux/tier1_i486.a" -L"$(HL2)/lib/linux" \
	  -ltier0_srv -lvstdlib_srv -pthread -ldl $(LDFLAGS) -o "$@"

$(BUILD_DIR)/extension.o: extension/extension.cpp extension/compatibility.h extension/transition.h extension/smsdk_config.h
	@mkdir -p "$(@D)"
	$(CXX) $(PLATFORM_FLAGS) $(SDK_DEFINES) $(SDK_INCLUDES) $(SAFETY_INCLUDES) \
	  -std=c++17 -O2 -Wall -Wextra -Werror -Wno-unused-parameter $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/smsdk_ext.o: $(SM)/public/smsdk_ext.cpp extension/smsdk_config.h
	@mkdir -p "$(@D)"
	$(CXX) $(PLATFORM_FLAGS) $(SDK_DEFINES) $(SDK_INCLUDES) \
	  -std=c++17 -O2 $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/convar.o: $(HL2)/tier1/convar.cpp
	@mkdir -p "$(@D)"
	$(CXX) $(PLATFORM_FLAGS) $(SDK_DEFINES) $(SDK_INCLUDES) \
	  -std=c++17 -O2 $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/safetyhook/%.o: $(SAFETYHOOK)/src/%.cpp
	@mkdir -p "$(@D)"
	$(CXX) $(PLATFORM_FLAGS) $(SAFETY_INCLUDES) -std=c++17 -O2 $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/safetyhook/Zydis.o: $(SAFETYHOOK)/zydis/Zydis.c
	@mkdir -p "$(@D)"
	$(CC) $(PLATFORM_FLAGS) $(SAFETY_INCLUDES) -O2 $(CFLAGS) -MMD -MP -c "$<" -o "$@"

-include $(OBJECTS:.o=.d)

package-exts-linux: build-exts-linux
	$(PYTHON) scripts/package/package.py stage "$(TARGET)" "$(DIST_DIR)"

release-linux: package-exts-linux
	$(PYTHON) scripts/package/package.py release "$(TARGET)" "$(DIST_DIR)"

validate-artifact-linux:
	$(PYTHON) scripts/package/package.py validate "$(TARGET)" "$(DIST_DIR)"

test-ci: test-native test-api

test-native:
	@mkdir -p .build/tests
	$(CXX) -std=c++17 -Wall -Wextra -Werror -Iextension tests/native/transition.cpp -o .build/tests/transition
	.build/tests/transition
	$(CXX) -std=c++17 -Wall -Wextra -Werror -Iextension tests/native/compatibility.cpp -o .build/tests/compatibility
	.build/tests/compatibility

test-api:
	@mkdir -p .build/tests
	"$(SPCOMP)" -E "-i$(SM)/plugins/include" -iaddons/sourcemod/scripting/include \
	  tests/sourcepawn/api.sp -o.build/tests/api.smx
	"$(SPCOMP)" -E "-i$(SM)/plugins/include" -iaddons/sourcemod/scripting/include \
	  tests/sourcepawn/cycle.sp -o.build/tests/cycle.smx

check-ci:
	actionlint .github/workflows/ci.yml
