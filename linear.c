#include "linear.h"
#include <stdlib.h>

bool linear_iniciar(ListaLinear *lista)
{
    lista->capacidade = CAPACIDADE_INICIAL_LISTA;
    lista->num_regras = 0;
    lista->regras = malloc(lista->capacidade * sizeof *lista->regras);
    return lista->regras != NULL;
}

void linear_liberar(ListaLinear *lista)
{
    free(lista->regras);
    lista->regras = NULL;
    lista->capacidade = 0;
    lista->num_regras = 0;
}

static bool crescer(ListaLinear *lista)
{
    size_t nova_capacidade = lista->capacidade * 2;
    Regra *novas_regras = realloc(lista->regras, nova_capacidade * sizeof *novas_regras);

    if (novas_regras == NULL) return false;

    lista->regras = novas_regras;
    lista->capacidade = nova_capacidade;
    return true;
}

bool linear_inserir(ListaLinear *lista, const Regra *regra)
{
    if (lista->num_regras == lista->capacidade && !crescer(lista))
        return false;

    lista->regras[lista->num_regras] = *regra;
    lista->num_regras++;
    return true;
}

static bool mesmo_prefixo(Prefixo a, Prefixo b)
{
    return a.endereco == b.endereco && a.tamanho == b.tamanho;
}

static bool mesma_regra(const Regra *a, const Regra *b)
{
    return a->id == b->id &&
           mesmo_prefixo(a->origem, b->origem) &&
           mesmo_prefixo(a->destino, b->destino);
}

bool linear_remover(ListaLinear *lista, const Regra *regra)
{
    for (size_t i = 0; i < lista->num_regras; i++) {
        if (mesma_regra(&lista->regras[i], regra)) {
            /* A ordem não importa (a busca olha todas), então a última regra ocupa o buraco. */
            lista->regras[i] = lista->regras[lista->num_regras - 1];
            lista->num_regras--;
            return true;
        }
    }
    return false;
}

const Regra *linear_classificar(const ListaLinear *lista, const Pacote *pacote, size_t *comparacoes)
{
    const Regra *melhor = NULL;

    for (size_t i = 0; i < lista->num_regras; i++) {
        const Regra *regra = &lista->regras[i];

        if (regra_casa_com_pacote(regra, pacote) && (melhor == NULL || regra_vence(regra, melhor)))
            melhor = regra;
    }

    if (comparacoes != NULL)
        *comparacoes += lista->num_regras;

    return melhor;
}
