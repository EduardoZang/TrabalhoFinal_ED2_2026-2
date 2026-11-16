#include "rule.h"

#include <stdio.h>

uint32_t mascara_do_prefixo(int tamanho)
{
    /* Em C, deslocar 32 bits de uma vez é indefinido, então o /0 é tratado à parte. */
    if (tamanho == 0) {
        return 0;
    }
    return 0xFFFFFFFFu << (32 - tamanho);
}

Prefixo criar_prefixo(uint32_t endereco, int tamanho)
{
    Prefixo prefixo;
    prefixo.endereco = endereco & mascara_do_prefixo(tamanho);
    prefixo.tamanho = tamanho;
    return prefixo;
}

bool prefixo_contem(Prefixo prefixo, uint32_t endereco)
{
    uint32_t mascara = mascara_do_prefixo(prefixo.tamanho);
    return (endereco & mascara) == prefixo.endereco;
}

bool regra_casa_com_pacote(const Regra *regra, const Pacote *pacote)
{
    bool origem_casa = prefixo_contem(regra->origem, pacote->origem);
    bool destino_casa = prefixo_contem(regra->destino, pacote->destino);
    return origem_casa && destino_casa;
}

bool regra_vence(const Regra *candidata, const Regra *atual)
{
    if (candidata->prioridade != atual->prioridade) {
        return candidata->prioridade < atual->prioridade;
    }
    /* Empate: vence o menor id, para o resultado não depender da ordem de inserção. */
    return candidata->id < atual->id;
}

static bool octeto_valido(unsigned int octeto)
{
    return octeto <= 255;
}

static uint32_t juntar_octetos(unsigned int a, unsigned int b, unsigned int c, unsigned int d)
{
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d;
}

bool ler_endereco(const char *texto, uint32_t *endereco)
{
    unsigned int a, b, c, d;
    char sobra;

    /* Se sobrar qualquer caractere depois do endereço, o texto é inválido. */
    int lidos = sscanf(texto, "%u.%u.%u.%u%c", &a, &b, &c, &d, &sobra);
    if (lidos != 4) {
        return false;
    }
    if (!octeto_valido(a) || !octeto_valido(b) || !octeto_valido(c) || !octeto_valido(d)) {
        return false;
    }

    *endereco = juntar_octetos(a, b, c, d);
    return true;
}

bool ler_prefixo(const char *texto, Prefixo *prefixo)
{
    unsigned int a, b, c, d;
    int tamanho;
    char sobra;

    int lidos = sscanf(texto, "%u.%u.%u.%u/%d%c", &a, &b, &c, &d, &tamanho, &sobra);
    if (lidos != 5) {
        return false;
    }
    if (!octeto_valido(a) || !octeto_valido(b) || !octeto_valido(c) || !octeto_valido(d)) {
        return false;
    }
    if (tamanho < 0 || tamanho > 32) {
        return false;
    }

    *prefixo = criar_prefixo(juntar_octetos(a, b, c, d), tamanho);
    return true;
}

void escrever_endereco(uint32_t endereco, char *texto, size_t tamanho_texto)
{
    unsigned int a = (endereco >> 24) & 0xFF;
    unsigned int b = (endereco >> 16) & 0xFF;
    unsigned int c = (endereco >> 8) & 0xFF;
    unsigned int d = endereco & 0xFF;
    snprintf(texto, tamanho_texto, "%u.%u.%u.%u", a, b, c, d);
}

void escrever_prefixo(Prefixo prefixo, char *texto, size_t tamanho_texto)
{
    char endereco[16];
    escrever_endereco(prefixo.endereco, endereco, sizeof endereco);
    snprintf(texto, tamanho_texto, "%s/%d", endereco, prefixo.tamanho);
}

void imprimir_regra(const Regra *regra)
{
    char origem[TAMANHO_TEXTO_PREFIXO];
    char destino[TAMANHO_TEXTO_PREFIXO];
    escrever_prefixo(regra->origem, origem, sizeof origem);
    escrever_prefixo(regra->destino, destino, sizeof destino);
    printf("R%d (prioridade %d): %s -> %s\n", regra->id, regra->prioridade, origem, destino);
}
