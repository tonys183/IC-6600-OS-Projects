TARGET   := node
BUILD    := build/release

SRC_DIRS := cli communication peer ring_maintenance routing storage structs metrics

CXXFLAGS := -std=c++17 -Wall -Wextra -pthread
LDFLAGS  := -pthread

ifeq ($(MODE),debug)
    CXXFLAGS += -g -O0 -fsanitize=address,undefined
    LDFLAGS  += -fsanitize=address,undefined
    BUILD    := build/debug
    TARGET   := node_debug
else
    CXXFLAGS += -O2
endif

SRCS := main.cpp $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJS := $(SRCS:%.cpp=$(BUILD)/%.o)
DEPS := $(OBJS:.o=.d)

.PHONY: all debug run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

debug:
	$(MAKE) MODE=debug

run: $(TARGET)
	./$(TARGET) $(ARGS)

clean:
	rm -rf build $(TARGET) node_debug

-include $(DEPS)
.PHONY: experiments

build/experiments: experiments/experiments.h routing/hash.h $(filter $(BUILD)/communication/%,$(OBJS))
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -x c++ $< -x none $(filter %.o,$^) -o $@ $(LDFLAGS)

experiments: node build/experiments
	./build/experiments

.PHONY: help
help:
	@printf '%s\n' \
	  'make -j4                           Compilar el nodo en Linux con g++ y C++17' \
	  './node 127.0.0.1 5101 [k] [m]     Iniciar un nodo (k=3 y m=8 por omisión)' \
	  './node 127.0.0.1 5102             Iniciar otro nodo en una segunda terminal' \
	  'join 127.0.0.1 5101               Unirse desde la consola del segundo nodo' \
	  'make experiments                  Generar los CSV y SVG en experiments/resultados/'
