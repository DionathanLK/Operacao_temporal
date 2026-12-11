#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Gerador de dados 100% ficticios para a Central de Despacho (Operacao Temporal).
 * Uso: ./gerador [arquivo] [instalacoes] [equipes] [chamados] [operacoes] [semente]
 */

#define PADRAO_ARQUIVO     "dados.txt"
#define PADRAO_INSTALACOES 50
#define PADRAO_EQUIPES     8
#define PADRAO_CHAMADOS    30
#define PADRAO_OPERACOES   15
#define PADRAO_SEMENTE     42
#define UC_INICIAL         1001

static uint32_t rng_proximo(uint32_t *estado) {
    uint32_t x = (*estado != 0u) ? *estado : 2463534242u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *estado = x;
    return x;
}

static int rng_intervalo(uint32_t *estado, int limite) {
    return (limite <= 1) ? 0 : (int)(rng_proximo(estado) % (uint32_t)limite);
}

static bool parse_nao_negativo(const char *texto, int *valor) {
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

static int sortear_tipo_instalacao(uint32_t *rng, int i) {
    if (i < 4) {
        return i + 1; /* Garante os 4 tipos */
    }
    int r = rng_intervalo(rng, 100);
    if (r < 60) return 1; /* Residencial */
    if (r < 80) return 2; /* Comercial */
    if (r < 90) return 3; /* Industrial */
    return 4;             /* Servico essencial */
}

static int sortear_tipo_chamado(uint32_t *rng, int i) {
    if (i < 4) {
        return i + 1; /* Garante os 4 tipos */
    }
    int r = rng_intervalo(rng, 100);
    if (r < 15) return 1; /* Fio caido */
    if (r < 35) return 2; /* Poste danificado */
    if (r < 50) return 3; /* Transformador com defeito */
    return 4;             /* Falta de energia */
}

static void gerar_titular(char *dest, size_t tam, int tipo, int num) {
    static const char *const essenciais[] = {
        "Hospital Ficticio", "Pronto Socorro Ficticio",
        "Estacao de Agua Ficticia", "Semaforo Central Ficticio"
    };
    switch (tipo) {
        case 1:  snprintf(dest, tam, "Residencia Ficticia %04d", num); break;
        case 2:  snprintf(dest, tam, "Comercio Ficticio %04d", num); break;
        case 3:  snprintf(dest, tam, "Industria Ficticia %04d", num); break;
        default: snprintf(dest, tam, "%s %04d", essenciais[(num - 1) % 4], num); break;
    }
}

int main(int argc, char *argv[]) {
    if (argc >= 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        printf("Uso: %s [arquivo] [instalacoes] [equipes] [chamados] [operacoes] [semente]\n", argv[0]);
        printf("Padrao: %s %s %d %d %d %d %d\n", argv[0], PADRAO_ARQUIVO,
               PADRAO_INSTALACOES, PADRAO_EQUIPES, PADRAO_CHAMADOS, PADRAO_OPERACOES, PADRAO_SEMENTE);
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
    int semente = PADRAO_SEMENTE;

    if ((argc >= 3 && !parse_nao_negativo(argv[2], &num_inst)) ||
        (argc >= 4 && !parse_nao_negativo(argv[3], &num_equipes)) ||
        (argc >= 5 && !parse_nao_negativo(argv[4], &num_chamados)) ||
        (argc >= 6 && !parse_nao_negativo(argv[5], &num_operacoes)) ||
        (argc >= 7 && !parse_nao_negativo(argv[6], &semente))) {
        fprintf(stderr, "Erro: parametro numerico invalido.\n");
        return EXIT_FAILURE;
    }
    if (num_inst <= 0 || num_chamados > num_inst) {
        fprintf(stderr, "Erro: exija instalacoes >= 1 e chamados <= instalacoes.\n");
        return EXIT_FAILURE;
    }

    int *perm = (int *)malloc((size_t)num_inst * sizeof(int));
    if (perm == NULL) {
        fprintf(stderr, "Erro ao alocar memoria.\n");
        return EXIT_FAILURE;
    }

    FILE *fp = fopen(arquivo, "w");
    if (fp == NULL) {
        fprintf(stderr, "Erro: nao foi possivel criar \"%s\".\n", arquivo);
        free(perm);
        return EXIT_FAILURE;
    }

    uint32_t rng = (semente > 0) ? (uint32_t)semente : 1u;
    fprintf(fp, "# Dados ficticios gerados automaticamente (Operacao Temporal)\n");
    fprintf(fp, "# Instalacoes: %d | Equipes: %d | Chamados: %d | Operacoes: %d | Semente: %d\n\n",
            num_inst, num_equipes, num_chamados, num_operacoes, semente);

    /* 1. Instalacoes (UCs em ordem crescente para exercitar o balanceamento da AVL) */
    for (int i = 0; i < num_inst; i++) {
        int tipo = sortear_tipo_instalacao(&rng, i);
        char titular[80];
        gerar_titular(titular, sizeof(titular), tipo, i + 1);
        fprintf(fp, "INST;%d;%s;%d\n", UC_INICIAL + i, titular, tipo);
        perm[i] = i;
    }

    /* 2. Equipes alternadas entre Linha viva (1) e Rede (2) */
    int cont_lv = 0;
    int cont_rede = 0;
    for (int i = 0; i < num_equipes; i++) {
        if (i % 2 == 0) {
            cont_lv++;
            fprintf(fp, "EQUIPE;Equipe LV %02d;1\n", cont_lv);
        } else {
            cont_rede++;
            fprintf(fp, "EQUIPE;Equipe Rede %02d;2\n", cont_rede);
        }
    }

    /* Embaralhamento parcial (Fisher-Yates) para sortear UCs distintas */
    for (int i = 0; i < num_chamados; i++) {
        int j = i + rng_intervalo(&rng, num_inst - i);
        int tmp = perm[i];
        perm[i] = perm[j];
        perm[j] = tmp;
    }

    /* 3. Distribuicao das operacoes (concluidos, cancelados, em atendimento e pendentes) */
    int total_ops = (num_operacoes < num_chamados) ? num_operacoes : num_chamados;
    int n_concluidos = (total_ops * 60) / 100;
    int n_cancelados = (total_ops * 20) / 100;
    int n_em_atendimento = total_ops - n_concluidos - n_cancelados;

    int lv_turno = 0, rede_turno = 0;
    int lv_livres = cont_lv, rede_livres = cont_rede;
    int desp = 0, enc = 0, canc = 0;
    int idx = 0;

    /* 3a. Chamados concluidos (alimentam o historico mantendo a ordem FIFO das equipes) */
    for (int k = 0; k < n_concluidos && idx < num_chamados && (cont_lv > 0 || cont_rede > 0); k++, idx++) {
        int uc = UC_INICIAL + perm[idx];
        int tipo = sortear_tipo_chamado(&rng, idx);
        bool precisa_lv = (tipo == 1 || tipo == 3);

        if (precisa_lv && cont_lv == 0) {
            tipo = 4;
            precisa_lv = false;
        } else if (!precisa_lv && cont_rede == 0) {
            tipo = 1;
            precisa_lv = true;
        }

        fprintf(fp, "CHAMADO;%d;%d\nDESPACHAR\n", uc, tipo);
        if (precisa_lv) {
            int eq_num = (lv_turno % cont_lv) + 1;
            lv_turno++;
            fprintf(fp, "ENCERRAR;Equipe LV %02d\n", eq_num);
        } else {
            int eq_num = (rede_turno % cont_rede) + 1;
            rede_turno++;
            fprintf(fp, "ENCERRAR;Equipe Rede %02d\n", eq_num);
        }
        desp++;
        enc++;
    }

    /* 3b. Chamados cancelados (alimentam a consulta de cancelados no historico) */
    for (int k = 0; k < n_cancelados && idx < num_chamados; k++, idx++) {
        int uc = UC_INICIAL + perm[idx];
        int tipo = sortear_tipo_chamado(&rng, idx);
        fprintf(fp, "CHAMADO;%d;%d\nCANCELAR;%d\n", uc, tipo, uc);
        canc++;
    }

    /* 3c. Chamados despachados que permanecem em atendimento */
    for (int k = 0; k < n_em_atendimento && idx < num_chamados && (lv_livres > 0 || rede_livres > 0); k++, idx++) {
        int uc = UC_INICIAL + perm[idx];
        int tipo = sortear_tipo_chamado(&rng, idx);
        bool precisa_lv = (tipo == 1 || tipo == 3);

        if (precisa_lv && lv_livres == 0) {
            tipo = 4;
            precisa_lv = false;
        } else if (!precisa_lv && rede_livres == 0) {
            tipo = 1;
            precisa_lv = true;
        }

        fprintf(fp, "CHAMADO;%d;%d\nDESPACHAR\n", uc, tipo);
        if (precisa_lv) {
            lv_livres--;
        } else {
            rede_livres--;
        }
        desp++;
    }

    /* 3d. Demais chamados permanecem pendentes nas 3 filas de prioridade */
    for (; idx < num_chamados; idx++) {
        int uc = UC_INICIAL + perm[idx];
        int tipo = sortear_tipo_chamado(&rng, idx);
        fprintf(fp, "CHAMADO;%d;%d\n", uc, tipo);
    }

    fclose(fp);
    free(perm);

    printf("Arquivo \"%s\" gerado com sucesso!\n", arquivo);
    printf("  Instalacoes: %d | Equipes: %d (LV: %d, Rede: %d) | Chamados: %d\n",
           num_inst, num_equipes, cont_lv, cont_rede, num_chamados);
    printf("  Operacoes  : Despachos=%d, Encerramentos=%d, Cancelamentos=%d\n", desp, enc, canc);
    return EXIT_SUCCESS;
}
