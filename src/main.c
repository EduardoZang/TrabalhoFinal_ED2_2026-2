#include "gen.h"
#include "linear.h"
#include "tss.h"
#include <stdio.h>
#include <stdlib.h>

#define NUM_REGRAS_GERADAS 1000
#define NUM_PACOTES_GERADOS 1000
#define FRACAO_ACERTO 0.5
#define SEMENTE 42

static Regra criar_regra(int id, int prioridade, const char *texto_origem, const char *texto_destino)
{
    Regra regra;
    regra.id = id;
    regra.prioridade = prioridade;

    if (!ler_prefixo(texto_origem, &regra.origem) || !ler_prefixo(texto_destino, &regra.destino)) {
        fprintf(stderr, "prefixo inválido na regra R%d\n", id);
        exit(EXIT_FAILURE);
    }
    return regra;
}

static Pacote criar_pacote(const char *texto_origem, const char *texto_destino)
{
    Pacote pacote;

    if (!ler_endereco(texto_origem, &pacote.origem) || !ler_endereco(texto_destino, &pacote.destino)) {
        fprintf(stderr, "endereço inválido: %s -> %s\n", texto_origem, texto_destino);
        exit(EXIT_FAILURE);
    }
    return pacote;
}

static int id_ou_nada(const Regra *regra)
{
    return regra == NULL ? -1 : regra->id;
}

static void imprimir_tuplas(const Classificador *classificador)
{
    printf("Tuplas, em ordem de melhor prioridade:\n");

    for (size_t i = 0; i < classificador->num_tuplas; i++) {
        const Tupla *tupla = &classificador->tuplas[i];
        printf("  [%2d, %2d]  %zu regra(s), melhor prioridade %d\n",
               tupla->tamanho_origem, tupla->tamanho_destino,
               tupla->tabela.num_regras, tupla->melhor_prioridade);
    }
}

/* Consulta uma tupla por vez e mostra a chave usada em cada tabela. */
static void mostrar_busca(const Classificador *classificador, const Pacote *pacote)
{
    for (size_t i = 0; i < classificador->num_tuplas; i++) {
        const Tupla *tupla = &classificador->tuplas[i];
        uint32_t origem = pacote->origem & mascara_do_prefixo(tupla->tamanho_origem);
        uint32_t destino = pacote->destino & mascara_do_prefixo(tupla->tamanho_destino);
        const Regra *achada = tabela_buscar(&tupla->tabela, origem, destino, NULL);

        char texto_origem[16];
        char texto_destino[16];
        escrever_endereco(origem, texto_origem, sizeof texto_origem);
        escrever_endereco(destino, texto_destino, sizeof texto_destino);

        printf("    tupla [%2d, %2d]  chave %-15s %-15s  ",
               tupla->tamanho_origem, tupla->tamanho_destino, texto_origem, texto_destino);

        if (achada == NULL)
            printf("nada\n");
        else
            printf("achou R%d (prioridade %d)\n", achada->id, achada->prioridade);
    }
}

static bool demonstrar_exemplo(void)
{
    Regra regras[] = {
        criar_regra(0, 30, "10.0.0.0/8",  "0.0.0.0/0"),
        criar_regra(1, 20, "10.1.0.0/16", "192.168.1.0/24"),
        criar_regra(2, 25, "10.2.0.0/16", "192.168.1.0/24"),
        criar_regra(3, 10, "10.1.2.0/24", "192.168.0.0/16"),
        criar_regra(4, 40, "0.0.0.0/0",   "0.0.0.0/0"),
    };
    Pacote pacotes[] = {
        criar_pacote("10.1.9.9",   "192.168.1.10"),
        criar_pacote("10.1.2.3",   "192.168.1.10"),
        criar_pacote("10.2.0.5",   "8.8.8.8"),
        criar_pacote("172.16.0.1", "192.168.1.1"),
    };
    size_t num_regras = sizeof regras / sizeof regras[0];
    size_t num_pacotes = sizeof pacotes / sizeof pacotes[0];

    Classificador classificador;
    ListaLinear lista;
    if (!tss_iniciar(&classificador)) return false;
    if (!linear_iniciar(&lista)) {
        tss_liberar(&classificador);
        return false;
    }

    printf("=== Exemplo: %zu regras ===\n\n", num_regras);

    for (size_t i = 0; i < num_regras; i++) {
        imprimir_regra(&regras[i]);
        tss_inserir(&classificador, &regras[i]);
        linear_inserir(&lista, &regras[i]);
    }

    printf("\n");
    imprimir_tuplas(&classificador);

    bool tudo_certo = tss_verificar(&classificador);

    for (size_t i = 0; i < num_pacotes; i++) {
        const Pacote *pacote = &pacotes[i];
        char texto_origem[16];
        char texto_destino[16];
        escrever_endereco(pacote->origem, texto_origem, sizeof texto_origem);
        escrever_endereco(pacote->destino, texto_destino, sizeof texto_destino);

        printf("\nPacote %s -> %s\n", texto_origem, texto_destino);
        mostrar_busca(&classificador, pacote);

        size_t consultas_basico = 0;
        size_t consultas = 0;
        size_t consultas_com_poda = 0;
        size_t comparacoes = 0;
        const Regra *pelo_basico = tss_classificar_basico(&classificador, pacote, &consultas_basico);
        const Regra *pelo_tss = tss_classificar(&classificador, pacote, &consultas);
        const Regra *pela_poda = tss_classificar_com_poda(&classificador, pacote, &consultas_com_poda);
        const Regra *pela_linear = linear_classificar(&lista, pacote, &comparacoes);

        if (pelo_tss == NULL)
            printf("  vencedora: nenhuma regra\n");
        else
            printf("  vencedora: R%d\n", pelo_tss->id);

        printf("  TSS básico: %zu consulta(s) | parando cedo: %zu | com poda: %zu | linear: %zu comparação(ões)\n",
               consultas_basico, consultas, consultas_com_poda, comparacoes);

        if (id_ou_nada(pelo_basico) != id_ou_nada(pela_linear) || id_ou_nada(pelo_tss) != id_ou_nada(pela_linear) ||
            id_ou_nada(pela_poda) != id_ou_nada(pela_linear)) {
            printf("  ERRO: os métodos discordam\n");
            tudo_certo = false;
        }
    }

    tss_liberar(&classificador);
    linear_liberar(&lista);
    return tudo_certo;
}

/* Muitas regras geradas: confere que os três métodos sempre concordam e compara o custo médio. */
static bool conferir_com_regras_geradas(void)
{
    Regra *regras = malloc(NUM_REGRAS_GERADAS * sizeof *regras);
    if (regras == NULL) return false;

    Gerador gerador;
    gerador_semear(&gerador, SEMENTE);
    gerar_regras(regras, NUM_REGRAS_GERADAS, DIST_POUCOS, &gerador);

    Classificador classificador;
    ListaLinear lista;
    bool tudo_certo = tss_iniciar(&classificador);
    if (tudo_certo && !linear_iniciar(&lista)) {
        tss_liberar(&classificador);
        tudo_certo = false;
    }
    if (!tudo_certo) {
        free(regras);
        return false;
    }

    for (size_t i = 0; i < NUM_REGRAS_GERADAS; i++) {
        tudo_certo = tss_inserir(&classificador, &regras[i]) && linear_inserir(&lista, &regras[i]) && tudo_certo;
    }
    tudo_certo = tss_verificar(&classificador) && tudo_certo;

    size_t consultas = 0;
    size_t consultas_com_poda = 0;
    size_t comparacoes = 0;
    size_t divergencias = 0;

    for (size_t i = 0; i < NUM_PACOTES_GERADOS; i++) {
        Pacote pacote = gerar_pacote(regras, NUM_REGRAS_GERADAS, FRACAO_ACERTO, &gerador);
        int pelo_tss = id_ou_nada(tss_classificar(&classificador, &pacote, &consultas));
        int pela_poda = id_ou_nada(tss_classificar_com_poda(&classificador, &pacote, &consultas_com_poda));
        int pela_linear = id_ou_nada(linear_classificar(&lista, &pacote, &comparacoes));

        if (pelo_tss != pela_linear || pela_poda != pela_linear)
            divergencias++;
    }

    printf("\n=== %d regras geradas (distribuição %s), %d pacotes ===\n\n",
           NUM_REGRAS_GERADAS, nome_distribuicao(DIST_POUCOS), NUM_PACOTES_GERADOS);
    printf("  tuplas: %zu\n", classificador.num_tuplas);
    printf("  média por pacote: TSS %.1f consultas | com poda %.1f | linear %.1f comparações\n",
           (double)consultas / NUM_PACOTES_GERADOS,
           (double)consultas_com_poda / NUM_PACOTES_GERADOS,
           (double)comparacoes / NUM_PACOTES_GERADOS);
    printf("  divergências entre os métodos: %zu\n", divergencias);

    tss_liberar(&classificador);
    linear_liberar(&lista);
    free(regras);
    return tudo_certo && divergencias == 0;
}

int main(void)
{
    bool exemplo_certo = demonstrar_exemplo();
    bool geradas_certas = conferir_com_regras_geradas();

    if (!exemplo_certo || !geradas_certas) {
        printf("\nFALHOU\n");
        return EXIT_FAILURE;
    }

    printf("\nTudo certo.\n");
    return EXIT_SUCCESS;
}