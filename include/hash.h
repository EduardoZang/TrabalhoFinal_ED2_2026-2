#ifndef HASH_H
#define HASH_H

#include "rule.h"

#define CAPACIDADE_INICIAL 8
#define CARGA_MAXIMA 0.75

typedef struct NoRegra {
    Regra regra;
    struct NoRegra *proximo;
} NoRegra;

typedef struct NoChave {
    uint32_t origem;          /* chave: endereço de origem já mascarado */
    uint32_t destino;         /* chave: endereço de destino já mascarado */
    NoRegra *regras;          /* regras com esta chave, a que vence primeiro */
    struct NoChave *proximo;  /* próxima chave no mesmo balde */
} NoChave;

typedef struct {
    NoChave **baldes;
    size_t capacidade;
    size_t num_chaves;
    size_t num_regras;
} TabelaHash;

typedef void (*FuncaoVisita)(const Regra *regra, void *contexto);

bool tabela_iniciar(TabelaHash *tabela);
void tabela_liberar(TabelaHash *tabela);

/* Guarda uma cópia da regra. Só devolve false se faltar memória. */
bool tabela_inserir(TabelaHash *tabela, const Regra *regra);

/* Remove a regra com essa chave e esse id. Se `removida` não for NULL, copia a regra
 * para lá. Devolve false se a regra não estiver na tabela. */
bool tabela_remover(TabelaHash *tabela, uint32_t origem, uint32_t destino, int id, Regra *removida);

/* A regra que vence entre as que têm essa chave, ou NULL. Se `passos` não for NULL,
 * soma quantos nós de chave foram visitados no balde (para medir colisões). */
const Regra *tabela_buscar(const TabelaHash *tabela, uint32_t origem, uint32_t destino, size_t *passos);

void tabela_percorrer(const TabelaHash *tabela, FuncaoVisita visitar, void *contexto);

/* true se todas as invariantes valem. */
bool tabela_verificar(const TabelaHash *tabela);

#endif