#ifndef TSS_H
#define TSS_H

#include "hash.h"

#define CAPACIDADE_INICIAL_TUPLAS 8

//Nó de uma trie binária: cada nível corresponde a um bit do endereço
typedef struct NoTrie {
    struct NoTrie *filhos[2];
    size_t num_regras;
} NoTrie;

//Todas as regras com o mesmo par de tamanhos de prefixo ficam na mesma tabela
typedef struct {
    int tamanho_origem;
    int tamanho_destino;
    int melhor_prioridade;  //Menor prioridade entre as regras da tupla
    TabelaHash tabela;
} Tupla;

typedef struct {
    Tupla *tuplas;  //em ordem crescente de melhor_prioridade
    size_t num_tuplas;
    size_t capacidade_tuplas;
    size_t num_regras;
    NoTrie *trie_origem;
    NoTrie *trie_destino;
} Classificador;

bool tss_iniciar(Classificador *classificador);
void tss_liberar(Classificador *classificador);

bool tss_inserir(Classificador *classificador, const Regra *regra);

bool tss_remover(Classificador *classificador, const Regra *regra);

//O algoritmo básico do artigo: consulta todas as tuplas
const Regra *tss_classificar_basico(const Classificador *classificador, const Pacote *pacote, size_t *consultas);

//A regra que vence para o pacote, ou NULL. Se `consultas` não for NULL, soma quantas tabelas hash foram consultadas.
const Regra *tss_classificar(const Classificador *classificador, const Pacote *pacote, size_t *consultas);

//Igual a tss_classificar, mas antes usa as tries para pular as tuplas que não podem casar
const Regra *tss_classificar_com_poda(const Classificador *classificador, const Pacote *pacote, size_t *consultas);

//true se todas as invariantes valem, incluindo: nenhum nó vazio nas tries, além da raiz.
bool tss_verificar(const Classificador *classificador);

#endif