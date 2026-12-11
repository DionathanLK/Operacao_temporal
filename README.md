# Operação Temporal: Central de Despacho da Rede Elétrica

Trabalho Final de **Algoritmos e Estruturas de Dados I (AED I)** — Universidade Federal de Pelotas (UFPel).

- **Linguagem:** C (padrão C11, compilando com `gcc -Wall -Wextra -pedantic`)
- **Responsáveis:** Dionathan Liermann Kringel; Davi Bertotto

---

## Organização do Projeto

| Arquivo | Responsabilidade |
| :--- | :--- |
| `OpTemporal.h` | Constantes, `enum`s, definições de entidades, nós reutilizáveis, estruturas de dados e protótipos públicos |
| `entidades.c` | Criação única de entidades/nós, regras auxiliares de urgência/equipe e funções de formatação/impressão |
| `avl.c` | **Módulo 1** — Árvore AVL para registro e consultas sobre instalações (UCs) |
| `chamados.c` | **Módulo 2** — Central de Chamados com 3 filas de prioridade |
| `equipes.c` | **Módulo 3** — 2 filas FIFO para equipes disponíveis e lista simplesmente encadeada para equipes em atendimento |
| `historico.c` | **Módulo 4** — Fila duplamente encadeada para histórico, paginação (5 por página) e consultas estratégicas |
| `central.c` | Orquestração integrada dos 4 módulos e aplicação das regras de negócio da Central de Despacho |
| `main.c` | Interface interativa em menu para o operador e carga validada de dados fictícios via arquivo |
| `gerador.c` | Gerador determinístico de arquivos de dados 100% fictícios para demonstração e testes de estresse |
| `Makefile` | Automação de compilação (`op_temporal` e `gerador`), geração de dados, execução, Valgrind e limpeza |

---

## Justificativa das Estruturas de Dados

### Módulo 1 — Registro de Instalações: Árvore AVL
Como a central roda em um computador antigo com poucos recursos e precisa lidar com milhões de unidades consumidoras (UCs), foi escolhida uma **Árvore AVL** indexada pela UC. A AVL mantém automaticamente o balanceamento da árvore, garantindo busca, inserção e remoção em $O(\log n)$ mesmo no pior caso. Em uma árvore binária de busca comum (ABB), cadastros em ordem crescente ou quase ordenada degradariam para $O(n)$, travando a operação durante a crise. Além disso, o percurso em-ordem permite listar instalações ordenadas pela UC de forma direta. A estrutura também mantém um contador `total_sem_energia` atualizado em $O(1)$ (`avl_definir_status`), permitindo contar instalações sem energia em $O(1)$ (inclusive no painel de resumo do menu principal), dar retorno imediato em $O(1)$ na listagem quando não há quedas e executar cadastro e remoção em passagem única na árvore.

### Módulo 2 — Central de Chamados: 3 Filas de Prioridade
O sistema possui exatamente **3 níveis fixos de urgência** (`1 - Risco à vida`, `2 - Serviço essencial` e `3 - Demais casos`). Por isso, implementar a fila de prioridade como um vetor de **3 filas FIFO independentes** oferece vantagens diretas:
- **Abertura em $O(\log n)$ e inserção na fila em $O(1)$**: a verificação de duplicidade consulta o `status` da instalação em $O(1)$ após a busca na AVL (sem varredura linear nas filas), e o chamado entra diretamente no final da fila correspondente à sua faixa de urgência.
- **Consulta e extração do mais urgente em $O(1)$**: basta verificar sequencialmente as filas `0`, `1` e `2` e retirar da primeira não vazia.
- **Desempate FIFO automático**: chamados da mesma urgência respeitam naturalmente a ordem de chegada sem exigir contador auxiliar nem rebalanceamento.
- **Listagem ordenada em $O(n)$**: basta percorrer as três filas em ordem de urgência.
- **Cancelamento, reclassificação e reaproveitamento de nó**: o nó `NoChamado` já possui ponteiros `ant` e `prox`, permitindo desvinculação direta tanto no cancelamento (com rejeição rápida em $O(\log n)$ via AVL para UCs inexistentes ou com energia) quanto na reclassificação entre filas (escalonamento para `Fio caído` ou mudança de tipo da instalação), além da transferência do mesmo nó para o histórico.

### Módulo 3 — Equipes e Despacho: 2 Filas FIFO + Lista Simplesmente Encadeada
- **2 Filas FIFO (`equipes_linha_viva` e `equipes_rede`)**: garantem a regra de justiça (*"a equipe que está disponível há mais tempo possui preferência"*) com enfileiramento e desenfileiramento em $O(1)$. Separar em duas filas evita varreduras desnecessárias para encontrar uma equipe compatível no momento do despacho.
- **Lista Simplesmente Encadeada (`equipes_atendendo`)**: mantém as equipes em campo. Como os atendimentos terminam em ordem arbitrária (não FIFO) e o número de equipes é pequeno, a lista permite inserção em $O(1)$ no despacho e busca/remoção por nome da equipe ou por UC atendida com consumo mínimo de memória.
- Tanto as filas quanto a lista usam o mesmo tipo de nó (`NoEquipe`), possibilitando alternar o estado da equipe apenas trocando ponteiros.

### Módulo 4 — Encerramento e Histórico: Fila Duplamente Encadeada
Todo chamado concluído ou cancelado é enfileirado ao final da **Fila Duplamente Encadeada** (`FilaHistorico`) em $O(1)$, preservando a ordem cronológica de encerramento. A escolha do duplo encadeamento (`ant` e `prox`) justifica-se diretamente pelo requisito de **navegação paginada de 5 em 5 chamados**: o operador pode avançar (`prox`) e voltar (`ant`) entre páginas em tempo constante por deslocamento, sem precisar percorrer a estrutura desde o início a cada volta de página. A estrutura também suporta as 4 consultas estratégicas (por equipe, por instalação, cancelados e por tipo).

---

## Gerenciamento de Memória e Reaproveitamento de Nós

Para cumprir integralmente as regras técnicas do enunciado:
- Cada `Instalacao`, `Chamado` e `Equipe` é alocada **uma única vez**; todas as estruturas armazenam apenas ponteiros para essas entidades, nunca cópias.
- **`NoEquipe`**: alocado uma única vez no cadastro da equipe; ao ser despachado sai da fila FIFO e entra na lista de atendimento, e ao encerrar retorna ao final da fila FIFO de origem — sem copiar dados e sem `free`/`malloc`.
- **`NoChamado`**: alocado uma única vez na abertura do chamado; transita entre as 3 filas de prioridade (inclusive em escalonamentos ou reclassificações), depois para `Equipe->chamado_atual` (no despacho) e por fim para `FilaHistorico` (na conclusão ou cancelamento) apenas alterando ponteiros `ant` e `prox`.
- Na remoção da AVL com dois filhos, apenas o ponteiro `Instalacao *` é transferido do nó sucessor.
- `central_destruir` libera todas as entidades e nós de todos os módulos, inclusive chamados pendentes ou em atendimento caso o programa seja encerrado antes do término das ocorrências.

---

## Instruções de Compilação e Execução

### Compilação
Na raiz do projeto, execute:

```bash
make
```

O `Makefile` compila todos os módulos com `gcc -std=c11 -Wall -Wextra -pedantic -g` e gera os executáveis `op_temporal` e `gerador` (com extensão `.exe` no Windows).

### Geração de Dados Fictícios (`gerador`)
Todos os dados gerados são **100% fictícios** (nunca representam pessoas reais). Para gerar um arquivo padrão de demonstração (`dados.txt` com 50 instalações, 8 equipes, 30 chamados e 15 operações válidas):

```bash
make dados
```

Ou execute o gerador diretamente com parâmetros personalizados:

```bash
./gerador [arquivo_saida] [instalacoes] [equipes] [chamados] [operacoes] [semente]

# Exemplo para demonstração (padrão)
./gerador dados.txt 50 8 30 15 42

# Exemplo para teste de estresse (50 mil UCs e 30 mil chamados)
./gerador estresse.txt 50000 20 30000 5000 42
```

### Execução
Modo interativo:

```bash
make run
```

Gerando dados fictícios e iniciando a central já carregada:

```bash
make run-dados
```

Ou diretamente pelo executável (opcionalmente passando um arquivo de dados fictícios como argumento):

```bash
./op_temporal
./op_temporal dados.txt
```

### Verificação de Vazamentos de Memória (Valgrind)
Em ambiente Linux/WSL:

```bash
make valgrind
```

### Limpeza dos Arquivos Gerados

```bash
make clean
```

### Formato do Arquivo de Dados Fictícios
O sistema aceita carga em lote pela linha de comando ou pela opção `5` do menu principal. Linhas vazias ou iniciadas com `#` são ignoradas:

```text
# INST;<uc>;<nome_titular>;<tipo: 1=Residencial, 2=Comercial, 3=Industrial, 4=Servico essencial>
INST;1001;Hospital Municipal Ficticio;4

# EQUIPE;<nome_unico>;<tipo: 1=Linha viva, 2=Rede>
EQUIPE;Equipe 01;1

# CHAMADO;<uc>;<tipo: 1=Fio caido, 2=Poste danificado, 3=Transformador com defeito, 4=Falta de energia>
CHAMADO;1001;1

# Operacoes opcionais em lote
DESPACHAR
ENCERRAR;Equipe 01
CANCELAR;1001
```

---

## Decisões de Projeto (Casos Não Especificados no Enunciado)

1. **Mapeamento entre tipo de chamado e tipo de equipe (`chamado_tipo_equipe_necessaria`)**:
   - `Fio caído` e `Transformador com defeito` → exigem equipe **Linha viva** (operações em rede energizada / maior risco).
   - `Poste danificado` e `Falta de energia` → exigem equipe **Rede** (reparos comuns de rede).
2. **Falta de equipe adequada ao despachar**:
   - Antes de extrair o próximo chamado das filas de prioridade, o sistema consulta qual tipo de equipe ele exige e verifica se há equipe disponível na fila correspondente. Caso não haja, o chamado permanece na central e o sistema retorna `RET_SEM_EQUIPE_DISPONIVEL`, continuando a funcionar normalmente e respeitando a prioridade global.
3. **Prevenção de chamados duplicados e escalonamento para Fio caído**:
   - Quando um cliente liga novamente para uma UC que já possui chamado ativo (`status == INST_SEM_ENERGIA`), o sistema recusa a duplicata (`RET_CHAMADO_DUPLICADO`) e orienta o operador a informar que a solicitação já foi registrada.
   - **Exceção de risco à vida (escalonamento de chamado pendente):** se a UC possui um chamado ainda **pendente** nas filas de outro tipo (ex.: `Falta de energia`) e o cliente relata `Fio caído`, o sistema atualiza o chamado existente para `Fio caído` e move o **mesmo nó** para a faixa `1 - Risco à vida` (`RET_CHAMADO_ESCALADO`). Se o chamado já estiver **em atendimento** por uma equipe, o atendimento em campo não é interrompido automaticamente e o operador é avisado sobre qual equipe está no local.
4. **Remoção de instalação com chamado ativo**:
   - O sistema impede a remoção de uma instalação enquanto seu status for `Sem energia` (`RET_INSTALACAO_COM_CHAMADO_ATIVO`), evitando inconsistências com chamados pendentes ou em andamento. Depois de encerrado ou cancelado o chamado, a instalação pode ser removida sem afetar o histórico (que referencia a instalação apenas pelo número da UC).
5. **Cancelamento de chamado**:
   - É possível cancelar um chamado tanto enquanto ainda está pendente nas filas de prioridade quanto se já estiver em atendimento. No segundo caso, além de registrar o chamado como `Cancelado` no histórico e restaurar a energia da instalação, a equipe alocada é liberada imediatamente para o final da sua fila FIFO de origem.
6. **Consultas estratégicas do histórico**:
   - Embora o enunciado exija pelo menos três consultas estratégicas, todas as **quatro** foram implementadas (por equipe — distinguindo concluídos e cancelados após despacho no resumo —, por instalação, cancelados e por tipo).
7. **Atualização do tipo da instalação com chamado pendente**:
   - Se o tipo de uma instalação com chamado pendente for alterado (por exemplo, promovido para ou rebaixado de `Serviço essencial`), o sistema recalcula automaticamente a faixa de urgência e reclassifica o **mesmo nó** para a fila correspondente (exceto chamados de `Fio caído`, que permanecem em `1 - Risco à vida`).
8. **Validação rigorosa de entradas e carga por arquivo**:
   - Nomes vazios, compostos apenas por espaços ou que excedam `MAX_NOME - 1` (99) caracteres são rejeitados (`RET_PARAMETRO_INVALIDO`) em vez de truncados silenciosamente, impedindo duplicidade de nomes de equipes e divergências no encerramento.
   - Na carga por arquivo, inteiros são validados estritamente (sem `atoi`), campos vazios (`;;`) e colunas extras são rejeitados com indicação do número da linha, linhas acima do limite do buffer são descartadas com segurança e arquivos com BOM UTF-8 são aceitos normalmente.

---

## Dúvidas Levadas ao Professor

> *Foi levada a dúvida quanto ao uso das estruturas: a ideia primária era o uso de Módulo 1 (AVL), Módulo 2 (heap binário), Módulo 3 (2 filas + lista simplesmente encadeada) e Módulo 4 (lista duplamente encadeada).*
> *Foi permitido o uso de três filas no Módulo 2, informando que as três filas de prioridade do Módulo 2 seriam contadas como estrutura diferente das duas filas independentes do Módulo 3. Além disso, o professor contabilizou lista simplesmente encadeada e lista duplamente encadeada como estruturas diferentes.*
