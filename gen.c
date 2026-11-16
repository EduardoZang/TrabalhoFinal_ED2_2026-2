#include "gen.h"

void gerador_semear(Gerador *gerador, uint64_t semente)
{
    gerador->estado = semente;
}

/* splitmix64: soma uma constante ao estado e embaralha o resultado. */
uint64_t gerador_proximo(Gerador *gerador)
{
    uint64_t z = (gerador->estado += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

uint32_t gerador_abaixo(Gerador *gerador, uint32_t limite)
{
    return (uint32_t)(((gerador_proximo(gerador) >> 32) * (uint64_t)limite) >> 32);
}

const char *nome_distribuicao(Distribuicao distribuicao)
{
    return distribuicao == DIST_POUCOS ? "poucos" : "uniforme";
}

static int sortear_tamanho(Distribuicao distribuicao, Gerador *gerador)
{
    if (distribuicao == DIST_POUCOS) {
        static const int tamanhos[] = { 0, 8, 16, 24, 32 };
        static const uint32_t acumulado[] = { 2, 10, 35, 75, 100 };
        uint32_t sorteio = gerador_abaixo(gerador, 100);

        for (int i = 0; i < 5; i++) {
            if (sorteio < acumulado[i])
                return tamanhos[i];
        }
    }
    return (int)gerador_abaixo(gerador, 33);
}

void gerar_regras(Regra *regras, size_t quantidade, Distribuicao distribuicao, Gerador *gerador)
{
    for (size_t i = 0; i < quantidade; i++) {
        int tamanho_origem = sortear_tamanho(distribuicao, gerador);
        int tamanho_destino = sortear_tamanho(distribuicao, gerador);
        uint32_t origem = (uint32_t)gerador_proximo(gerador);
        uint32_t destino = (uint32_t)gerador_proximo(gerador);

        regras[i].id = (int)i;
        regras[i].origem = criar_prefixo(origem, tamanho_origem);
        regras[i].destino = criar_prefixo(destino, tamanho_destino);

        int especificidade = 64 - (tamanho_origem + tamanho_destino);
        regras[i].prioridade = (especificidade << 20) | (int)gerador_abaixo(gerador, 1u << 20);
    }
}

Pacote gerar_pacote(const Regra *regras, size_t quantidade, double fracao_acerto, Gerador *gerador)
{
    Pacote pacote;
    pacote.origem = (uint32_t)gerador_proximo(gerador);
    pacote.destino = (uint32_t)gerador_proximo(gerador);

    /* Número uniforme em [0, 1) a partir dos 53 bits altos. */
    double sorteio = (double)(gerador_proximo(gerador) >> 11) / 9007199254740992.0;

    if (quantidade > 0 && sorteio < fracao_acerto) {
        const Regra *regra = &regras[gerador_abaixo(gerador, (uint32_t)quantidade)];

        /* Mantém os bits do prefixo da regra e deixa o resto aleatório. */
        pacote.origem = regra->origem.endereco | (pacote.origem & ~mascara_do_prefixo(regra->origem.tamanho));
        pacote.destino = regra->destino.endereco | (pacote.destino & ~mascara_do_prefixo(regra->destino.tamanho));
    }
    return pacote;
}