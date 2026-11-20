#!/usr/bin/env python3
"""Resume o CSV do tss_bench: mediana e intervalo interquartil (IQR)"""
import csv
import statistics
import sys
from collections import defaultdict
from pathlib import Path

METODOS = ["linear", "tss_basico", "tss_parando_cedo", "tss_com_poda"]
CORES = {"linear": "#7f7f7f", "tss_basico": "#1f77b4",
         "tss_parando_cedo": "#ff7f0e", "tss_com_poda": "#2ca02c"}


def quartis(valores):
    if len(valores) < 2:
        return valores[0], valores[0]
    q = statistics.quantiles(valores, n=4, method="inclusive")
    return q[0], q[2]


def main():
    caminho_csv = Path(sys.argv[1] if len(sys.argv) > 1 else "results/resultados.csv")
    pasta = Path(sys.argv[2] if len(sys.argv) > 2 else "results")

    grupos = defaultdict(list)
    with open(caminho_csv, newline="", encoding="utf-8") as f:
        for linha in csv.DictReader(f):
            grupos[(linha["distribuicao"], int(linha["num_regras"]), linha["metodo"])].append(linha)

    tabela = ["| distribuição | N | método | tuplas | ns/pacote: mediana [Q1–Q3] "
              "| consultas/pacote | comparações/pacote | repetições |",
              "|---|---|---|---|---|---|---|---|"]
    resumo = {}
    for chave in sorted(grupos, key=lambda k: (k[0], k[1], METODOS.index(k[2]))):
        dist, n, metodo = chave
        linhas = grupos[chave]
        ns = [float(l["ns_por_pacote"]) for l in linhas]
        tuplas = statistics.median(int(l["num_tuplas"]) for l in linhas)
        consultas = statistics.median(float(l["consultas_por_pacote"]) for l in linhas)
        comparacoes = statistics.median(float(l["comparacoes_por_pacote"]) for l in linhas)
        mediana = statistics.median(ns)
        q1, q3 = quartis(ns)
        resumo[chave] = (mediana, q1, q3, consultas)
        tabela.append(f"| {dist} | {n} | {metodo} | {tuplas:.0f} | {mediana:.1f} [{q1:.1f}–{q3:.1f}] "
                      f"| {consultas:.2f} | {comparacoes:.1f} | {len(linhas)} |")

    (pasta / "resumo.md").write_text("\n".join(tabela) + "\n", encoding="utf-8")
    print("\n".join(tabela))

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("\n(matplotlib não instalado: gráficos não gerados)")
        return

    distribuicoes = sorted({k[0] for k in resumo})
    graficos = [
        ("Tempo por pacote", 0, "ns por pacote (mediana, barras = IQR)", METODOS, "grafico_tempo.png"),
        ("Consultas a hash por pacote", 3, "consultas por pacote (mediana)", METODOS[1:], "grafico_consultas.png"),
    ]
    for titulo, indice, rotulo_y, metodos, arquivo in graficos:
        fig, eixos = plt.subplots(1, len(distribuicoes), figsize=(5.5 * len(distribuicoes), 4.2), squeeze=False)
        for eixo, dist in zip(eixos[0], distribuicoes):
            for metodo in metodos:
                pontos = sorted((n, v) for (d, n, m), v in resumo.items() if d == dist and m == metodo)
                if not pontos:
                    continue
                xs = [p[0] for p in pontos]
                ys = [p[1][indice] for p in pontos]
                if indice == 0:
                    erro = [[p[1][0] - p[1][1] for p in pontos], [p[1][2] - p[1][0] for p in pontos]]
                    eixo.errorbar(xs, ys, yerr=erro, marker="o", capsize=3, label=metodo, color=CORES[metodo])
                else:
                    eixo.plot(xs, ys, marker="o", label=metodo, color=CORES[metodo])
            eixo.set_xscale("log")
            eixo.set_yscale("log")
            eixo.set_title(f"{titulo}: prefixos '{dist}'")
            eixo.set_xlabel("número de regras (N)")
            eixo.set_ylabel(rotulo_y)
            eixo.grid(True, which="both", alpha=0.3)
            eixo.legend(fontsize=8)
        fig.tight_layout()
        fig.savefig(pasta / arquivo, dpi=150)
        print(f"gráfico salvo em {pasta / arquivo}")


if __name__ == "__main__":
    main()