# Makefile - Proyecto DHT (Chord)
#
# Uso (desde la carpeta del proyecto):
#   make                       compila el ejecutable ./nodo
#   make -j4                   lo mismo, en paralelo
#   make debug                 compila ./nodo_debug (simbolos + sanitizers)
#   make run ARGS="127.0.0.1 5000"   compila y ejecuta ./nodo
#   make clean                 borra lo generado
#
# Los .cpp se descubren solos: al agregar un archivo en cualquiera de las
# carpetas de SRC_DIRS no hay que tocar este Makefile.

TARGET   := nodo
BUILD    := build/release

# Carpetas con codigo fuente (main.cpp esta en la raiz).
SRC_DIRS := cli communication peer ring_maintenance routing storage structs metrics

CXXFLAGS := -std=c++17 -Wall -Wextra -pthread
LDFLAGS  := -pthread

# make MODE=debug (o `make debug`): sin optimizar, con simbolos y detectores de
# errores de memoria. Usa su propio directorio para no mezclar objetos.
ifeq ($(MODE),debug)
    CXXFLAGS += -g -O0 -fsanitize=address,undefined
    LDFLAGS  += -fsanitize=address,undefined
    BUILD    := build/debug
    TARGET   := nodo_debug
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

# -MMD -MP: genera un .d con los headers que incluye cada .cpp, para que al
# cambiar un .h se recompilen solo los .cpp que lo usan.
$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

debug:
	$(MAKE) MODE=debug

run: $(TARGET)
	./$(TARGET) $(ARGS)

clean:
	rm -rf build $(TARGET) nodo_debug

-include $(DEPS)