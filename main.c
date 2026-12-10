#include "OpTemporal.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_AVISOS_ARQUIVO 10

/* ============================================================================
 * FUNÇÕES AUXILIARES DE LEITURA SEGURA
 * ============================================================================ */

static void trim_espacos(char *texto) {
    if (texto == NULL) {
        return;
    }

    char *inicio = texto;
    while (*inicio != '\0' && isspace((unsigned char)*inicio)) {
        inicio++;
    }

    size_t len = strlen(inicio);
    while (len > 0 && isspace((unsigned char)inicio[len - 1])) {
        len--;
    }
    inicio[len] = '\0';

    if (inicio != texto) {
        memmove(texto, inicio, len + 1);
    }
}

static bool parse_inteiro_estrito(const char *texto, int *valor) {
    if (texto == NULL || valor == NULL) {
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

    if (errno != 0 || *fim != '\0' || parsed < INT_MIN || parsed > INT_MAX) {
        return false;
    }

    *valor = (int)parsed;
    return true;
}

static bool ler_linha(const char *prompt, char *buffer, size_t tamanho, bool *truncada) {
    if (truncada != NULL) {
        *truncada = false;
    }

    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }

    if (fgets(buffer, (int)tamanho, stdin) == NULL) {
        return false;
    }

    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
        len--;
    } else if (!feof(stdin)) {
        /* Descarta o restante da linha caso tenha excedido o buffer */
        int ch;
        bool descartou_conteudo = false;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            if (ch != '\r') {
                descartou_conteudo = true;
            }
        }
        if (truncada != NULL && descartou_conteudo) {
            *truncada = true;
        }
    }

    if (len > 0 && buffer[len - 1] == '\r') {
        buffer[len - 1] = '\0';
    }

    return true;
}

static bool ler_inteiro(const char *prompt, int *valor) {
    char linha[128];

    while (1) {
        bool truncada = false;
        if (!ler_linha(prompt, linha, sizeof(linha), &truncada)) {
            return false;
        }

        trim_espacos(linha);

        if (!truncada && linha[0] == '\0') {
            printf("Entrada vazia. Informe um numero inteiro.\n");
            continue;
        }

        if (truncada || !parse_inteiro_estrito(linha, valor)) {
            printf("Numero invalido. Tente novamente.\n");
            continue;
        }

        return true;
    }
}

static bool ler_opcao_intervalo(const char *prompt, int min, int max, int *valor) {
    while (1) {
        if (!ler_inteiro(prompt, valor)) {
            return false;
        }
        if (*valor >= min && *valor <= max) {
            return true;
        }
        printf("Opcao fora do intervalo (%d a %d). Tente novamente.\n", min, max);
    }
}

static bool ler_texto_obrigatorio(const char *prompt, char *buffer, size_t tamanho) {
    while (1) {
        bool truncada = false;
        if (!ler_linha(prompt, buffer, tamanho, &truncada)) {
            return false;
        }
        if (truncada) {
            printf("Texto muito longo (maximo de %zu caracteres). Tente novamente.\n", tamanho - 1);
            continue;
        }

        trim_espacos(buffer);
        if (buffer[0] != '\0') {
            return true;
        }
        printf("O campo nao pode ficar vazio. Tente novamente.\n");
    }
}

static bool ler_tipo_instalacao(TipoInstalacao *tipo) {
    printf("Tipos de instalacao:\n");
    printf("  1. Residencial\n");
    printf("  2. Comercial\n");
    printf("  3. Industrial\n");
    printf("  4. Servico essencial\n");

    int op = 0;
    if (!ler_opcao_intervalo("Escolha o tipo (1-4): ", 1, 4, &op)) {
        return false;
    }
    *tipo = (TipoInstalacao)op;
    return true;
}

static bool ler_tipo_equipe(TipoEquipe *tipo) {
    printf("Tipos de equipe:\n");
    printf("  1. Linha viva (rede energizada / situacoes de risco)\n");
    printf("  2. Rede (reparos comuns)\n");

    int op = 0;
    if (!ler_opcao_intervalo("Escolha o tipo (1-2): ", 1, 2, &op)) {
        return false;
    }
    *tipo = (TipoEquipe)op;
    return true;
}

static bool ler_tipo_chamado(TipoChamado *tipo) {
    printf("Tipos de chamado:\n");
    printf("  1. Fio caido\n");
    printf("  2. Poste danificado\n");
    printf("  3. Transformador com defeito\n");
    printf("  4. Falta de energia\n");

    int op = 0;
    if (!ler_opcao_intervalo("Escolha o tipo (1-4): ", 1, 4, &op)) {
        return false;
    }
    *tipo = (TipoChamado)op;
    return true;
}

/* ============================================================================
 * CARREGAMENTO DE DADOS FICTÍCIOS A PARTIR DE ARQUIVO
 * Formato suportado (uma instrucao por linha, '#' inicia comentario):
 *   INST;<uc>;<nome_titular>;<tipo(1-4)>
 *   EQUIPE;<nome>;<tipo(1-2)>
 *   CHAMADO;<uc>;<tipo(1-4)>
 *   DESPACHAR
 *   ENCERRAR;<nome_equipe>
 *   CANCELAR;<uc>
 * ============================================================================ */

static char *proximo_campo(char **cursor, char delim) {
    if (cursor == NULL || *cursor == NULL) {
        return NULL;
    }

    char *campo = *cursor;
    char *sep = strchr(campo, delim);
    if (sep != NULL) {
        *sep = '\0';
        *cursor = sep + 1;
    } else {
        *cursor = NULL;
    }
    return campo;
}

static void registrar_aviso_arquivo(int num_linha, const char *motivo, int *ignoradas, int *avisos_exibidos) {
    (*ignoradas)++;
    if (*avisos_exibidos < MAX_AVISOS_ARQUIVO) {
        printf("Aviso (linha %d): %s\n", num_linha, motivo);
        (*avisos_exibidos)++;
    }
}

static void carregar_arquivo_dados(CentralDespacho *central, const char *caminho) {
    FILE *fp = fopen(caminho, "r");
    if (fp == NULL) {
        printf("Nao foi possivel abrir o arquivo \"%s\".\n", caminho);
        return;
    }

    char linha[512];
    int inst_ok = 0;
    int eq_ok = 0;
    int ch_ok = 0;
    int ch_esc = 0;
    int desp_ok = 0;
    int enc_ok = 0;
    int canc_ok = 0;
    int ignoradas = 0;
    int avisos_exibidos = 0;
    int num_linha = 0;

    while (fgets(linha, sizeof(linha), fp) != NULL) {
        num_linha++;

        size_t len = strlen(linha);
        bool terminou_linha = (len > 0 && linha[len - 1] == '\n');
        bool descartou_conteudo = false;

        if (!terminou_linha && !feof(fp)) {
            int ch;
            while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
                if (ch != '\r') {
                    descartou_conteudo = true;
                }
            }
        }

        while (len > 0 && (linha[len - 1] == '\n' || linha[len - 1] == '\r')) {
            linha[len - 1] = '\0';
            len--;
        }

        /* Remove BOM UTF-8 caso o arquivo tenha sido salvo com BOM no Windows */
        if (num_linha == 1 && len >= 3 &&
            (unsigned char)linha[0] == 0xEF &&
            (unsigned char)linha[1] == 0xBB &&
            (unsigned char)linha[2] == 0xBF) {
            memmove(linha, linha + 3, len - 2);
            len -= 3;
        }

        char *p = linha;
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }

        if (*p == '#') {
            continue;
        }
        if (*p == '\0' && !descartou_conteudo) {
            continue;
        }
        if (descartou_conteudo) {
            registrar_aviso_arquivo(num_linha, "Linha excede o tamanho maximo suportado.", &ignoradas, &avisos_exibidos);
            continue;
        }

        char *cmd = proximo_campo(&p, ';');
        if (cmd == NULL) {
            continue;
        }
        trim_espacos(cmd);

        if (strcmp(cmd, "INST") == 0) {
            char *s_uc = proximo_campo(&p, ';');
            char *nome = proximo_campo(&p, ';');
            char *s_tipo = proximo_campo(&p, ';');
            int uc = 0;
            int tipo_int = 0;

            if (s_uc == NULL || nome == NULL || s_tipo == NULL || p != NULL ||
                !parse_inteiro_estrito(s_uc, &uc) || !parse_inteiro_estrito(s_tipo, &tipo_int)) {
                registrar_aviso_arquivo(num_linha, "Formato invalido para INST.", &ignoradas, &avisos_exibidos);
                continue;
            }
            trim_espacos(nome);

            CodigoRetorno ret = central_cadastrar_instalacao(central, uc, nome, (TipoInstalacao)tipo_int);
            if (ret == RET_OK) {
                inst_ok++;
            } else {
                registrar_aviso_arquivo(num_linha, codigo_retorno_para_str(ret), &ignoradas, &avisos_exibidos);
            }
        } else if (strcmp(cmd, "EQUIPE") == 0) {
            char *nome = proximo_campo(&p, ';');
            char *s_tipo = proximo_campo(&p, ';');
            int tipo_int = 0;

            if (nome == NULL || s_tipo == NULL || p != NULL || !parse_inteiro_estrito(s_tipo, &tipo_int)) {
                registrar_aviso_arquivo(num_linha, "Formato invalido para EQUIPE.", &ignoradas, &avisos_exibidos);
                continue;
            }
            trim_espacos(nome);

            CodigoRetorno ret = central_cadastrar_equipe(central, nome, (TipoEquipe)tipo_int);
            if (ret == RET_OK) {
                eq_ok++;
            } else {
                registrar_aviso_arquivo(num_linha, codigo_retorno_para_str(ret), &ignoradas, &avisos_exibidos);
            }
        } else if (strcmp(cmd, "CHAMADO") == 0) {
            char *s_uc = proximo_campo(&p, ';');
            char *s_tipo = proximo_campo(&p, ';');
            int uc = 0;
            int tipo_int = 0;

            if (s_uc == NULL || s_tipo == NULL || p != NULL ||
                !parse_inteiro_estrito(s_uc, &uc) || !parse_inteiro_estrito(s_tipo, &tipo_int)) {
                registrar_aviso_arquivo(num_linha, "Formato invalido para CHAMADO.", &ignoradas, &avisos_exibidos);
                continue;
            }

            CodigoRetorno ret = central_abrir_chamado(central, uc, (TipoChamado)tipo_int);
            if (ret == RET_OK) {
                ch_ok++;
            } else if (ret == RET_CHAMADO_ESCALADO) {
                ch_esc++;
            } else {
                registrar_aviso_arquivo(num_linha, codigo_retorno_para_str(ret), &ignoradas, &avisos_exibidos);
            }
        } else if (strcmp(cmd, "DESPACHAR") == 0) {
            if (p != NULL) {
                registrar_aviso_arquivo(num_linha, "Campos extras nao esperados em DESPACHAR.", &ignoradas, &avisos_exibidos);
                continue;
            }
            CodigoRetorno ret = central_despachar_proximo_chamado(central);
            if (ret == RET_OK) {
                desp_ok++;
            } else {
                registrar_aviso_arquivo(num_linha, codigo_retorno_para_str(ret), &ignoradas, &avisos_exibidos);
            }
        } else if (strcmp(cmd, "ENCERRAR") == 0) {
            char *nome = proximo_campo(&p, ';');
            if (nome == NULL || p != NULL) {
                registrar_aviso_arquivo(num_linha, "Formato invalido para ENCERRAR.", &ignoradas, &avisos_exibidos);
                continue;
            }
            trim_espacos(nome);

            CodigoRetorno ret = central_encerrar_atendimento(central, nome);
            if (ret == RET_OK) {
                enc_ok++;
            } else {
                registrar_aviso_arquivo(num_linha, codigo_retorno_para_str(ret), &ignoradas, &avisos_exibidos);
            }
        } else if (strcmp(cmd, "CANCELAR") == 0) {
            char *s_uc = proximo_campo(&p, ';');
            int uc = 0;
            if (s_uc == NULL || p != NULL || !parse_inteiro_estrito(s_uc, &uc)) {
                registrar_aviso_arquivo(num_linha, "Formato invalido para CANCELAR.", &ignoradas, &avisos_exibidos);
                continue;
            }

            CodigoRetorno ret = central_cancelar_chamado(central, uc);
            if (ret == RET_OK) {
                canc_ok++;
            } else {
                registrar_aviso_arquivo(num_linha, codigo_retorno_para_str(ret), &ignoradas, &avisos_exibidos);
            }
        } else {
            registrar_aviso_arquivo(num_linha, "Comando desconhecido.", &ignoradas, &avisos_exibidos);
        }
    }

    fclose(fp);

    if (ignoradas > avisos_exibidos) {
        printf("(... mais %d aviso(s) omitido(s))\n", ignoradas - avisos_exibidos);
    }

    printf("\n=== Resumo da Carga de \"%s\" ===\n", caminho);
    printf("Instalacoes cadastradas : %d\n", inst_ok);
    printf("Equipes cadastradas     : %d\n", eq_ok);
    printf("Chamados abertos        : %d\n", ch_ok);
    if (ch_esc > 0) {
        printf("Chamados escalados      : %d\n", ch_esc);
    }
    printf("Despachos realizados    : %d\n", desp_ok);
    printf("Atendimentos encerrados : %d\n", enc_ok);
    printf("Chamados cancelados     : %d\n", canc_ok);
    if (ignoradas > 0) {
        printf("Linhas ignoradas/erros  : %d\n", ignoradas);
    }
}

/* ============================================================================
 * SUBMENUS DOS 4 MÓDULOS
 * ============================================================================ */

static void menu_instalacoes(CentralDespacho *central) {
    int op = -1;

    while (1) {
        printf("\n--- MODULO 1: REGISTRO DE INSTALACOES (AVL) ---\n");
        printf("1. Cadastrar instalacao\n");
        printf("2. Consultar instalacao pela UC\n");
        printf("3. Atualizar informacoes da instalacao\n");
        printf("4. Remover instalacao\n");
        printf("5. Listar todas as instalacoes\n");
        printf("6. Listar instalacoes sem energia\n");
        printf("7. Contar instalacoes sem energia\n");
        printf("8. Listar instalacoes por tipo\n");
        printf("0. Voltar ao menu principal\n");

        if (!ler_opcao_intervalo("Escolha uma opcao: ", 0, 8, &op) || op == 0) {
            return;
        }

        switch (op) {
            case 1: {
                int uc = 0;
                char titular[MAX_NOME];
                TipoInstalacao tipo;

                if (!ler_inteiro("Numero da UC (> 0): ", &uc) ||
                    !ler_texto_obrigatorio("Nome do titular: ", titular, sizeof(titular)) ||
                    !ler_tipo_instalacao(&tipo)) {
                    return;
                }

                CodigoRetorno ret = central_cadastrar_instalacao(central, uc, titular, tipo);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 2: {
                int uc = 0;
                if (!ler_inteiro("Numero da UC para consultar: ", &uc)) {
                    return;
                }
                Instalacao *inst = central_consultar_instalacao(central, uc);
                if (inst != NULL) {
                    instalacao_imprimir(inst);
                } else {
                    printf("Instalacao com UC %d nao encontrada.\n", uc);
                }
                break;
            }
            case 3: {
                int uc = 0;
                char novo_nome[MAX_NOME];
                TipoInstalacao novo_tipo;

                if (!ler_inteiro("Numero da UC para atualizar: ", &uc) ||
                    !ler_texto_obrigatorio("Novo nome do titular: ", novo_nome, sizeof(novo_nome)) ||
                    !ler_tipo_instalacao(&novo_tipo)) {
                    return;
                }

                CodigoRetorno ret = central_atualizar_instalacao(central, uc, novo_nome, novo_tipo);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 4: {
                int uc = 0;
                if (!ler_inteiro("Numero da UC para remover: ", &uc)) {
                    return;
                }
                CodigoRetorno ret = central_remover_instalacao(central, uc);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 5:
                avl_listar_todas(central->instalacoes);
                break;
            case 6:
                central_listar_instalacoes_sem_energia(central);
                break;
            case 7:
                printf("Instalacoes sem energia: %d\n", central_contar_instalacoes_sem_energia(central));
                break;
            case 8: {
                TipoInstalacao tipo;
                if (!ler_tipo_instalacao(&tipo)) {
                    return;
                }
                central_listar_instalacoes_por_tipo(central, tipo);
                break;
            }
            default:
                break;
        }
    }
}

static void menu_chamados(CentralDespacho *central) {
    int op = -1;

    while (1) {
        printf("\n--- MODULO 2: CENTRAL DE CHAMADOS (FASE DE ABERTURA) ---\n");
        printf("1. Abrir chamado (receber ligacao de cliente)\n");
        printf("2. Cancelar chamado\n");
        printf("3. Consultar proximo chamado a ser atendido\n");
        printf("4. Listar chamados pendentes\n");
        printf("0. Voltar ao menu principal\n");

        if (!ler_opcao_intervalo("Escolha uma opcao: ", 0, 4, &op) || op == 0) {
            return;
        }

        switch (op) {
            case 1: {
                int uc = 0;
                TipoChamado tipo;

                if (!ler_inteiro("Numero da UC da instalacao: ", &uc) ||
                    !ler_tipo_chamado(&tipo)) {
                    return;
                }

                CodigoRetorno ret = central_abrir_chamado(central, uc, tipo);
                if (ret == RET_CHAMADO_DUPLICADO) {
                    Equipe *eq = central_consultar_equipe_por_instalacao(central, uc);
                    if (tipo == CHAMADO_FIO_CAIDO && eq != NULL) {
                        printf("Aviso: a UC %d ja esta em atendimento pela equipe \"%s\" (%s).\n",
                               uc, eq->nome, tipo_equipe_para_str(eq->tipo));
                        if (eq->tipo != EQUIPE_LINHA_VIVA) {
                            printf("Como a equipe em campo nao e Linha viva, cancele o chamado atual e abra um novo se necessario.\n");
                        }
                    } else {
                        printf("Aviso ao cliente: ja existe uma solicitacao aberta para a UC %d.\n", uc);
                    }
                } else {
                    printf("%s\n", codigo_retorno_para_str(ret));
                }
                break;
            }
            case 2: {
                int uc = 0;
                if (!ler_inteiro("Numero da UC do chamado a cancelar: ", &uc)) {
                    return;
                }
                CodigoRetorno ret = central_cancelar_chamado(central, uc);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 3: {
                Chamado *prox = central_consultar_proximo_chamado(central);
                if (prox != NULL) {
                    printf("Proximo chamado a ser atendido:\n");
                    chamado_imprimir(prox);
                } else {
                    printf("Nao ha chamados pendentes na central.\n");
                }
                break;
            }
            case 4:
                central_listar_chamados_pendentes(central);
                break;
            default:
                break;
        }
    }
}

static void menu_equipes(CentralDespacho *central) {
    int op = -1;

    while (1) {
        printf("\n--- MODULO 3: EQUIPES E DESPACHO (FASE DE ATENDIMENTO) ---\n");
        printf("1. Cadastrar equipe\n");
        printf("2. Despachar proximo chamado\n");
        printf("3. Encerrar atendimento de uma equipe\n");
        printf("4. Consultar equipe pelo nome\n");
        printf("5. Consultar qual equipe atende uma instalacao (UC)\n");
        printf("6. Listar todas as equipes\n");
        printf("7. Listar equipes disponiveis\n");
        printf("8. Listar equipes em atendimento e seus chamados\n");
        printf("0. Voltar ao menu principal\n");

        if (!ler_opcao_intervalo("Escolha uma opcao: ", 0, 8, &op) || op == 0) {
            return;
        }

        switch (op) {
            case 1: {
                char nome[MAX_NOME];
                TipoEquipe tipo;

                if (!ler_texto_obrigatorio("Nome unico da equipe (ex.: Equipe 07): ", nome, sizeof(nome)) ||
                    !ler_tipo_equipe(&tipo)) {
                    return;
                }

                CodigoRetorno ret = central_cadastrar_equipe(central, nome, tipo);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 2: {
                Chamado *prox = central_consultar_proximo_chamado(central);
                CodigoRetorno ret = central_despachar_proximo_chamado(central);
                if (ret == RET_OK && prox != NULL) {
                    printf("Chamado despachado com sucesso:\n");
                    chamado_imprimir(prox);
                } else {
                    printf("%s\n", codigo_retorno_para_str(ret));
                }
                break;
            }
            case 3: {
                char nome[MAX_NOME];
                if (!ler_texto_obrigatorio("Nome da equipe que encerrou o atendimento: ", nome, sizeof(nome))) {
                    return;
                }
                CodigoRetorno ret = central_encerrar_atendimento(central, nome);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 4: {
                char nome[MAX_NOME];
                if (!ler_texto_obrigatorio("Nome da equipe para consultar: ", nome, sizeof(nome))) {
                    return;
                }
                Equipe *eq = central_consultar_equipe(central, nome);
                if (eq != NULL) {
                    equipe_imprimir(eq);
                } else {
                    printf("Equipe \"%s\" nao encontrada.\n", nome);
                }
                break;
            }
            case 5: {
                int uc = 0;
                if (!ler_inteiro("Numero da UC da instalacao: ", &uc)) {
                    return;
                }
                Equipe *eq = central_consultar_equipe_por_instalacao(central, uc);
                if (eq != NULL) {
                    equipe_imprimir(eq);
                } else {
                    printf("Nenhuma equipe esta atendendo a UC %d no momento.\n", uc);
                }
                break;
            }
            case 6:
                central_listar_todas_equipes(central);
                break;
            case 7:
                central_listar_equipes_disponiveis(central);
                break;
            case 8:
                central_listar_equipes_em_atendimento(central);
                break;
            default:
                break;
        }
    }
}

static void menu_historico(CentralDespacho *central) {
    int op = -1;

    while (1) {
        printf("\n--- MODULO 4: ENCERRAMENTO E HISTORICO ---\n");
        printf("1. Encerrar atendimento\n");
        printf("2. Navegar pelo historico (5 chamados por pagina)\n");
        printf("3. Consultar chamados atendidos por uma equipe\n");
        printf("4. Consultar chamados de uma instalacao (UC)\n");
        printf("5. Consultar chamados cancelados\n");
        printf("6. Consultar chamados por tipo\n");
        printf("0. Voltar ao menu principal\n");

        if (!ler_opcao_intervalo("Escolha uma opcao: ", 0, 6, &op) || op == 0) {
            return;
        }

        switch (op) {
            case 1: {
                char nome[MAX_NOME];
                if (!ler_texto_obrigatorio("Nome da equipe que encerrou o atendimento: ", nome, sizeof(nome))) {
                    return;
                }
                CodigoRetorno ret = central_encerrar_atendimento(central, nome);
                printf("%s\n", codigo_retorno_para_str(ret));
                break;
            }
            case 2:
                central_navegar_historico(central);
                break;
            case 3: {
                char nome[MAX_NOME];
                if (!ler_texto_obrigatorio("Nome da equipe: ", nome, sizeof(nome))) {
                    return;
                }
                central_historico_por_equipe(central, nome);
                break;
            }
            case 4: {
                int uc = 0;
                if (!ler_inteiro("Numero da UC: ", &uc)) {
                    return;
                }
                central_historico_por_instalacao(central, uc);
                break;
            }
            case 5:
                central_historico_cancelados(central);
                break;
            case 6: {
                TipoChamado tipo;
                if (!ler_tipo_chamado(&tipo)) {
                    return;
                }
                central_historico_por_tipo(central, tipo);
                break;
            }
            default:
                break;
        }
    }
}

/* ============================================================================
 * MENU PRINCIPAL
 * ============================================================================ */

static void exibir_painel_resumo(const CentralDespacho *central) {
    int equipes_disp = central->equipes_linha_viva->tamanho + central->equipes_rede->tamanho;
    printf("\n============================================================\n");
    printf("  OPERACAO TEMPORAL - CENTRAL DE DESPACHO DA REDE ELETRICA\n");
    printf("============================================================\n");
    printf("Instalacoes: %d (Sem energia: %d) | Chamados pendentes: %d\n",
           central->instalacoes->total,
           central_contar_instalacoes_sem_energia(central),
           central->chamados->total);
    printf("Equipes disponiveis: %d (LV: %d, Rede: %d) | Em atendimento: %d | Historico: %d\n",
           equipes_disp,
           central->equipes_linha_viva->tamanho,
           central->equipes_rede->tamanho,
           central->equipes_atendendo->tamanho,
           central->historico->tamanho);
    printf("------------------------------------------------------------\n");
}

int main(int argc, char *argv[]) {
    CentralDespacho *central = central_criar();
    if (central == NULL) {
        fprintf(stderr, "Erro fatal: nao foi possivel inicializar a Central de Despacho.\n");
        return EXIT_FAILURE;
    }

    /* Permite passar um arquivo de dados ficticios como argumento na linha de comando */
    if (argc >= 2) {
        carregar_arquivo_dados(central, argv[1]);
    }

    int op = -1;
    while (1) {
        exibir_painel_resumo(central);
        printf("1. Modulo 1 - Registro de Instalacoes\n");
        printf("2. Modulo 2 - Central de Chamados (Fase de Abertura)\n");
        printf("3. Modulo 3 - Equipes e Despacho (Fase de Atendimento)\n");
        printf("4. Modulo 4 - Encerramento e Historico\n");
        printf("5. Carregar dados ficticios de arquivo\n");
        printf("0. Sair\n");

        if (!ler_opcao_intervalo("Escolha uma opcao: ", 0, 5, &op) || op == 0) {
            break;
        }

        switch (op) {
            case 1:
                menu_instalacoes(central);
                break;
            case 2:
                menu_chamados(central);
                break;
            case 3:
                menu_equipes(central);
                break;
            case 4:
                menu_historico(central);
                break;
            case 5: {
                char caminho[256];
                if (!ler_texto_obrigatorio("Caminho do arquivo de dados: ", caminho, sizeof(caminho))) {
                    central_destruir(central);
                    return EXIT_SUCCESS;
                }
                carregar_arquivo_dados(central, caminho);
                break;
            }
            default:
                break;
        }
    }

    printf("Encerrando a Central de Despacho e liberando memoria...\n");
    central_destruir(central);
    return EXIT_SUCCESS;
}
