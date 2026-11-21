/* testes de correção do classificador.

    1. Exemplo dos slides (5 regras, 4 tuplas, consultas 4/2/1).
    2. Casos-limite: vazio, /0, /32, regras repetidas, empates, remoções, entradas inválidas,
       redimensionamento da hash.
    3. Extensão: remover regras apaga os nós da trie que ficam vazios.
    4. Teste diferencial: as três versões do TSS contra a busca linear, com inserções e
       remoções aleatórias, conferindo as invariantes no caminho.
 */

#include <stdio.h>
#include <stdlib.h>

#include "gen.h"
#include "linear.h"
#include "tss.h"

static int verificacoes = 0;
static int falhas = 0;

#define CONFERIR(condicao) do {                                                   \
    verificacoes++;                                                               \
    if (!(condicao)) {                                                            \
        falhas++;                                                                 \
        printf("  FALHOU (%s, linha %d): %s\n", __func__, __LINE__, #condicao);   \
    }                                                                             \
} while (0)

//Auxiliares

static Regra regra(int id, int prioridade, const char *origem, const char *destino)
{
    Regra r;
    r.id = id;
    r.prioridade = prioridade;
    if (!ler_prefixo(origem, &r.origem) || !ler_prefixo(destino, &r.destino)) {
        printf("regra de teste inválida: %s -> %s\n", origem, destino);
        exit(2);
    }
    return r;
}

static Pacote pacote(const char *origem, const char *destino)
{
    Pacote p;
    if (!ler_endereco(origem, &p.origem) || !ler_endereco(destino, &p.destino)) {
        printf("pacote de teste inválido: %s -> %s\n", origem, destino);
        exit(2);
    }
    return p;
}

static int id_ou_nada(const Regra *r)
{
    return r == NULL ? -1 : r->id;
}

static void esperar(const Classificador *c, Pacote p, int id_esperado)
{
    CONFERIR(id_ou_nada(tss_classificar_basico(c, &p, NULL)) == id_esperado);
    CONFERIR(id_ou_nada(tss_classificar(c, &p, NULL)) == id_esperado);
    CONFERIR(id_ou_nada(tss_classificar_com_poda(c, &p, NULL)) == id_esperado);
}

//Exemplo dos slides

static void teste_exemplo_dos_slides(void)
{
    Classificador c;
    CONFERIR(tss_iniciar(&c));

    Regra regras[] = {
        regra(0, 30, "10.0.0.0/8",  "0.0.0.0/0"),
        regra(1, 20, "10.1.0.0/16", "192.168.1.0/24"),
        regra(2, 25, "10.2.0.0/16", "192.168.1.0/24"),
        regra(3, 10, "10.1.2.0/24", "192.168.0.0/16"),
        regra(4, 40, "0.0.0.0/0",   "0.0.0.0/0"),
    };
    for (int i = 0; i < 5; i++)
        CONFERIR(tss_inserir(&c, &regras[i]));

    CONFERIR(c.num_regras == 5);
    CONFERIR(c.num_tuplas == 4);  /* (24,16) (16,24) (8,0) (0,0) */
    CONFERIR(tss_verificar(&c));

    esperar(&c, pacote("10.1.9.9",   "192.168.1.10"), 1);
    esperar(&c, pacote("10.1.2.3",   "192.168.1.10"), 3);
    esperar(&c, pacote("10.2.0.5",   "192.168.1.99"), 2);
    esperar(&c, pacote("10.2.0.5",   "8.8.8.8"),      0);
    esperar(&c, pacote("172.16.0.1", "192.168.1.1"),  4);

    //Número de consultas: básico 4, parando cedo 2, com poda 1
    Pacote p = pacote("10.1.9.9", "192.168.1.10");
    size_t basico = 0, cedo = 0, poda = 0;
    tss_classificar_basico(&c, &p, &basico);
    tss_classificar(&c, &p, &cedo);
    tss_classificar_com_poda(&c, &p, &poda);
    CONFERIR(basico == 4);
    CONFERIR(cedo == 2);
    CONFERIR(poda == 1);

    Pacote q = pacote("10.1.9.9", "8.8.8.8");
    poda = 0;
    CONFERIR(id_ou_nada(tss_classificar_com_poda(&c, &q, &poda)) == 0);
    CONFERIR(poda == 1);

    tss_liberar(&c);
    printf("[ok] exemplo dos slides (5 regras, 4 tuplas, consultas 4/2/1)\n");
}

//Casos-limite

static void teste_vazio(void)
{
    Classificador c;
    CONFERIR(tss_iniciar(&c));
    CONFERIR(tss_verificar(&c));

    size_t consultas = 0;
    Pacote p = pacote("1.2.3.4", "5.6.7.8");
    CONFERIR(tss_classificar_basico(&c, &p, &consultas) == NULL);
    CONFERIR(tss_classificar_com_poda(&c, &p, &consultas) == NULL);
    CONFERIR(consultas == 0);

    Regra r = regra(0, 1, "1.0.0.0/8", "0.0.0.0/0");
    CONFERIR(!tss_remover(&c, &r));

    tss_liberar(&c);
    tss_liberar(&c);  //liberar duas vezes não pode quebrar
    printf("[ok] classificador vazio\n");
}

static void teste_padrao_e_exato(void)
{
    Classificador c;
    CONFERIR(tss_iniciar(&c));
    Regra padrao = regra(0, 100, "0.0.0.0/0", "0.0.0.0/0");
    Regra host = regra(1, 1, "10.0.0.1/32", "10.0.0.2/32");
    CONFERIR(tss_inserir(&c, &padrao));
    CONFERIR(tss_inserir(&c, &host));

    esperar(&c, pacote("10.0.0.1", "10.0.0.2"), 1);
    esperar(&c, pacote("10.0.0.1", "10.0.0.3"), 0);  //um bit diferente: só a padrão
    esperar(&c, pacote("10.0.0.0", "10.0.0.2"), 0);
    esperar(&c, pacote("255.255.255.255", "0.0.0.0"), 0);
    CONFERIR(tss_verificar(&c));

    tss_liberar(&c);
    printf("[ok] regra /0 (padrão) e /32 (exata)\n");
}

static void teste_repetidas_e_empates(void)
{
    Classificador c;
    CONFERIR(tss_iniciar(&c));

    Regra a = regra(7, 50, "10.0.0.0/8", "0.0.0.0/0");
    Regra b = regra(3, 20, "10.0.0.0/8", "0.0.0.0/0");
    Regra d = regra(9, 20, "10.0.0.0/8", "0.0.0.0/0");
    CONFERIR(tss_inserir(&c, &a));
    CONFERIR(tss_inserir(&c, &b));
    CONFERIR(tss_inserir(&c, &d));
    CONFERIR(c.num_tuplas == 1 && c.num_regras == 3);

    Pacote p = pacote("10.9.9.9", "1.1.1.1");
    esperar(&c, p, 3);  // empate de prioridade: vence o menor id

    CONFERIR(tss_remover(&c, &b));
    CONFERIR(tss_verificar(&c));
    esperar(&c, p, 9);

    CONFERIR(tss_remover(&c, &d));
    CONFERIR(tss_verificar(&c));
    CONFERIR(c.tuplas[0].melhor_prioridade == 50);  // recalculada na remoção
    esperar(&c, p, 7);
    tss_liberar(&c);

    // Empate entre tuplas: parar cedo não pode pular a outra tupla, que tem id menor.
    CONFERIR(tss_iniciar(&c));
    Regra x = regra(9, 80, "10.0.0.0/8",  "0.0.0.0/0");
    Regra y = regra(3, 80, "10.1.0.0/16", "0.0.0.0/0");
    CONFERIR(tss_inserir(&c, &x));
    CONFERIR(tss_inserir(&c, &y));
    esperar(&c, pacote("10.1.2.3", "1.1.1.1"), 3);
    tss_liberar(&c);

    printf("[ok] regras repetidas e desempate por id (mesma tupla e entre tuplas)\n");
}

static void teste_remocoes(void)
{
    Classificador c;
    CONFERIR(tss_iniciar(&c));
    Regra a = regra(0, 1, "10.0.0.0/8", "0.0.0.0/0");
    Regra b = regra(1, 2, "20.0.0.0/8", "0.0.0.0/0");
    CONFERIR(tss_inserir(&c, &a));
    CONFERIR(tss_inserir(&c, &b));

    Regra id_errado = regra(99, 1, "10.0.0.0/8", "0.0.0.0/0");
    Regra outra_tupla = regra(0, 1, "10.0.0.0/9", "0.0.0.0/0");
    CONFERIR(!tss_remover(&c, &id_errado));
    CONFERIR(!tss_remover(&c, &outra_tupla));
    CONFERIR(c.num_regras == 2);

    CONFERIR(tss_remover(&c, &a));
    CONFERIR(!tss_remover(&c, &a));
    CONFERIR(tss_remover(&c, &b));
    CONFERIR(c.num_tuplas == 0 && c.num_regras == 0);  //tuplas vazias somem
    CONFERIR(tss_verificar(&c));
    esperar(&c, pacote("10.1.1.1", "1.1.1.1"), -1);

    tss_liberar(&c);
    printf("[ok] remoções (inexistente, dupla, esvaziando tuplas)\n");
}

static void teste_entradas(void)
{
    Prefixo p;
    uint32_t e;

    CONFERIR(ler_prefixo("10.0.0.0/8", &p) && p.endereco == 0x0A000000u && p.tamanho == 8);
    CONFERIR(ler_prefixo("10.1.2.3/8", &p) && p.endereco == 0x0A000000u);  /* normaliza */
    CONFERIR(ler_prefixo("0.0.0.0/0", &p) && p.tamanho == 0);
    CONFERIR(!ler_prefixo("10.0.0.0/33", &p));
    CONFERIR(!ler_prefixo("10.0.0.0/-1", &p));
    CONFERIR(!ler_prefixo("256.0.0.0/8", &p));
    CONFERIR(!ler_prefixo("10.0.0/8", &p));
    CONFERIR(!ler_prefixo("10.0.0.0/", &p));
    CONFERIR(!ler_prefixo("10.0.0.0/8x", &p));
    CONFERIR(!ler_prefixo("10.0.0.0", &p));

    CONFERIR(ler_endereco("192.168.1.10", &e) && e == 0xC0A8010Au);
    CONFERIR(!ler_endereco("192.168.1", &e));
    CONFERIR(!ler_endereco("192.168.1.300", &e));
    CONFERIR(!ler_endereco("192.168.1.10x", &e));

    CONFERIR(mascara_do_prefixo(0) == 0);
    CONFERIR(mascara_do_prefixo(32) == 0xFFFFFFFFu);
    CONFERIR(mascara_do_prefixo(24) == 0xFFFFFF00u);

    char texto[TAMANHO_TEXTO_PREFIXO];
    ler_prefixo("255.255.255.255/32", &p);
    escrever_prefixo(p, texto, sizeof texto);
    CONFERIR(texto[17] == '2' && texto[18] == '\0');

    printf("[ok] leitura de endereços e prefixos, máscaras\n");
}

static void teste_redimensionamento(void)
{
    const int n = 20000;
    Classificador c;
    CONFERIR(tss_iniciar(&c));

    for (int i = 0; i < n; i++) { 
        Regra r = { i, i, criar_prefixo((uint32_t)i * 7919u, 32), criar_prefixo(0, 0) };
        CONFERIR(tss_inserir(&c, &r));
    }
    CONFERIR(c.num_tuplas == 1);
    CONFERIR(c.tuplas[0].tabela.capacidade >= (size_t)(n / CARGA_MAXIMA));

    int achadas = 0;
    for (int i = 0; i < n; i++) {
        Pacote p = { (uint32_t)i * 7919u, 12345 };
        achadas += id_ou_nada(tss_classificar_com_poda(&c, &p, NULL)) == i;
    }
    CONFERIR(achadas == n);
    CONFERIR(tss_verificar(&c));

    tss_liberar(&c);
    printf("[ok] redimensionamento da hash (%d regras numa tupla)\n", n);
}

//Extensão: nós vazios da trie

static size_t contar_nos(const NoTrie *no)
{
    if (no == NULL) return 0;
    return 1 + contar_nos(no->filhos[0]) + contar_nos(no->filhos[1]);
}

static void teste_extensao_trie(void)
{
    Classificador c;
    CONFERIR(tss_iniciar(&c));
    CONFERIR(contar_nos(c.trie_origem) == 1 && contar_nos(c.trie_destino) == 1);

    // Duas regras que dividem o começo do caminho na trie de origem.
    Regra curta = regra(0, 1, "10.0.0.0/8",  "0.0.0.0/0");
    Regra longa = regra(1, 2, "10.1.0.0/16", "0.0.0.0/0");
    CONFERIR(tss_inserir(&c, &curta));
    CONFERIR(tss_inserir(&c, &longa));
    CONFERIR(contar_nos(c.trie_origem) == 17);  // raiz + 16 níveis
    CONFERIR(contar_nos(c.trie_destino) == 1);  // os dois destinos são /0: ficam na raiz

    // Remover a /16 apaga só o trecho dela; o caminho da /8 continua.
    CONFERIR(tss_remover(&c, &longa));
    CONFERIR(contar_nos(c.trie_origem) == 9);   // raiz + 8 níveis
    esperar(&c, pacote("10.1.2.3", "1.1.1.1"), 0);

    CONFERIR(tss_remover(&c, &curta));
    CONFERIR(contar_nos(c.trie_origem) == 1);
    CONFERIR(tss_verificar(&c));
    tss_liberar(&c);

    // Mil regras aleatórias: depois de remover todas, cada trie volta a ter só a raiz.
    const size_t n = 1000;
    Regra *regras = malloc(n * sizeof *regras);
    if (regras == NULL) exit(2);
    Gerador g;
    gerador_semear(&g, 2026);
    gerar_regras(regras, n, DIST_UNIFORME, &g);

    CONFERIR(tss_iniciar(&c));
    for (size_t i = 0; i < n; i++)
        CONFERIR(tss_inserir(&c, &regras[i]));
    CONFERIR(contar_nos(c.trie_origem) > 1000);
    for (size_t i = 0; i < n; i++)
        CONFERIR(tss_remover(&c, &regras[i]));
    CONFERIR(contar_nos(c.trie_origem) == 1 && contar_nos(c.trie_destino) == 1);
    CONFERIR(tss_verificar(&c));

    tss_liberar(&c);
    free(regras);
    printf("[ok] extensão: remover regras apaga os nós vazios da trie\n");
}

//Teste diferencial

static void teste_diferencial(Distribuicao distribuicao, uint64_t semente, size_t n, size_t pacotes)
{
    Gerador g;
    gerador_semear(&g, semente);

    Regra *regras = malloc(n * sizeof *regras);
    bool *dentro = calloc(n, sizeof *dentro);
    if (regras == NULL || dentro == NULL) exit(2);
    gerar_regras(regras, n, distribuicao, &g);

    Classificador c;
    ListaLinear lista;
    CONFERIR(tss_iniciar(&c));
    CONFERIR(linear_iniciar(&lista));

    size_t divergencias = 0;
    for (size_t passo = 0; passo < 4 * n; passo++) {
        size_t i = gerador_abaixo(&g, (uint32_t)n);

        if (dentro[i]) {
            CONFERIR(tss_remover(&c, &regras[i]));
            CONFERIR(linear_remover(&lista, &regras[i]));
        } else {
            CONFERIR(tss_inserir(&c, &regras[i]));
            CONFERIR(linear_inserir(&lista, &regras[i]));
        }
        dentro[i] = !dentro[i];

        if (passo % (n / 4 + 1) == 0) {
            CONFERIR(tss_verificar(&c));
            CONFERIR(c.num_regras == lista.num_regras);

            for (size_t k = 0; k < pacotes; k++) {
                Pacote p = gerar_pacote(regras, n, 0.7, &g);
                int esperado = id_ou_nada(linear_classificar(&lista, &p, NULL));

                if (id_ou_nada(tss_classificar_basico(&c, &p, NULL)) != esperado) divergencias++;
                if (id_ou_nada(tss_classificar(&c, &p, NULL)) != esperado) divergencias++;
                if (id_ou_nada(tss_classificar_com_poda(&c, &p, NULL)) != esperado) divergencias++;
            }
        }
    }
    CONFERIR(divergencias == 0);
    CONFERIR(tss_verificar(&c));

    tss_liberar(&c);
    linear_liberar(&lista);
    free(regras);
    free(dentro);
    printf("[ok] diferencial contra a busca linear (%s, semente %llu, %zu regras)\n",
           nome_distribuicao(distribuicao), (unsigned long long)semente, n);
}

int main(void)
{
    teste_exemplo_dos_slides();
    teste_vazio();
    teste_padrao_e_exato();
    teste_repetidas_e_empates();
    teste_remocoes();
    teste_extensao_trie();
    teste_entradas();
    teste_redimensionamento();

    for (uint64_t s = 1; s <= 5; s++) {
        teste_diferencial(DIST_POUCOS, s, 300, 300);
        teste_diferencial(DIST_UNIFORME, 100 + s, 300, 300);
    }
    teste_diferencial(DIST_UNIFORME, 999, 3000, 200);

    printf("\n%d verificações, %d falha(s)\n", verificacoes, falhas);
    return falhas == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}