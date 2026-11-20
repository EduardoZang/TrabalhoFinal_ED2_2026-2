set -euo pipefail
cd "$(dirname "$0")/.."

mkdir -p results
make -s tss_bench

{
  echo "data: $(date -Iseconds)"
  echo "sistema: $(uname -srm)"
  echo "cpu: $(grep -m1 'model name' /proc/cpuinfo 2>/dev/null | cut -d: -f2- | sed 's/^ //' || echo desconhecida)"
  echo "compilador: $(${CC:-gcc} --version | head -1)"
  echo "flags: -std=c11 -O2"
  echo "argumentos: ${*:-padrão (--tamanhos 1000,10000,100000 --repeticoes 5 --pacotes 20000 --semente 42)}"
} > results/ambiente.txt

./tss_bench --saida results/resultados.csv "$@"
python3 scripts/analisar.py results/resultados.csv results