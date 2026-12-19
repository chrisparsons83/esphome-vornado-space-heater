# Host tests for the parts of the custom component that don't need ESPHome.
#   make test

CXX ?= g++
# -O1 because the decoder's knock and exposure sweeps take minutes unoptimised
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -g -O1
CPPFLAGS := -Icomponents/vornado_heater -isystem test/vendor

# Listed by name: ESPHome glue added to the component can't build on the host
PURE_SRCS := $(addprefix components/vornado_heater/,display_decoder.cpp display_realigner.cpp display_stabiliser.cpp heater_controller.cpp)
TEST_SRCS := $(wildcard test/*.cpp)
HEADERS := $(wildcard components/vornado_heater/*.h test/*.h)

.PHONY: test clean

test: build/host_tests
	./build/host_tests

build/host_tests: $(PURE_SRCS) $(TEST_SRCS) $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(PURE_SRCS) $(TEST_SRCS) -o $@

clean:
	rm -rf build
