CC       = gcc
CFLAGS   = -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude
DBGFLAGS = -std=c11 -Wall -Wextra -O1 -g -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer

MODULOS    = src/rule.c src/hash.c src/linear.c src/tss.c src/gen.c
CABECALHOS = $(wildcard include/*.h)

all: tss_demo tss_test tss_bench

tss_bench: $(MODULOS) bench/bench.c $(CABECALHOS)
	$(CC) $(CFLAGS) -o $@ $(MODULOS) bench/bench.c

# Experimento completo: CSV, tabela-resumo e gráficos em results/
bench: tss_bench
	bash scripts/rodar_experimento.sh

tss_demo: $(MODULOS) src/main.c $(CABECALHOS)
	$(CC) $(CFLAGS) -o $@ $(MODULOS) src/main.c

tss_test: $(MODULOS) tests/test_tss.c $(CABECALHOS)
	$(CC) $(CFLAGS) -o $@ $(MODULOS) tests/test_tss.c

# Testes de correção + a demo (que também confere os métodos entre si)
test: tss_test tss_demo
	./tss_test
	./tss_demo > /dev/null && echo "[ok] demo: todos os métodos concordam"

# Testes com AddressSanitizer e UBSan: acessos inválidos, vazamentos e comportamento indefinido
asan:
	$(CC) $(DBGFLAGS) -o tss_test_asan $(MODULOS) tests/test_tss.c
	./tss_test_asan

# Testes no Valgrind: vazamentos de memória
valgrind: tss_test
	valgrind --leak-check=full --error-exitcode=1 ./tss_test

clean:
	rm -f tss_demo tss_test tss_test_asan tss_bench

.PHONY: all test asan valgrind bench clean