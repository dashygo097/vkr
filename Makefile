PROJECT_DIR := $(CURDIR)
BUILD_DIR ?= $(PROJECT_DIR)/build
INSTALL_DIR ?= $(BUILD_DIR)/install

CMAKE ?= cmake
CMAKE_ARGS ?=
JOBS ?=
BUILD_ARGS ?= $(JOBS)
INSTALL_ARGS ?=
RUN_ARGS ?=

build_config = $(if $(CONFIG),--config "$(CONFIG)")
build_target = $(if $(TARGET),--target "$(TARGET)")

.PHONY: all configure build targets run install clean help

all: build

configure:
	@echo "==> Configuring VulkGraph in $(BUILD_DIR)"
	@$(CMAKE) -S "$(PROJECT_DIR)" -B "$(BUILD_DIR)" $(CMAKE_ARGS)

build: configure
	@echo "==> Building $(if $(TARGET),$(TARGET),VulkGraph)"
	@$(CMAKE) --build "$(BUILD_DIR)" $(build_config) $(build_target) \
		--parallel $(BUILD_ARGS)

targets: configure
	@$(CMAKE) --build "$(BUILD_DIR)" $(build_config) --target help

run:
	@test -n "$(TARGET)" || { echo "Usage: make run TARGET=skybox" >&2; exit 2; }
	@$(MAKE) build
	@sample_dir="$(BUILD_DIR)/bin/$(TARGET)"; \
	if [ -x "$$sample_dir/$(TARGET)" ]; then \
		cd "$$sample_dir" && exec "./$(TARGET)" $(RUN_ARGS); \
	elif [ -x "$$sample_dir/$(TARGET).exe" ]; then \
		cd "$$sample_dir" && exec "./$(TARGET).exe" $(RUN_ARGS); \
	else \
		echo "No runnable sample found in $$sample_dir" >&2; exit 1; \
	fi

install:
	@echo "==> Installing VulkGraph package into $(INSTALL_DIR)"
	@$(CMAKE) --install "$(BUILD_DIR)" $(build_config) --prefix "$(INSTALL_DIR)" $(INSTALL_ARGS)

clean:
	@if [ -f "$(BUILD_DIR)/CMakeCache.txt" ]; then \
		echo "==> Cleaning CMake build targets"; \
		$(CMAKE) --build "$(BUILD_DIR)" $(build_config) --target clean --parallel $(BUILD_ARGS); \
	else \
		echo "==> Nothing to clean; $(BUILD_DIR) is not configured"; \
	fi

help:
	@printf '%s\n' \
	  'Targets' \
	  '  make / make build         Configure and build VulkGraph' \
	  '  make configure            Generate or update the CMake build' \
	  '  make targets              List build targets with Ninja or Make' \
	  '  make build TARGET=skybox  Build one CMake target' \
	  '  make run TARGET=skybox    Build and run a sample from its output directory' \
	  '  make install              Install the existing build' \
	  '  make clean                Clean build products and keep the CMake cache' \
	  '' \
	  'Examples' \
	  '  make CMAKE_ARGS="-DWINDOW_BACKEND=GLFW -DCMAKE_BUILD_TYPE=Release"' \
	  '  make build TARGET=skybox JOBS=1' \
	  '' \
	  'Build settings' \
	  '  CMAKE_ARGS                Arguments passed to CMake configure' \
	  '  CONFIG                    Configuration for multi-config generators' \
	  '  JOBS                      Maximum number of parallel build jobs' \
	  '  RUN_ARGS                  Arguments passed to the sample' \
	  '  BUILD_ARGS, INSTALL_ARGS' \
	  '' \
	  '  BUILD_DIR=$(BUILD_DIR)' \
	  '  INSTALL_DIR=$(INSTALL_DIR)'
