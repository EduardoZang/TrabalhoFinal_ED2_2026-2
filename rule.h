/* rule.h: regras, pacotes, máscara de prefixo e leitura de CIDR. */

#ifndef RULE_H
#define RULE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Espaço para escrever "255.255.255.255/32" e o '\0' final. */
#define TAMANHO_TEXTO_PREFIXO 19

/* Um prefixo como 10.1.0.0/16. Os bits fora do prefixo ficam sempre zerados. */
typedef struct {
    uint32_t endereco;
    int tamanho;  /* de 0 a 32; 0 casa com qualquer endereço */
} Prefixo;

/* Quanto menor a prioridade, mais importante a regra. */
typedef struct {
    int id;
    int prioridade;
    Prefixo origem;
    Prefixo destino;
} Regra;

typedef struct {
    uint32_t origem;
    uint32_t destino;
} Pacote;

uint32_t mascara_do_prefixo(int tamanho);
Prefixo criar_prefixo(uint32_t endereco, int tamanho);

bool prefixo_contem(Prefixo prefixo, uint32_t endereco);
bool regra_casa_com_pacote(const Regra *regra, const Pacote *pacote);
bool regra_vence(const Regra *candidata, const Regra *atual);

bool ler_endereco(const char *texto, uint32_t *endereco);
bool ler_prefixo(const char *texto, Prefixo *prefixo);

void escrever_endereco(uint32_t endereco, char *texto, size_t tamanho_texto);
void escrever_prefixo(Prefixo prefixo, char *texto, size_t tamanho_texto);
void imprimir_regra(const Regra *regra);

#endif
