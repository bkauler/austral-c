CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra
SRC = $(wildcard src/*.c)

austral-c: $(SRC) $(wildcard src/*.h)
	$(CC) $(CFLAGS) -o $@ $(SRC)

convert-syntax: tools/convert-syntax.c
	$(CC) $(CFLAGS) -o $@ tools/convert-syntax.c

test: austral-c convert-syntax
	sh test/run.sh

examples: austral-c
	$(MAKE) -C examples

clean:
	rm -f austral-c convert-syntax standard/test_bin standard/test_bin.c examples/*/main examples/*/main.c

.PHONY: test examples clean
