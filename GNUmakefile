# Standard stuff

.SUFFIXES:

MAKEFLAGS+= --no-builtin-rules          # Disable the built-in implicit rules.
MAKEFLAGS+= --no-builtin-variables      # Disable the built-in variable settings.
MAKEFLAGS+= --warn-undefined-variables  # Warn when an undefined variable is referenced.

export hostSystemName=$(shell uname)
export GCOV=llvm-cov gcov
export CPM_USE_LOCAL_PACKAGES=YES

ifeq (${hostSystemName},Darwin)
  export LLVM_PREFIX:=$(shell brew --prefix llvm)
  export LLVM_DIR?=$(shell realpath ${LLVM_PREFIX})
  export PATH:=${LLVM_DIR}/bin:${PATH}
  export CC:=clang
  export CXX:=clang++

  ### to test g++-16:
  # export CC:=gcc-16
  # export CXX:=g++-16
  # export CXXFLAGS:=-stdlib=libstdc++
else ifeq (${hostSystemName},Linux)
  export LLVM_DIR?=/usr/lib/llvm-23
  export PATH:=${LLVM_DIR}/bin:${PATH}
  export CXX:=clang++-23
endif

export CMAKE_PREFIX_PATH:=$(CURDIR)/stagedir:${CMAKE_PREFIX_PATH}

CPPFILES:=$(shell git ls-files ::*.cpp | grep -vw tests)

PRESET?=release
_build_path:=build/$(PRESET)

.PHONY: all ctest check check-examples clean distclean format

# default target rule
all: .init compile_commands.json ## Make all with cmake workflow preset
	cmake --workflow $(PRESET)

.init: CMakeUserPresets.json CMakePresets.json CMakeLists.txt ## Configure cmake preset in VERBOSE mode
	cmake --version
	cmake --preset $(PRESET) \
		-D CMAKE_CXX_STANDARD=26 \
		--fresh --log-level=VERBOSE
	touch $@

check-examples: .init compile_commands.json ## Run clang-tidy on examples
	run-clang-tidy examples

.PHONY: compile_commands.json
compile_commands.json: $(_build_path)/compile_commands.json
	if [ "X$(shell readlink compile_commands.json)" != "X$(_build_path)/compile_commands.json" ] ; then \
		ln -fs $< $@; \
	fi

clean: $(_build_path)  ## Clean build arthefacts
	-ninja -C $< $@
	-find $< -name '*.gcda' -delete

distclean: # XXX clean  ## Make real clean
	rm -rf $(_build_path) build-* coverage/* ctags
	rm -rf build .cache
	rm -f CMakeUserPresets.json \
	compile_commands.json \
	.init
	find . -name '*~' -delete

CMakeUserPresets.json: cmake/CMakeUserPresets.json
	-test -f CMakeUserPresets.json || ln -f -s cmake/CMakeUserPresets.json .

check: $(_build_path)  ## Run clang-tidy on source files
	run-clang-tidy -p $(_build_path) $(CPPFILES)

fix: $(_build_path)  ## Run clang-tidy --fix
	run-clang-tidy -p $(_build_path) -fix -checks='-*,\
hicpp-explicit-conversions,\
hicpp-member-init,\
hicpp-named-parameter,\
misc-const-correctness,\
modernize-deprecated-headers,\
modernize-loop-convert,\
modernize-return-braced-init-list,\
modernize-use-nodiscard,\
modernize-use-std-print,\
modernize-use-trailing-return-type,\
performance-avoid-endl,\
performance-unnecessary-value-param,\
readability-avoid-const-params-in-decls,\
readability-braces-around-statements,\
readability-container-data-pointer,\
readability-container-size-empty,\
-readability-convert-member-functions-to-static,\
readability-else-after-return,\
readability-identifier-naming,\
readability-implicit-bool-conversion,\
readability-make-member-function-const,\
readability-redundant-member-init,\
readability-redundant-parentheses,\
readability-simplify-boolean-expr,\
readability-static-accessed-through-instance,\
readability-use-concise-preprocessor-directives,\
readability-use-std-min-max,\
' \
	 $(CPPFILES)

ctest: all  ## Run ctest --repeat-until-fail 9 ...
	# NOTE: simple examples only!
	# $(_build_path)/async_tcp_echo_server 8000
	# cat rrcp.txt | $(_build_path)/async_tcp_echo_client localhost 8000
	# -$(_build_path)/ async_tcp_echo_client localhost
	# -echo | $(_build_path)/async_tcp_echo_client localhost 8001
	# -killall async_tcp_echo_server
	ctest --test-dir $(_build_path) --rerun-failed --output-on-failure --repeat-until-fail 1
	ctest --test-dir $(_build_path) --output-on-failure -R 'async_future_client-test$$' --repeat-until-fail 9
	ctest --test-dir $(_build_path) --output-on-failure -R 'rrcp_async_tcp_client-test$$' --repeat-until-fail 9
	ctest --test-dir $(_build_path) --output-on-failure -R 'rrcp_async_tcp_client_threadsafe-test$$' --repeat-until-fail 9
	gcovr

format: distclean  ## Format all files with pre-commit
	pre-commit run --all
	# -codespell
	# git ls-files ::*.cpp ::*.hpp ::*.json | xargs clang-format -i
	# git ls-files ::*CMakeLists.txt ::*.cmake | xargs gersemi -i --no-warn-about-unknown-commands
	# git ls-files ::*.py | xargs black

# Helper targets
.PHONY: env info

env: ## Show env
	$(foreach v, $(.VARIABLES), $(info $(v) = $($(v))))

info: ## Show this help.
	@awk 'BEGIN {FS = ":.*?## "} /^[.a-zA-Z_-]+:.*?## / {printf "\033[36m%-30s\033[0m %s\n", $$1, $$2}' $(MAKEFILE_LIST) | sort

# NOTE: double-colon targets which has no prerequisites must always remade by gmake?
#  Prerequisite 'GNUmakefile' is newer than target '.init'.
#  -> Must remake target '.init'.
# NOTE: impizit handled by gmake! GNUmakefile :: ;
# NO if exists TODO(CK): cmake/CMakeUserPresets.json :: ;

# Anything we don't know how to build will use this rule.
% ::
	ninja -C $(_build_path) $(@)
