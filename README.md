# Tuple Space Search em C
 
Trabalho final de **Estruturas de Dados II (GEX1210)**, UFFS, Campus Chapecó.
 
- **Alunos:** Eduardo José Zang e Carlos Artur Piccoli
- **Artigo:** V. Srinivasan, S. Suri, G. Varghese. *Packet Classification using Tuple Space Search*. ACM SIGCOMM, 1999.

## Correspondência com o artigo
 
| Artigo | Código |
|---|---|
| Tupla (tamanhos de prefixo) | `Tupla.tamanho_origem`, `Tupla.tamanho_destino` |
| Uma hash por tupla | `Tupla.tabela`, com chave = pacote mascarado |
| Busca básica | `tss_classificar_basico`: consulta todas as tuplas |
| Tuple Pruning | `tss_classificar_com_poda`: as tries dizem quais tamanhos casam em cada campo, e só são consultadas as tuplas (s,d) com os dois tamanhos presentes. Versão simplificada: filtra por tamanho em vez de cruzar listas de tuplas |
| Extensão nossa | `tss_classificar`: tuplas em ordem de prioridade; a busca para quando nenhuma restante pode vencer |
| Rectangle Search | Não implementado |
 
**Prioridade:** o menor número vence; no empate, vence o menor id (`regra_vence`).
 
## Invariantes (`tss_verificar`)
 
- Nenhuma tupla vazia nem repetida, e todas as regras de uma tupla têm os tamanhos dela.
- Tuplas em ordem crescente de `melhor_prioridade`, que é a menor prioridade entre as regras da tupla.
- O total de regras é o mesmo nas tuplas, em `num_regras` e em cada trie.
- Nenhum nó das tries fica sem regras e sem filhos, exceto a raiz.
## Complexidade
 
m = tuplas (≤ 1089), N = regras, W = 32 bits. Hipótese: consulta à hash O(1) esperado.
 
| Operação | Custo |
|---|---|
| Classificar (básico / parando cedo) | O(m) |
| Classificar com poda | O(W) + O(m') consultas, com m' ≤ m |
| Inserir / remover | O(W + m), mais O(m log m) quando a ordem das tuplas muda |
| Busca linear | Θ(N) |
 
## Demonstração
 
`make tss_demo && ./tss_demo` roda o exemplo dos slides (5 regras, 4 tuplas), mostrando cada consulta, e confere 1000 pacotes contra a busca linear. Para o pacote `10.1.9.9 → 192.168.1.10`, a busca básica faz 4 consultas, a parando cedo faz 2 e a com poda faz 1.
 
## Extensão: liberar os nós vazios da trie
 
`tss_remover` usa `trie_remover`, que apaga os nós que ficam sem regras e sem filhos (a raiz nunca é apagada). O custo continua O(W) por remoção. Se uma inserção falha por falta de memória, os caminhos criados nas tries também são desfeitos.
 
Resultado: depois de inserir e remover 10 mil regras, as tries ficam só com as 2 raízes. Sem a extensão, sobravam 133.821 nós.
 
## Como usar
 
**O que precisa ter instalado:** `gcc` e `make`, em Linux ou WSL no Windows. Para rodar o experimento também precisa de `python3`. O `matplotlib`, usado para os gráficos, e o `valgrind` são opcionais.
 
No Ubuntu/WSL dá para instalar tudo com:
 
```bash
sudo apt install -y build-essential python3 python3-matplotlib valgrind
```
 
| Comando | O que faz |
|---|---|
| `make` | Compila o programa de demonstração, os testes e o experimento |
| `make test` | Roda os testes e a demonstração |
| `make asan` / `make valgrind` | Roda os testes procurando erros de memória |
| `make bench` | Roda o experimento (leva 1 a 2 minutos) e salva os resultados em `results/` |
 
**Onde está cada coisa:**
 
- `include/` e `src/`: o código principal
- `src/main.c`: a demonstração
- `tests/`: os testes
- `bench/` e `scripts/`: o experimento
- `results/`: os resultados que obtivemos
## Tabela hash
 
Cada tupla tem a sua própria tabela hash. Cada posição da tabela guarda uma lista encadeada. Quando a tabela fica 75% cheia, ela dobra de tamanho para continuar rápida.
 
Se várias regras têm exatamente os mesmos prefixos, elas ficam juntas numa lista ordenada da mais importante para a menos importante. Assim, a busca só precisa olhar a primeira.
 
A função `tabela_verificar` confere se a tabela está organizada como deveria: cada regra no lugar certo, as listas em ordem e os contadores certos.
 
## Testes
 
Os testes ficam em `tests/test_tss.c` e são executados com `make test`. Ao todo são 70.527 verificações, divididas em quatro grupos:
 
- **Exemplo dos slides:** confere se cada pacote cai na regra certa e quantas tabelas cada versão consulta.
- **Casos extremos:** nenhuma regra cadastrada, regra que vale para qualquer endereço, regra para um único endereço, regras repetidas, empates de prioridade, remover uma regra que não existe e entradas inválidas.
- **Extensão da trie:** remover uma regra apaga só o trecho dela na árvore, e remover todas deixa cada trie só com a raiz.
- **Comparação com a busca linear:** a busca linear testa as regras uma por uma, então sabemos que ela está certa. Geramos milhares de regras e pacotes aleatórios e conferimos se as três versões do TSS sempre dão a mesma resposta que ela.
Para ter certeza de que os testes pegam erros de verdade, colocamos 7 erros de propósito no código, um de cada vez, e os testes acusaram todos. Desligar a extensão da trie também faz os testes falharem.
 
## Experimento
 
**Pergunta:** o TSS fica mais rápido que a busca linear? E quando ele fica mais lento?
 
**Como medimos:**
- Testamos com mil, 10 mil e 100 mil regras.
- Usamos dois tipos de regra:
  - **"poucos":** parecidas com regras reais, que geram até 25 tuplas;
  - **"uniforme":** bem variadas, que geram até 1089 tuplas, o pior caso para o TSS.
- Cada medição foi repetida 5 vezes, e usamos a mediana.
- Medimos só o tempo de classificar os pacotes, sem contar o tempo de gerar os dados.
**Computador:** processador Ryzen 5 5600G, WSL2, gcc 15.2.
 
Tempo para classificar um pacote (mediana, em µs; 1 µs = um milionésimo de segundo):
 
| Cenário | Linear | TSS básico | Parando cedo | Com poda |
|---|---|---|---|---|
| poucos, 100 mil regras | 348 µs | 2,5 µs | 1,9 µs | 1,9 µs |
| uniforme, mil regras | 3,6 µs | 8,4 µs | 6,3 µs | 1,4 µs |
| uniforme, 100 mil regras | 365 µs | 147 µs | 102 µs | 9,5 µs |
 
A tabela completa e os gráficos estão em `results/`.
 
**O que aprendemos:**
 
- Com regras parecidas com as reais, o TSS foi cerca de **140 vezes mais rápido** que a busca linear.
- Quando as regras geram muitas tuplas, o TSS básico pode ficar **mais lento** que a busca linear. Esse é o ponto fraco do método, e a poda resolve boa parte do problema.
- Quando há poucas tuplas, a poda quase não ajuda, porque descer nas árvores também leva tempo.
- O tempo do TSS cresce um pouco com mais regras, mesmo com o mesmo número de consultas. Isso acontece porque tabelas maiores não cabem na memória cache. Ou seja, o tempo medido não é a mesma coisa que a complexidade do algoritmo.

## Limitações
 
- Só usamos endereço de origem e de destino (IPv4). Faltam as portas e o protocolo.
- Não fizemos a *Rectangle Search* do artigo, e a nossa poda é uma versão mais simples que a do artigo.
- Para achar a tupla de uma regra, o código percorre a lista de tuplas. Daria para fazer isso mais rápido.
- A leitura de regras não aceita `*`: é preciso escrever `0.0.0.0/0`.
- As regras do experimento foram geradas pelo computador, não são de uma rede real.

## Contribuições
 
- **Carlos:** regras, busca linear, classificador (`tss`) e demonstração.
- **Eduardo Zang:** tabela hash, gerador, correções, testes, experimento, integração da extensão da trie e organização do repositório.
  
## Uso de IA
 
> Usamos o assistente Claude (Anthropic) para nos auxiliar em alguns trechos do trabalho.

- A IA nos ajudou a traduzir o artigo e a interpretar as instruções de como o código-fonte deve funcionar, com pequenos exemplos de código, além de nos auxiliar a planejar o roteiro de desenvolvimento.
- Também nos ajudou a revisar nossos commits e apontar erros, além de explicar conceitos do artigo (tupla, poda, trie).
- Fizemos nós mesmos, em dupla através de chamadas síncronas no Google Meet:
  - Decidimos a convenção de prioridade (menor número vence) e a estrutura do repositório;
  - Fizemos os commits com nossa revisão e explicação;
  - Rodamos os testes e o experimento na nossa máquina e conferimos a interpretação dos resultados.
 
## Referências
 
- Srinivasan, Suri, Varghese. *Packet Classification using Tuple Space Search*. SIGCOMM 1999.
- Csikor et al. *Tuple Space Explosion*. CoNEXT 2019.
- [Artigo original (PDF)](https://cseweb.ucsd.edu/~varghese/PAPERS/Sigcomm99.pdf)