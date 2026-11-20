// experimento de desempenho.

#define _POSIX_C_SOURCE 199309L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gen.h"
#include "linear.h"
#include "tss.h"

#define MAX_TAMANHOS 16
#define FRACAO_ACERTO 0.5

typedef enum { LINEAR, TSS_BASICO, TSS_PARANDO_CEDO, TSS_COM_PODA, NUM_METODOS } Metodo;

static const char *NOMES[NUM_METODOS] = { "linear", "tss_basico", "tss_parando_cedo", "tss_com_poda" };

static double agora_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

static const Regra *classificar(Metodo metodo, const ListaLinear *lista, const Classificador *c,
                                const Pacote *p, size_t *custo)
{
    switch (metodo) {
    case LINEAR:           return linear_classificar(lista, p, custo);
    case TSS_BASICO:       return tss_classificar_basico(c, p, custo);
    case TSS_PARANDO_CEDO: return tss_classificar(c, p, custo);
    default:               return tss_classificar_com_poda(c, p, custo);
    }
}

static bool ler_argumentos(int argc, char **argv, size_t *tamanhos, size_t *num_tamanhos,
                           int *repeticoes, size_t *num_pacotes, uint64_t *semente, const char **saida)
{
    for (int i = 1; i < argc; i++) {
        bool tem_valor = i + 1 < argc;

        if (strcmp(argv[i], "--tamanhos") == 0 && tem_valor) {
            *num_tamanhos = 0;
            for (char *t = strtok(argv[++i], ","); t != NULL && *num_tamanhos < MAX_TAMANHOS; t = strtok(NULL, ","))
                tamanhos[(*num_tamanhos)++] = strtoul(t, NULL, 10);
        } else if (strcmp(argv[i], "--repeticoes") == 0 && tem_valor) {
            *repeticoes = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--pacotes") == 0 && tem_valor) {
            *num_pacotes = strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--semente") == 0 && tem_valor) {
            *semente = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--saida") == 0 && tem_valor) {
            *saida = argv[++i];
        } else {
            fprintf(stderr, "argumento desconhecido: %s\n", argv[i]);
            return false;
        }
    }
    for (size_t i = 0; i < *num_tamanhos; i++) {
        if (tamanhos[i] == 0) return false;
    }
    return *repeticoes > 0 && *num_pacotes > 0 && *num_tamanhos > 0;
}

int main(int argc, char **argv)
{
    size_t tamanhos[MAX_TAMANHOS] = { 1000, 10000, 100000 };
    size_t num_tamanhos = 3;
    size_t num_pacotes = 20000;
    int repeticoes = 5;
    uint64_t semente_base = 42;
    const char *caminho_saida = "results/resultados.csv";

    if (!ler_argumentos(argc, argv, tamanhos, &num_tamanhos, &repeticoes, &num_pacotes,
                        &semente_base, &caminho_saida)) {
        fprintf(stderr, "parâmetros inválidos\n");
        return 2;
    }

    FILE *saida = fopen(caminho_saida, "w");
    if (saida == NULL) {
        perror(caminho_saida);
        return 1;
    }
    fprintf(saida, "distribuicao,num_regras,repeticao,semente,metodo,num_tuplas,"
                   "ns_por_pacote,consultas_por_pacote,comparacoes_por_pacote,taxa_acerto,montagem_ms\n");

    const Distribuicao distribuicoes[] = { DIST_POUCOS, DIST_UNIFORME };
    size_t divergencias = 0;

    for (size_t d = 0; d < 2; d++) {
        for (size_t t = 0; t < num_tamanhos; t++) {
            size_t n = tamanhos[t];

            for (int rep = 0; rep < repeticoes; rep++) {
                uint64_t semente = semente_base + 1000003ULL * d + 1009ULL * t + (uint64_t)rep;
                Gerador g;
                gerador_semear(&g, semente);

                Regra *regras = malloc(n * sizeof *regras);
                Pacote *pacotes = malloc(num_pacotes * sizeof *pacotes);
                int *esperado = malloc(num_pacotes * sizeof *esperado);
                int *obtido = malloc(num_pacotes * sizeof *obtido);
                if (regras == NULL || pacotes == NULL || esperado == NULL || obtido == NULL) {
                    fprintf(stderr, "sem memória\n");
                    return 1;
                }
                gerar_regras(regras, n, distribuicoes[d], &g);
                for (size_t k = 0; k < num_pacotes; k++)
                    pacotes[k] = gerar_pacote(regras, n, FRACAO_ACERTO, &g);

                ListaLinear lista;
                Classificador c;
                if (!linear_iniciar(&lista) || !tss_iniciar(&c)) {
                    fprintf(stderr, "sem memória\n");
                    return 1;
                }
                for (size_t k = 0; k < n; k++)
                    linear_inserir(&lista, &regras[k]);

                double inicio_montagem = agora_ns();
                for (size_t k = 0; k < n; k++)
                    tss_inserir(&c, &regras[k]);
                double montagem_ms = (agora_ns() - inicio_montagem) / 1e6;

                for (int m = 0; m < NUM_METODOS; m++) {
                    int *destino = m == LINEAR ? esperado : obtido;
                    size_t custo = 0;
                    size_t acertos = 0;

                    /* Operação medida. */
                    double inicio = agora_ns();
                    for (size_t k = 0; k < num_pacotes; k++) {
                        const Regra *r = classificar((Metodo)m, &lista, &c, &pacotes[k], &custo);
                        destino[k] = r == NULL ? -1 : r->id;
                    }
                    double ns_por_pacote = (agora_ns() - inicio) / (double)num_pacotes;

                    for (size_t k = 0; k < num_pacotes; k++) {
                        acertos += destino[k] >= 0;
                        if (m != LINEAR && obtido[k] != esperado[k])
                            divergencias++;
                    }

                    double custo_medio = (double)custo / (double)num_pacotes;
                    fprintf(saida, "%s,%zu,%d,%llu,%s,%zu,%.2f,%.3f,%.3f,%.4f,%.3f\n",
                            nome_distribuicao(distribuicoes[d]), n, rep, (unsigned long long)semente,
                            NOMES[m], c.num_tuplas, ns_por_pacote,
                            m == LINEAR ? 0.0 : custo_medio,
                            m == LINEAR ? custo_medio : 0.0,
                            (double)acertos / (double)num_pacotes,
                            m == LINEAR ? 0.0 : montagem_ms);
                }
                fflush(saida);
                fprintf(stderr, "  %-8s N=%-7zu repetição %d: %zu tuplas\n",
                        nome_distribuicao(distribuicoes[d]), n, rep, c.num_tuplas);

                tss_liberar(&c);
                linear_liberar(&lista);
                free(regras);
                free(pacotes);
                free(esperado);
                free(obtido);
            }
        }
    }
    fclose(saida);

    if (divergencias > 0) {
        fprintf(stderr, "ERRO: %zu resultados diferentes da busca linear\n", divergencias);
        return 1;
    }
    fprintf(stderr, "Todos os métodos concordam com a busca linear. CSV: %s\n", caminho_saida);
    return 0;
}