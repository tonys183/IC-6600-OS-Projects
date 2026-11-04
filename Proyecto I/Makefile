CC = gcc
CFLAGS = -O3
CPPFLAGS = -I.
LDLIBS = -lm
FUENTES := $(shell find . -name "*.c")
CABECERAS := $(shell find . -name "*.h")

.PHONY: all clean

all: rectangulos

rectangulos: $(FUENTES) $(CABECERAS)
	$(CC) $(CFLAGS) $(FUENTES) -o $@ $(CPPFLAGS) $(LDLIBS)

clean:
	rm -f rectangulos
