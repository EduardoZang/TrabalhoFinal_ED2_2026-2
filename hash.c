#include "hash.h"
#include <stdlib.h>

/* Embaralha os 64 bits da chave. Sem isso, endereços parecidos, como 10.0.0.0 e 10.0.1.0, cairiam todos nos mesmos baldes. */
static uint64_t misturar_bits(uint64_t x)
{
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

static size_t indice_do_balde(size_t capacidade, uint32_t origem, uint32_t destino)
{
    uint64_t chave = ((uint64_t)origem << 32) | destino;
    /* capacidade é potência de 2, então o & faz o papel do % */
    return (size_t)(misturar_bits(chave) & (uint64_t)(capacidade - 1));
}

bool tabela_iniciar(TabelaHash *tabela)
{
    tabela->capacidade = CAPACIDADE_INICIAL;
    tabela->num_chaves = 0;
    tabela->num_regras = 0;
    tabela->baldes = calloc(tabela->capacidade, sizeof *tabela->baldes);
    return tabela->baldes != NULL;
}

static void liberar_regras(NoRegra *no)
{
    while (no != NULL) {
        NoRegra *proximo = no->proximo;
        free(no);
        no = proximo;
    }
}

void tabela_liberar(TabelaHash *tabela)
{
    if (tabela->baldes == NULL) return;
    
    for (size_t i = 0; i < tabela->capacidade; i++) {
        NoChave *no = tabela->baldes[i];
        while (no != NULL) {
            NoChave *proximo = no->proximo;
            liberar_regras(no->regras);
            free(no);
            no = proximo;
        }
    }

    free(tabela->baldes);
    tabela->baldes = NULL;
    tabela->capacidade = 0;
    tabela->num_chaves = 0;
    tabela->num_regras = 0;
}

/* Dobra a capacidade e redistribui os nós existentes (sem alocar nós novos). */
static bool crescer(TabelaHash *tabela)
{
    size_t nova_capacidade = tabela->capacidade * 2;
    NoChave **novos_baldes = calloc(nova_capacidade, sizeof *novos_baldes);

    if (novos_baldes == NULL) return false;
    
    for (size_t i = 0; i < tabela->capacidade; i++) {
        NoChave *no = tabela->baldes[i];

        while (no != NULL) {
            NoChave *proximo = no->proximo;
            size_t j = indice_do_balde(nova_capacidade, no->origem, no->destino);
            no->proximo = novos_baldes[j];
            novos_baldes[j] = no;
            no = proximo;
        }
    }

    free(tabela->baldes);
    tabela->baldes = novos_baldes;
    tabela->capacidade = nova_capacidade;
    return true;
}

static NoChave *encontrar_chave(const TabelaHash *tabela, uint32_t origem, uint32_t destino, size_t *passos)
{
    size_t visitados = 0;
    NoChave *no = tabela->baldes[indice_do_balde(tabela->capacidade, origem, destino)];

    while (no != NULL) {
        visitados++;

        if (no->origem == origem && no->destino == destino)
            break;

        no = no->proximo;
    }

    if (passos != NULL) 
        *passos += visitados;

    return no;
}

bool tabela_inserir(TabelaHash *tabela, const Regra *regra)
{
    uint32_t origem = regra->origem.endereco;
    uint32_t destino = regra->destino.endereco;

    NoRegra *novo = malloc(sizeof *novo);

    if (novo == NULL) return false;
    
    novo->regra = *regra;

    NoChave *chave = encontrar_chave(tabela, origem, destino, NULL);
    if (chave == NULL) {
        chave = malloc(sizeof *chave);
        if (chave == NULL) {
            free(novo);
            return false;
        }

        if ((double)(tabela->num_chaves + 1) > CARGA_MAXIMA * (double)tabela->capacidade) {
            /* Se não conseguir crescer, a tabela continua correta, só fica mais lenta. */
            (void)crescer(tabela);
        }

        chave->origem = origem;
        chave->destino = destino;
        chave->regras = NULL;
        size_t i = indice_do_balde(tabela->capacidade, origem, destino);
        chave->proximo = tabela->baldes[i];
        tabela->baldes[i] = chave;
        tabela->num_chaves++;
    }

    /* Inserção ordenada: anda até achar a primeira regra que a nova vence. */
    NoRegra **posicao = &chave->regras;

    while (*posicao != NULL && !regra_vence(regra, &(*posicao)->regra)) {
        posicao = &(*posicao)->proximo;
    }

    novo->proximo = *posicao;
    *posicao = novo;
    tabela->num_regras++;
    return true;
}

bool tabela_remover(TabelaHash *tabela, uint32_t origem, uint32_t destino, int id, Regra *removida)
{
    NoChave **posicao_chave = &tabela->baldes[indice_do_balde(tabela->capacidade, origem, destino)];

    while (*posicao_chave != NULL &&
           !((*posicao_chave)->origem == origem && (*posicao_chave)->destino == destino)) {
        posicao_chave = &(*posicao_chave)->proximo;
    }

    if (*posicao_chave == NULL) return false;

    NoChave *chave = *posicao_chave;
    NoRegra **posicao_regra = &chave->regras;

    while (*posicao_regra != NULL && (*posicao_regra)->regra.id != id) {
        posicao_regra = &(*posicao_regra)->proximo;
    }

    if (*posicao_regra == NULL) return false;

    NoRegra *alvo = *posicao_regra;
    if (removida != NULL)
        *removida = alvo->regra;

    *posicao_regra = alvo->proximo;
    free(alvo);
    tabela->num_regras--;

    /* A chave ficou sem regras: tira o nó dela do balde. */
    if (chave->regras == NULL) {
        *posicao_chave = chave->proximo;
        free(chave);
        tabela->num_chaves--;
    }
    return true;
}

const Regra *tabela_buscar(const TabelaHash *tabela, uint32_t origem, uint32_t destino, size_t *passos)
{
    const NoChave *chave = encontrar_chave(tabela, origem, destino, passos);
    
    if (chave == NULL) return NULL;

    return &chave->regras->regra;
}

void tabela_percorrer(const TabelaHash *tabela, FuncaoVisita visitar, void *contexto)
{
    for (size_t i = 0; i < tabela->capacidade; i++) {
        for (const NoChave *chave = tabela->baldes[i]; chave != NULL; chave = chave->proximo) {
            for (const NoRegra *no = chave->regras; no != NULL; no = no->proximo) {
                visitar(&no->regra, contexto);
            }
        }
    }
}

bool tabela_verificar(const TabelaHash *tabela)
{
    if (tabela->baldes == NULL || tabela->capacidade == 0)
        return false;

    if ((tabela->capacidade & (tabela->capacidade - 1)) != 0)
        return false;

    size_t chaves = 0;
    size_t regras = 0;

    for (size_t i = 0; i < tabela->capacidade; i++) {
        for (const NoChave *chave = tabela->baldes[i]; chave != NULL; chave = chave->proximo) {
            chaves++;

            if (indice_do_balde(tabela->capacidade, chave->origem, chave->destino) != i)
                return false;
    
            if (chave->regras == NULL) return false;

            for (const NoRegra *no = chave->regras; no != NULL; no = no->proximo) {
                regras++;
                if (no->regra.origem.endereco != chave->origem ||
                    no->regra.destino.endereco != chave->destino) {
                    return false;
                }

                if (no->proximo != NULL && regra_vence(&no->proximo->regra, &no->regra))
                    return false;
            }
        }
    }
    return chaves == tabela->num_chaves && regras == tabela->num_regras;
}