CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -Iinclude

MODULOS   = src/rule.c src/hash.c src/linear.c src/tss.c src/gen.c
CABECALHOS = $(wildcard include/*.h)

tss_demo: $(MODULOS) src/main.c $(CABECALHOS)
	$(CC) $(CFLAGS) -o $@ $(MODULOS) src/main.c

clean:
	rm -f tss_demo

.PHONY: clean
