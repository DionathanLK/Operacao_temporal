#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * GERADOR DE DADOS FICTÍCIOS - OPERAÇÃO TEMPORAL
 * Todos os nomes, UCs e ocorrências gerados são estritamente fictícios.
 *
 * Uso:
 *   ./gerador [arquivo_saida] [instalacoes] [equipes] [chamados] [operacoes] [semente]
 *
 * Padrão:
 *   ./gerador dados.txt 50 8 30 25 42
 * ============================================================================ */

#define PADRAO_ARQUIVO     "dados.txt"
#define PADRAO_INSTALACOES 50
#define PADRAO_EQUIPES     8
#define PADRAO_CHAMADOS    30
#define PADRAO_OPERACOES   25
#define PADRAO_SEMENTE     42
#define UC_INICIAL         1001

typedef struct {
    int uc;
    int tipo; /* 1=Residencial, 2=Comercial, 3=Industrial, 4=Servico essencial */
} InstGen;

typedef struct {
    char nome[64];
    int tipo;        /* 1=Linha viva, 2=Rede */
    int chamado_idx; /* -1 quando disponivel */
    int pos_ocupada; /* Indice em ocupadas[], ou -1 */
} EquipeGen;

typedef struct {
    int uc;
    int tipo;       /* 1=Fio caido, 2=Poste, 3=Transformador, 4=Falta energia */
    int urgencia;   /* 1..3 */
    int estado;     /* 1=Pendente, 2=Em atendimento, 0=Encerrado/Cancelado */
    int equipe_idx; /* -1 se nao despachado */
} ChamadoGen;

/* PRNG deterministico (xorshift32) para funcionar igual em Windows e Linux */
static uint32_t rng_proximo(uint32_t *estado) {
    uint32_t x = *estado;
    if (x == 0u) {
        x = 2463534242u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *estado = x;
    return x;
}

static int rng_intervalo(uint32_t *estado, int limite) {
    if (limite <= 1) {
        return 0;
    }
    return (int)(rng_proximo(estado) % (uint32_t)limite);
}

static bool parse_inteiro_nao_negativo(const char *texto, int *valor) {
    if (texto == NULL || texto[0] == '\0' || valor == NULL) {
        return false;
    }

    char *fim = NULL;
    errno = 0;
    long parsed = strtol(texto, &fim, 10);
    if (fim == texto) {
        return false;
    }
    while (isspace((unsigned char)*fim)) {
        fim++;
    }
    if (errno != 0 || *fim != '\0' || parsed < 0 || parsed > INT_MAX) {
        return false;
    }

    *valor = (int)parsed;
    return true;
}

static int calcular_urgencia(int tipo_chamado, int tipo_inst) {
    if (tipo_chamado == 1) {
        return 1; /* Risco a vida (Fio caido) */
    }
    if (tipo_inst == 4) {
        return 2; /* Servico essencial */
    }
    return 3; /* Demais casos */
}

static int tipo_equipe_necessaria(int tipo_chamado) {
    if (tipo_chamado == 1 || tipo_chamado == 3) {
        return 1; /* Linha viva */
    }
    return 2; /* Rede */
}

static void gerar_nome_titular(char *dest, size_t tam, int tipo_inst, int numero) {
    static const char *const essenciais[] = {
        "Hospital Ficticio",
        "Pronto Socorro Ficticio",
        "Estacao de Agua Ficticia",
        "Semaforo Central Ficticio",
        "Posto de Saude Ficticio",
        "Quartel Bombeiros Ficticio"
    };
    const int total_ess = (int)(sizeof(essenciais) / sizeof(essenciais[0]));

    switch (tipo_inst) {
        case 1:
            snprintf(dest, tam, "Residencia Ficticia %04d", numero);
            break;
        case 2:
            snprintf(dest, tam, "Comercio Ficticio %04d", numero);
            break;
        case 3:
            snprintf(dest, tam, "Industria Ficticia %04d", numero);
            break;
        case 4:
            snprintf(dest, tam, "%s %04d", essenciais[(numero - 1) % total_ess], numero);
            break;
        default:
            snprintf(dest, tam, "Instalacao Ficticia %04d", numero);
            break;
    }
}

static void exibir_uso(const char *prog) {
    printf("Gerador de dados ficticios - Operacao Temporal\n");
    printf("Uso:\n");
    printf("  %s [arquivo] [instalacoes] [equipes] [chamados] [operacoes] [semente]\n\n", prog);
    printf("Valores padrao:\n");
    printf("  arquivo     = %s\n", PADRAO_ARQUIVO);
    printf("  instalacoes = %d\n", PADRAO_INSTALACOES);
    printf("  equipes     = %d\n", PADRAO_EQUIPES);
    printf("  chamados    = %d\n", PADRAO_CHAMADOS);
    printf("  operacoes   = %d (despachos, encerramentos e cancelamentos)\n", PADRAO_OPERACOES);
    printf("  semente     = %d\n\n", PADRAO_SEMENTE);
    printf("Exemplos:\n");
    printf("  %s\n", prog);
    printf("  %s dados_demo.txt 50 8 30 25 42\n", prog);
    printf("  %s estresse.txt 50000 20 30000 5000 42\n", prog);
}

static void fila_eq_enfileirar(int *fila, int *tail, int *count, int cap, int eq_idx) {
    fila[*tail] = eq_idx;
    *tail = (*tail + 1) % cap;
    (*count)++;
}

static int fila_eq_desenfileirar(const int *fila, int *head, int *count, int cap) {
    int eq_idx = fila[*head];
    *head = (*head + 1) % cap;
    (*count)--;
    return eq_idx;
}

static int proximo_chamado_pendente(int *const filas[3], int heads[3], const int tails[3],
                                    const ChamadoGen *chamados, int *faixa_out) {
    for (int f = 0; f < 3; f++) {
        while (heads[f] < tails[f]) {
            int idx = filas[f][heads[f]];
            if (chamados[idx].estado == 1) {
                if (faixa_out != NULL) {
                    *faixa_out = f;
                }
                return idx;
            }
            heads[f]++;
        }
    }
    return -1;
}

int main(int argc, char *argv[]) {
    if (argc >= 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        exibir_uso(argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc > 7) {
        fprintf(stderr, "Erro: argumentos em excesso. Use --help para ver o modo de uso.\n");
        return EXIT_FAILURE;
    }

    const char *arquivo = (argc >= 2) ? argv[1] : PADRAO_ARQUIVO;
    int num_inst = PADRAO_INSTALACOES;
    int num_equipes = PADRAO_EQUIPES;
    int num_chamados = PADRAO_CHAMADOS;
    int num_operacoes = PADRAO_OPERACOES;
    int semente_int = PADRAO_SEMENTE;

    if (argc >= 3 && !parse_inteiro_nao_negativo(argv[2], &num_inst)) {
        fprintf(stderr, "Erro: numero de instalacoes invalido.\n");
        return EXIT_FAILURE;
    }
    if (argc >= 4 && !parse_inteiro_nao_negativo(argv[3], &num_equipes)) {
        fprintf(stderr, "Erro: numero de equipes invalido.\n");
        return EXIT_FAILURE;
    }
    if (argc >= 5 && !parse_inteiro_nao_negativo(argv[4], &num_chamados)) {
        fprintf(stderr, "Erro: numero de chamados invalido.\n");
        return EXIT_FAILURE;
    }
    if (argc >= 6 && !parse_inteiro_nao_negativo(argv[5], &num_operacoes)) {
        fprintf(stderr, "Erro: numero de operacoes invalido.\n");
        return EXIT_FAILURE;
    }
    if (argc >= 7 && !parse_inteiro_nao_negativo(argv[6], &semente_int)) {
        fprintf(stderr, "Erro: semente invalida.\n");
        return EXIT_FAILURE;
    }

    if (num_inst <= 0) {
        fprintf(stderr, "Erro: informe pelo menos 1 instalacao.\n");
        return EXIT_FAILURE;
    }
    if (num_chamados > num_inst) {
        fprintf(stderr, "Erro: o numero de chamados (%d) nao pode exceder o de instalacoes (%d).\n",
                num_chamados, num_inst);
        return EXIT_FAILURE;
    }

    FILE *fp = fopen(arquivo, "w");
    if (fp == NULL) {
        fprintf(stderr, "Erro: nao foi possivel criar o arquivo \"%s\".\n", arquivo);
        return EXIT_FAILURE;
    }

    uint32_t rng = (uint32_t)semente_int;
    if (rng == 0u) {
        rng = 1u;
    }

    InstGen *insts = (InstGen *)malloc((size_t)num_inst * sizeof(InstGen));
    int *perm = (int *)malloc((size_t)num_inst * sizeof(int));
    EquipeGen *equipes = (num_equipes > 0)
        ? (EquipeGen *)malloc((size_t)num_equipes * sizeof(EquipeGen))
        : NULL;
    int *ocupadas = (num_equipes > 0)
        ? (int *)malloc((size_t)num_equipes * sizeof(int))
        : NULL;
    int eq_cap = num_equipes + 1;
    int *fila_eq[2] = { NULL, NULL };
    fila_eq[0] = (int *)malloc((size_t)eq_cap * sizeof(int));
    fila_eq[1] = (int *)malloc((size_t)eq_cap * sizeof(int));

    ChamadoGen *chamados = (num_chamados > 0)
        ? (ChamadoGen *)malloc((size_t)num_chamados * sizeof(ChamadoGen))
        : NULL;
    int *fila_ch[3] = { NULL, NULL, NULL };
    if (num_chamados > 0) {
        fila_ch[0] = (int *)malloc((size_t)num_chamados * sizeof(int));
        fila_ch[1] = (int *)malloc((size_t)num_chamados * sizeof(int));
        fila_ch[2] = (int *)malloc((size_t)num_chamados * sizeof(int));
    }

    bool erro_mem = (insts == NULL || perm == NULL || fila_eq[0] == NULL || fila_eq[1] == NULL ||
                     (num_equipes > 0 && (equipes == NULL || ocupadas == NULL)) ||
                     (num_chamados > 0 && (chamados == NULL || fila_ch[0] == NULL ||
                                           fila_ch[1] == NULL || fila_ch[2] == NULL)));
    if (erro_mem) {
        fprintf(stderr, "Erro: falha ao alocar memoria para o gerador.\n");
        free(insts);
        free(perm);
        free(equipes);
        free(ocupadas);
        free(fila_eq[0]);
        free(fila_eq[1]);
        free(chamados);
        free(fila_ch[0]);
        free(fila_ch[1]);
        free(fila_ch[2]);
        fclose(fp);
        return EXIT_FAILURE;
    }

    fprintf(fp, "# Arquivo de dados ficticios gerado automaticamente (Operacao Temporal)\n");
    fprintf(fp, "# Instalacoes: %d | Equipes: %d | Chamados: %d | Operacoes: %d | Semente: %d\n\n",
            num_inst, num_equipes, num_chamados, num_operacoes, semente_int);

    /* 1. Geracao de instalacoes (UCs em ordem crescente para exercitar balanceamento da AVL) */
    fprintf(fp, "# --- INSTALACOES ---\n");
    for (int i = 0; i < num_inst; i++) {
        int tipo;
        if (i < 4) {
            tipo = i + 1; /* Garante presenca dos 4 tipos */
        } else {
            int r = rng_intervalo(&rng, 100);
            if (r < 60) {
                tipo = 1; /* 60% Residencial */
            } else if (r < 80) {
                tipo = 2; /* 20% Comercial */
            } else if (r < 90) {
                tipo = 3; /* 10% Industrial */
            } else {
                tipo = 4; /* 10% Servico essencial */
            }
        }

        insts[i].uc = UC_INICIAL + i;
        insts[i].tipo = tipo;
        perm[i] = i;

        char titular[80];
        gerar_nome_titular(titular, sizeof(titular), tipo, i + 1);
        fprintf(fp, "INST;%d;%s;%d\n", insts[i].uc, titular, tipo);
    }

    /* 2. Geracao de equipes (equilibradas entre Linha viva e Rede) */
    int eq_head[2] = { 0, 0 };
    int eq_tail[2] = { 0, 0 };
    int eq_count[2] = { 0, 0 };
    int num_ocupadas = 0;
    int cont_lv = 0;
    int cont_rede = 0;

    fprintf(fp, "\n# --- EQUIPES ---\n");
    for (int i = 0; i < num_equipes; i++) {
        int tipo = (i % 2 == 0) ? 1 : 2;
        if (tipo == 1) {
            cont_lv++;
            snprintf(equipes[i].nome, sizeof(equipes[i].nome), "Equipe LV %02d", cont_lv);
        } else {
            cont_rede++;
            snprintf(equipes[i].nome, sizeof(equipes[i].nome), "Equipe Rede %02d", cont_rede);
        }

        equipes[i].tipo = tipo;
        equipes[i].chamado_idx = -1;
        equipes[i].pos_ocupada = -1;

        fila_eq_enfileirar(fila_eq[tipo - 1], &eq_tail[tipo - 1], &eq_count[tipo - 1], eq_cap, i);
        fprintf(fp, "EQUIPE;%s;%d\n", equipes[i].nome, tipo);
    }

    /* 3. Geracao de chamados sem duplicatas via embaralhamento parcial (Fisher-Yates) */
    int ch_head[3] = { 0, 0, 0 };
    int ch_tail[3] = { 0, 0, 0 };

    fprintf(fp, "\n# --- CHAMADOS ---\n");
    for (int i = 0; i < num_chamados; i++) {
        int j = i + rng_intervalo(&rng, num_inst - i);
        int tmp = perm[i];
        perm[i] = perm[j];
        perm[j] = tmp;

        int inst_idx = perm[i];
        int tipo_ch;
        if (i < 4) {
            tipo_ch = i + 1; /* Garante presenca dos 4 tipos de chamado */
        } else {
            int r = rng_intervalo(&rng, 100);
            if (r < 15) {
                tipo_ch = 1; /* 15% Fio caido */
            } else if (r < 35) {
                tipo_ch = 2; /* 20% Poste danificado */
            } else if (r < 50) {
                tipo_ch = 3; /* 15% Transformador com defeito */
            } else {
                tipo_ch = 4; /* 50% Falta de energia */
            }
        }

        int urg = calcular_urgencia(tipo_ch, insts[inst_idx].tipo);
        chamados[i].uc = insts[inst_idx].uc;
        chamados[i].tipo = tipo_ch;
        chamados[i].urgencia = urg;
        chamados[i].estado = 1;
        chamados[i].equipe_idx = -1;

        fila_ch[urg - 1][ch_tail[urg - 1]++] = i;
        fprintf(fp, "CHAMADO;%d;%d\n", chamados[i].uc, tipo_ch);
    }

    /* 4. Simulacao de operacoes validas (DESPACHAR, ENCERRAR, CANCELAR) */
    int desp_gerados = 0;
    int enc_gerados = 0;
    int canc_gerados = 0;

    if (num_operacoes > 0 && num_chamados > 0) {
        fprintf(fp, "\n# --- OPERACOES DE ATENDIMENTO ---\n");
    }

    for (int op = 0; op < num_operacoes && num_chamados > 0; op++) {
        int faixa_prox = -1;
        int prox_ch = proximo_chamado_pendente(fila_ch, ch_head, ch_tail, chamados, &faixa_prox);
        bool pode_despachar = false;
        int tipo_eq_nec = 0;

        if (prox_ch >= 0) {
            tipo_eq_nec = tipo_equipe_necessaria(chamados[prox_ch].tipo);
            pode_despachar = (eq_count[tipo_eq_nec - 1] > 0);
        }

        bool pode_encerrar = (num_ocupadas > 0);
        bool pode_cancelar = (prox_ch >= 0 || num_ocupadas > 0);

        if (!pode_despachar && !pode_encerrar && !pode_cancelar) {
            break;
        }

        int acao = 0; /* 1=DESPACHAR, 2=ENCERRAR, 3=CANCELAR */
        int r = rng_intervalo(&rng, 100);

        if (r < 50 && pode_despachar) {
            acao = 1;
        } else if (r < 85 && pode_encerrar) {
            acao = 2;
        } else if (pode_cancelar && (r >= 85 || (!pode_despachar && !pode_encerrar))) {
            acao = 3;
        } else if (pode_despachar) {
            acao = 1;
        } else if (pode_encerrar) {
            acao = 2;
        } else {
            acao = 3;
        }

        if (acao == 1) {
            int eq_idx = fila_eq_desenfileirar(fila_eq[tipo_eq_nec - 1],
                                               &eq_head[tipo_eq_nec - 1],
                                               &eq_count[tipo_eq_nec - 1],
                                               eq_cap);
            ch_head[faixa_prox]++;
            chamados[prox_ch].estado = 2;
            chamados[prox_ch].equipe_idx = eq_idx;

            equipes[eq_idx].chamado_idx = prox_ch;
            equipes[eq_idx].pos_ocupada = num_ocupadas;
            ocupadas[num_ocupadas++] = eq_idx;

            fprintf(fp, "DESPACHAR\n");
            desp_gerados++;
        } else if (acao == 2) {
            int pos = rng_intervalo(&rng, num_ocupadas);
            int eq_idx = ocupadas[pos];
            int ch_idx = equipes[eq_idx].chamado_idx;

            /* Remove da lista de ocupadas em O(1) trocando com o ultimo */
            num_ocupadas--;
            int ultimo_eq = ocupadas[num_ocupadas];
            ocupadas[pos] = ultimo_eq;
            equipes[ultimo_eq].pos_ocupada = pos;

            equipes[eq_idx].pos_ocupada = -1;
            equipes[eq_idx].chamado_idx = -1;
            chamados[ch_idx].estado = 0;

            int f_eq = equipes[eq_idx].tipo - 1;
            fila_eq_enfileirar(fila_eq[f_eq], &eq_tail[f_eq], &eq_count[f_eq], eq_cap, eq_idx);

            fprintf(fp, "ENCERRAR;%s\n", equipes[eq_idx].nome);
            enc_gerados++;
        } else {
            int alvo_ch = -1;
            if (prox_ch >= 0 && (num_ocupadas == 0 || rng_intervalo(&rng, 100) < 70)) {
                alvo_ch = prox_ch;
                ch_head[faixa_prox]++;
                chamados[alvo_ch].estado = 0;
            } else if (num_ocupadas > 0) {
                int pos = rng_intervalo(&rng, num_ocupadas);
                int eq_idx = ocupadas[pos];
                alvo_ch = equipes[eq_idx].chamado_idx;

                num_ocupadas--;
                int ultimo_eq = ocupadas[num_ocupadas];
                ocupadas[pos] = ultimo_eq;
                equipes[ultimo_eq].pos_ocupada = pos;

                equipes[eq_idx].pos_ocupada = -1;
                equipes[eq_idx].chamado_idx = -1;
                chamados[alvo_ch].estado = 0;

                int f_eq = equipes[eq_idx].tipo - 1;
                fila_eq_enfileirar(fila_eq[f_eq], &eq_tail[f_eq], &eq_count[f_eq], eq_cap, eq_idx);
            }

            if (alvo_ch >= 0) {
                fprintf(fp, "CANCELAR;%d\n", chamados[alvo_ch].uc);
                canc_gerados++;
            }
        }
    }

    fclose(fp);
    free(insts);
    free(perm);
    free(equipes);
    free(ocupadas);
    free(fila_eq[0]);
    free(fila_eq[1]);
    free(chamados);
    free(fila_ch[0]);
    free(fila_ch[1]);
    free(fila_ch[2]);

    printf("Arquivo \"%s\" gerado com sucesso!\n", arquivo);
    printf("  Instalacoes : %d\n", num_inst);
    printf("  Equipes     : %d (LV: %d, Rede: %d)\n", num_equipes, cont_lv, cont_rede);
    printf("  Chamados    : %d\n", num_chamados);
    printf("  Operacoes   : %d (Despachos: %d, Encerramentos: %d, Cancelamentos: %d)\n",
           desp_gerados + enc_gerados + canc_gerados, desp_gerados, enc_gerados, canc_gerados);
    printf("Para carregar: ./op_temporal %s\n", arquivo);

    return EXIT_SUCCESS;
}
