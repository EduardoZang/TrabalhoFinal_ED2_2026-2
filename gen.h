/* geração de regras e pacotes sintéticos para testes e experimento.
   Usa um gerador próprio (splitmix64) em vez de rand()
*/

#ifndef GEN_H
#define GEN_H

#include "rule.h"

typedef struct {
    uint64_t estado;
} Gerador;

void gerador_semear(Gerador *gerador, uint64_t semente);
uint64_t gerador_proximo(Gerador *gerador);
uint32_t gerador_abaixo(Gerador *gerador, uint32_t limite);

typedef enum {
    DIST_POUCOS,   /* tamanhos em {0, 8, 16, 24, 32}, mais peso nos longos: no máximo 25 tuplas.
                      Imita conjuntos reais, onde predominam /16, /24 e /32. */
    DIST_UNIFORME  /* tamanhos uniformes de 0 a 32: até 1089 tuplas. Pior caso para o TSS. */
} Distribuicao;

const char *nome_distribuicao(Distribuicao distribuicao);

void gerar_regras(Regra *regras, size_t quantidade, Distribuicao distribuicao, Gerador *gerador);

Pacote gerar_pacote(const Regra *regras, size_t quantidade, double fracao_acerto, Gerador *gerador);

#endif