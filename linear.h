#ifndef LINEAR_H
#define LINEAR_H

#include "rule.h"

#define CAPACIDADE_INICIAL_LISTA 16

typedef struct {
    Regra *regras;
    size_t num_regras;
    size_t capacidade;
} ListaLinear;

bool linear_iniciar(ListaLinear *lista);
void linear_liberar(ListaLinear *lista);

/* Guarda uma cópia da regra. Só devolve false se faltar memória. */
bool linear_inserir(ListaLinear *lista, const Regra *regra);

/* Remove a regra com os mesmos prefixos e o mesmo id. Devolve false se ela não estiver na lista. */
bool linear_remover(ListaLinear *lista, const Regra *regra);

/* Compara o pacote com todas as regras e devolve a que vence, ou NULL. Se `comparacoes`
 * não for NULL, soma quantas regras foram comparadas. O ponteiro vale até a próxima
 * inserção ou remoção. */
const Regra *linear_classificar(const ListaLinear *lista, const Pacote *pacote, size_t *comparacoes);

#endif
