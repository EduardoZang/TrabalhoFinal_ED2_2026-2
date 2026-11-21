#include "tss.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* Um bit para cada tamanho de prefixo possível, de 0 a 32. */
#define TODOS_OS_TAMANHOS ((1ULL << 33) - 1)

//Tries

/* posicao 0 é o bit mais à esquerda do endereço. */
static int bit_do_endereco(uint32_t endereco, int posicao)
{
    return (endereco >> (31 - posicao)) & 1;
}

/* Desce pela trie seguindo os bits do prefixo, criando os nós que faltarem. */
static NoTrie *trie_criar_caminho(NoTrie *raiz, Prefixo prefixo)
{
    NoTrie *no = raiz;

    for (int posicao = 0; posicao < prefixo.tamanho; posicao++) {
        int bit = bit_do_endereco(prefixo.endereco, posicao);

        if (no->filhos[bit] == NULL) {
            no->filhos[bit] = calloc(1, sizeof *no->filhos[bit]);
            if (no->filhos[bit] == NULL) return NULL;
        }
        no = no->filhos[bit];
    }
    return no;
}

/* Desce até o nó do prefixo e, se `descontar`, tira uma regra dele. Na volta, apaga
   cada nó que ficou sem regras e sem filhos. Devolve true se `no` ficou vazio, para
   quem chamou poder apagá-lo. Quem chama nunca apaga a raiz. */

static bool trie_remover(NoTrie *no, Prefixo prefixo, int posicao, bool descontar)
{
    if (posicao == prefixo.tamanho) {
        if (descontar)
            no->num_regras--;
    } else {
        int bit = bit_do_endereco(prefixo.endereco, posicao);
        NoTrie *filho = no->filhos[bit];

        if (filho != NULL && trie_remover(filho, prefixo, posicao + 1, descontar)) {
            free(filho);
            no->filhos[bit] = NULL;
        }
    }
    return no->num_regras == 0 && no->filhos[0] == NULL && no->filhos[1] == NULL;
}

// Liga o bit de cada tamanho em que existe pelo menos uma regra cujo prefixo contém o endereço.
static uint64_t trie_tamanhos_que_casam(const NoTrie *raiz, uint32_t endereco)
{
    uint64_t tamanhos = 0;
    const NoTrie *no = raiz;

    for (int profundidade = 0; no != NULL; profundidade++) {
        if (no->num_regras > 0)
            tamanhos |= 1ULL << profundidade;

        if (profundidade == 32) break;

        no = no->filhos[bit_do_endereco(endereco, profundidade)];
    }
    return tamanhos;
}

static void trie_liberar(NoTrie *no)
{
    if (no == NULL) return;

    trie_liberar(no->filhos[0]);
    trie_liberar(no->filhos[1]);
    free(no);
}

static size_t trie_contar_regras(const NoTrie *no)
{
    if (no == NULL) return 0;

    return no->num_regras + trie_contar_regras(no->filhos[0]) + trie_contar_regras(no->filhos[1]);
}

//Todo nó, menos a raiz, tem pelo menos uma regra ou um filho.

static bool trie_sem_nos_vazios(const NoTrie *no, bool eh_raiz)
{
    if (no == NULL) return true;

    if (!eh_raiz && no->num_regras == 0 && no->filhos[0] == NULL && no->filhos[1] == NULL)
        return false;

    return trie_sem_nos_vazios(no->filhos[0], false) && trie_sem_nos_vazios(no->filhos[1], false);
} 

static Tupla *encontrar_tupla(const Classificador *classificador, int tamanho_origem, int tamanho_destino)
{
    for (size_t i = 0; i < classificador->num_tuplas; i++) {
        Tupla *tupla = &classificador->tuplas[i];

        if (tupla->tamanho_origem == tamanho_origem && tupla->tamanho_destino == tamanho_destino)
            return tupla;
    }
    return NULL;
}

static bool crescer(Classificador *classificador)
{
    size_t nova_capacidade = classificador->capacidade_tuplas * 2;
    Tupla *novas_tuplas = realloc(classificador->tuplas, nova_capacidade * sizeof *novas_tuplas);

    if (novas_tuplas == NULL) return false;

    classificador->tuplas = novas_tuplas;
    classificador->capacidade_tuplas = nova_capacidade;
    return true;
}

//A tupla nova entra no fim, ainda vazia

static Tupla *criar_tupla(Classificador *classificador, int tamanho_origem, int tamanho_destino)
{
    if (classificador->num_tuplas == classificador->capacidade_tuplas && !crescer(classificador))
        return NULL;

    Tupla *tupla = &classificador->tuplas[classificador->num_tuplas];
    if (!tabela_iniciar(&tupla->tabela)) return NULL;

    tupla->tamanho_origem = tamanho_origem;
    tupla->tamanho_destino = tamanho_destino;
    tupla->melhor_prioridade = INT_MAX;
    classificador->num_tuplas++;
    return tupla;
}

//Tira a tupla do vetor e puxa as seguintes uma casa para trás, mantendo a ordem

static void remover_tupla(Classificador *classificador, Tupla *tupla)
{
    size_t indice = (size_t)(tupla - classificador->tuplas);
    size_t quantas_depois = classificador->num_tuplas - indice - 1;

    tabela_liberar(&tupla->tabela);
    memmove(tupla, tupla + 1, quantas_depois * sizeof *tupla);
    classificador->num_tuplas--;
}

static int comparar_tuplas(const void *a, const void *b)
{
    const Tupla *tupla_a = a;
    const Tupla *tupla_b = b;

    if (tupla_a->melhor_prioridade < tupla_b->melhor_prioridade) return -1;
    if (tupla_a->melhor_prioridade > tupla_b->melhor_prioridade) return 1;
    return 0;
}

static void ordenar_tuplas(Classificador *classificador)
{
    qsort(classificador->tuplas, classificador->num_tuplas, sizeof *classificador->tuplas, comparar_tuplas);
}

static void guardar_menor_prioridade(const Regra *regra, void *contexto)
{
    int *menor_prioridade = contexto;

    if (regra->prioridade < *menor_prioridade)
        *menor_prioridade = regra->prioridade;
}

static void recalcular_melhor_prioridade(Tupla *tupla)
{
    tupla->melhor_prioridade = INT_MAX;
    tabela_percorrer(&tupla->tabela, guardar_menor_prioridade, &tupla->melhor_prioridade);
}

//Classificador

bool tss_iniciar(Classificador *classificador)
{
    classificador->capacidade_tuplas = CAPACIDADE_INICIAL_TUPLAS;
    classificador->num_tuplas = 0;
    classificador->num_regras = 0;
    classificador->tuplas = malloc(classificador->capacidade_tuplas * sizeof *classificador->tuplas);
    classificador->trie_origem = calloc(1, sizeof *classificador->trie_origem);
    classificador->trie_destino = calloc(1, sizeof *classificador->trie_destino);

    if (classificador->tuplas == NULL || classificador->trie_origem == NULL || classificador->trie_destino == NULL) {
        tss_liberar(classificador);
        return false;
    }
    return true;
}

void tss_liberar(Classificador *classificador)
{
    for (size_t i = 0; i < classificador->num_tuplas; i++) {
        tabela_liberar(&classificador->tuplas[i].tabela);
    }

    free(classificador->tuplas);
    trie_liberar(classificador->trie_origem);
    trie_liberar(classificador->trie_destino);

    classificador->tuplas = NULL;
    classificador->trie_origem = NULL;
    classificador->trie_destino = NULL;
    classificador->num_tuplas = 0;
    classificador->capacidade_tuplas = 0;
    classificador->num_regras = 0;
}

// Apaga os nós vazios que trie_criar_caminho deixou, sem descontar regra nenhuma

static void desfazer_caminhos(Classificador *classificador, const Regra *regra)
{
    trie_remover(classificador->trie_origem, regra->origem, 0, false);
    trie_remover(classificador->trie_destino, regra->destino, 0, false);
}

bool tss_inserir(Classificador *classificador, const Regra *regra)
{
    /* Os caminhos nas tries são criados antes de tudo. Se faltar memória depois,
       desfazer_caminhos apaga os nós que ficaram vazios. */
    NoTrie *no_origem = trie_criar_caminho(classificador->trie_origem, regra->origem);
    NoTrie *no_destino = trie_criar_caminho(classificador->trie_destino, regra->destino);

    if (no_origem == NULL || no_destino == NULL) {
        desfazer_caminhos(classificador, regra);
        return false;
    }

    Tupla *tupla = encontrar_tupla(classificador, regra->origem.tamanho, regra->destino.tamanho);
    if (tupla == NULL) {
        tupla = criar_tupla(classificador, regra->origem.tamanho, regra->destino.tamanho);
        if (tupla == NULL) {
            desfazer_caminhos(classificador, regra);
            return false;
        }
    }

    if (!tabela_inserir(&tupla->tabela, regra)) {
        if (tupla->tabela.num_regras == 0)
            remover_tupla(classificador, tupla);
        desfazer_caminhos(classificador, regra);
        return false;
    }

    no_origem->num_regras++;
    no_destino->num_regras++;
    classificador->num_regras++;

    if (regra->prioridade < tupla->melhor_prioridade) {
        tupla->melhor_prioridade = regra->prioridade;
        ordenar_tuplas(classificador);
    }
    return true;
}

bool tss_remover(Classificador *classificador, const Regra *regra)
{
    Tupla *tupla = encontrar_tupla(classificador, regra->origem.tamanho, regra->destino.tamanho);
    if (tupla == NULL) return false;

    if (!tabela_remover(&tupla->tabela, regra->origem.endereco, regra->destino.endereco, regra->id, NULL))
        return false;

    // Desconta a regra nas duas tries e apaga os nós que ficarem vazios (a raiz fica)

    trie_remover(classificador->trie_origem, regra->origem, 0, true);
    trie_remover(classificador->trie_destino, regra->destino, 0, true);
    classificador->num_regras--;

    if (tupla->tabela.num_regras == 0) {
        remover_tupla(classificador, tupla);
    } else if (regra->prioridade == tupla->melhor_prioridade) {
        recalcular_melhor_prioridade(tupla);
        ordenar_tuplas(classificador);
    }
    return true;
}

static bool contem_tamanho(uint64_t tamanhos, int tamanho)
{
    return (tamanhos >> tamanho) & 1;
}

static const Regra *classificar(const Classificador *classificador, const Pacote *pacote,
                                uint64_t tamanhos_origem, uint64_t tamanhos_destino,
                                bool parar_cedo, size_t *consultas)
{
    const Regra *melhor = NULL;

    for (size_t i = 0; i < classificador->num_tuplas; i++) {
        const Tupla *tupla = &classificador->tuplas[i];

        /* As tuplas estão em ordem de melhor_prioridade, então nenhuma das próximas vence.
           É > e não >=: no empate de prioridade, uma regra de id menor ainda pode vencer. */

        if (parar_cedo && melhor != NULL && tupla->melhor_prioridade > melhor->prioridade)
            break;

        if (!contem_tamanho(tamanhos_origem, tupla->tamanho_origem) ||
            !contem_tamanho(tamanhos_destino, tupla->tamanho_destino)) {
            continue;
        }

        uint32_t origem = pacote->origem & mascara_do_prefixo(tupla->tamanho_origem);
        uint32_t destino = pacote->destino & mascara_do_prefixo(tupla->tamanho_destino);
        const Regra *candidata = tabela_buscar(&tupla->tabela, origem, destino, NULL);

        if (consultas != NULL)
            (*consultas)++;

        if (candidata != NULL && (melhor == NULL || regra_vence(candidata, melhor)))
            melhor = candidata;
    }
    return melhor;
}

const Regra *tss_classificar(const Classificador *classificador, const Pacote *pacote, size_t *consultas)
{
    return classificar(classificador, pacote, TODOS_OS_TAMANHOS, TODOS_OS_TAMANHOS, true, consultas);
}

// O algoritmo do artigo, sem as otimizações: consulta todas as tuplas, sem parar cedo

const Regra *tss_classificar_basico(const Classificador *classificador, const Pacote *pacote, size_t *consultas)
{
    return classificar(classificador, pacote, TODOS_OS_TAMANHOS, TODOS_OS_TAMANHOS, false, consultas);
}

const Regra *tss_classificar_com_poda(const Classificador *classificador, const Pacote *pacote, size_t *consultas)
{
    uint64_t tamanhos_origem = trie_tamanhos_que_casam(classificador->trie_origem, pacote->origem);
    uint64_t tamanhos_destino = trie_tamanhos_que_casam(classificador->trie_destino, pacote->destino);

    return classificar(classificador, pacote, tamanhos_origem, tamanhos_destino, true, consultas);
}

//Invariantes

typedef struct {
    const Tupla *tupla;
    int menor_prioridade;
    bool tamanhos_certos;
} ConferenciaTupla;

static void conferir_regra(const Regra *regra, void *contexto)
{
    ConferenciaTupla *conferencia = contexto;

    if (regra->origem.tamanho != conferencia->tupla->tamanho_origem ||
        regra->destino.tamanho != conferencia->tupla->tamanho_destino) {
        conferencia->tamanhos_certos = false;
    }

    if (regra->prioridade < conferencia->menor_prioridade)
        conferencia->menor_prioridade = regra->prioridade;
}

bool tss_verificar(const Classificador *classificador)
{
    size_t regras = 0;

    for (size_t i = 0; i < classificador->num_tuplas; i++) {
        const Tupla *tupla = &classificador->tuplas[i];

        if (!tabela_verificar(&tupla->tabela)) return false;

        if (tupla->tabela.num_regras == 0) return false;

        if (i > 0 && classificador->tuplas[i - 1].melhor_prioridade > tupla->melhor_prioridade)
            return false;

        for (size_t j = 0; j < i; j++) {
            if (classificador->tuplas[j].tamanho_origem == tupla->tamanho_origem &&
                classificador->tuplas[j].tamanho_destino == tupla->tamanho_destino) {
                return false;
            }
        }

        ConferenciaTupla conferencia = { tupla, INT_MAX, true };
        tabela_percorrer(&tupla->tabela, conferir_regra, &conferencia);

        if (!conferencia.tamanhos_certos || conferencia.menor_prioridade != tupla->melhor_prioridade)
            return false;

        regras += tupla->tabela.num_regras;
    }

    return regras == classificador->num_regras &&
           trie_contar_regras(classificador->trie_origem) == classificador->num_regras &&
           trie_contar_regras(classificador->trie_destino) == classificador->num_regras &&
           trie_sem_nos_vazios(classificador->trie_origem, true) &&
           trie_sem_nos_vazios(classificador->trie_destino, true);
}