#include "OpTemporal.h"

#include <stdio.h>
#include <stdlib.h>

static FilaEquipes *obter_fila_por_tipo(CentralDespacho *central, TipoEquipe tipo) {
    if (central == NULL) {
        return NULL;
    }
    if (tipo == EQUIPE_LINHA_VIVA) {
        return central->equipes_linha_viva;
    }
    if (tipo == EQUIPE_REDE) {
        return central->equipes_rede;
    }
    return NULL;
}

/* Ciclo de vida */

CentralDespacho *central_criar(void) {
    CentralDespacho *central = (CentralDespacho *)malloc(sizeof(CentralDespacho));
    if (central == NULL) {
        return NULL;
    }

    central->instalacoes = avl_criar();
    central->chamados = fp_chamados_criar();
    central->equipes_linha_viva = fila_equipes_criar();
    central->equipes_rede = fila_equipes_criar();
    central->equipes_atendendo = lista_equipes_criar();
    central->historico = historico_criar();

    if (central->instalacoes == NULL || central->chamados == NULL ||
        central->equipes_linha_viva == NULL || central->equipes_rede == NULL ||
        central->equipes_atendendo == NULL || central->historico == NULL) {
        central_destruir(central);
        return NULL;
    }
    return central;
}

void central_destruir(CentralDespacho *central) {
    if (central == NULL) {
        return;
    }
    avl_destruir(central->instalacoes);
    fp_chamados_destruir(central->chamados);
    fila_equipes_destruir(central->equipes_linha_viva);
    fila_equipes_destruir(central->equipes_rede);
    lista_equipes_destruir(central->equipes_atendendo);
    historico_destruir(central->historico);
    free(central);
}

/* Modulo 1: Instalacoes */

CodigoRetorno central_cadastrar_instalacao(CentralDespacho *central, int uc, const char *nome_titular, TipoInstalacao tipo) {
    if (central == NULL || uc <= 0 || !texto_valido_limite(nome_titular, MAX_NOME) ||
        tipo < INST_RESIDENCIAL || tipo > INST_SERVICO_ESSENCIAL) {
        return RET_PARAMETRO_INVALIDO;
    }

    Instalacao *inst = instalacao_criar(uc, nome_titular, tipo);
    if (inst == NULL) {
        return RET_ERRO_MEMORIA;
    }

    CodigoRetorno ret = avl_inserir(central->instalacoes, inst);
    if (ret != RET_OK) {
        free(inst);
    }
    return ret;
}

CodigoRetorno central_atualizar_instalacao(CentralDespacho *central, int uc, const char *novo_nome, TipoInstalacao novo_tipo) {
    if (central == NULL || uc <= 0 || !texto_valido_limite(novo_nome, MAX_NOME) ||
        novo_tipo < INST_RESIDENCIAL || novo_tipo > INST_SERVICO_ESSENCIAL) {
        return RET_PARAMETRO_INVALIDO;
    }

    Instalacao *inst = avl_buscar(central->instalacoes, uc);
    if (inst == NULL) {
        return RET_NAO_ENCONTRADO;
    }

    TipoInstalacao tipo_anterior = inst->tipo;
    snprintf(inst->nome_titular, MAX_NOME, "%s", novo_nome);
    inst->tipo = novo_tipo;

    if (inst->status == INST_SEM_ENERGIA && tipo_anterior != novo_tipo) {
        NoChamado *pendente = fp_chamados_buscar_por_uc(central->chamados, uc);
        if (pendente != NULL && pendente->chamado != NULL) {
            FaixaUrgencia nova_urgencia = chamado_calcular_urgencia(pendente->chamado->tipo, novo_tipo);
            if (nova_urgencia != pendente->chamado->urgencia) {
                fp_chamados_reclassificar_por_uc(central->chamados, uc, nova_urgencia);
            }
        }
    }
    return RET_OK;
}

CodigoRetorno central_remover_instalacao(CentralDespacho *central, int uc) {
    if (central == NULL || uc <= 0) {
        return RET_PARAMETRO_INVALIDO;
    }
    return avl_remover(central->instalacoes, uc);
}

Instalacao *central_consultar_instalacao(const CentralDespacho *central, int uc) {
    return (central != NULL) ? avl_buscar(central->instalacoes, uc) : NULL;
}

void central_listar_todas_instalacoes(const CentralDespacho *central) {
    if (central != NULL) {
        avl_listar_todas(central->instalacoes);
    }
}

void central_listar_instalacoes_sem_energia(const CentralDespacho *central) {
    if (central != NULL) {
        avl_listar_sem_energia(central->instalacoes);
    }
}

int central_contar_instalacoes_sem_energia(const CentralDespacho *central) {
    return (central != NULL) ? avl_contar_sem_energia(central->instalacoes) : 0;
}

void central_listar_instalacoes_por_tipo(const CentralDespacho *central, TipoInstalacao tipo) {
    if (central != NULL) {
        avl_listar_por_tipo(central->instalacoes, tipo);
    }
}

/* Modulo 2: Chamados */

CodigoRetorno central_abrir_chamado(CentralDespacho *central, int uc, TipoChamado tipo) {
    if (central == NULL || uc <= 0 || tipo < CHAMADO_FIO_CAIDO || tipo > CHAMADO_FALTA_ENERGIA) {
        return RET_PARAMETRO_INVALIDO;
    }

    Instalacao *inst = avl_buscar(central->instalacoes, uc);
    if (inst == NULL) {
        return RET_NAO_ENCONTRADO;
    }

    /* Impede duplicata em O(1) via status e escala chamado pendente para Fio caido */
    if (inst->status == INST_SEM_ENERGIA) {
        if (tipo == CHAMADO_FIO_CAIDO) {
            NoChamado *pendente = fp_chamados_buscar_por_uc(central->chamados, uc);
            if (pendente != NULL && pendente->chamado != NULL &&
                pendente->chamado->tipo != CHAMADO_FIO_CAIDO) {
                pendente->chamado->tipo = CHAMADO_FIO_CAIDO;
                fp_chamados_reclassificar_por_uc(central->chamados, uc, URGENCIA_RISCO_VIDA);
                return RET_CHAMADO_ESCALADO;
            }
        }
        return RET_CHAMADO_DUPLICADO;
    }

    FaixaUrgencia urgencia = chamado_calcular_urgencia(tipo, inst->tipo);
    Chamado *chamado = chamado_criar(uc, tipo, urgencia);
    if (chamado == NULL) {
        return RET_ERRO_MEMORIA;
    }

    NoChamado *no = no_chamado_criar(chamado);
    if (no == NULL) {
        free(chamado);
        return RET_ERRO_MEMORIA;
    }

    CodigoRetorno ret = fp_chamados_inserir(central->chamados, no);
    if (ret != RET_OK) {
        free(chamado);
        free(no);
        return ret;
    }

    avl_definir_status(central->instalacoes, inst, INST_SEM_ENERGIA);
    return RET_OK;
}

CodigoRetorno central_cancelar_chamado(CentralDespacho *central, int uc) {
    if (central == NULL || uc <= 0) {
        return RET_PARAMETRO_INVALIDO;
    }

    Instalacao *inst = avl_buscar(central->instalacoes, uc);
    if (inst == NULL || inst->status != INST_SEM_ENERGIA) {
        return RET_NAO_ENCONTRADO;
    }

    NoChamado *no_chamado = fp_chamados_remover_por_uc(central->chamados, uc);
    if (no_chamado == NULL) {
        NoEquipe *no_equipe = lista_equipes_remover_por_uc(central->equipes_atendendo, uc);
        if (no_equipe == NULL) {
            return RET_NAO_ENCONTRADO;
        }

        no_chamado = no_equipe->equipe->chamado_atual;
        no_equipe->equipe->chamado_atual = NULL;
        no_equipe->equipe->status = EQUIPE_DISPONIVEL;

        /* Devolve o mesmo no da equipe ao fim da fila FIFO de origem */
        fila_equipes_enfileirar(obter_fila_por_tipo(central, no_equipe->equipe->tipo), no_equipe);
    }

    if (no_chamado != NULL && no_chamado->chamado != NULL) {
        no_chamado->chamado->status = CHAMADO_CANCELADO;
        historico_enfileirar(central->historico, no_chamado);
    } else if (no_chamado != NULL) {
        free(no_chamado);
    }

    avl_definir_status(central->instalacoes, inst, INST_COM_ENERGIA);
    return RET_OK;
}

Chamado *central_consultar_proximo_chamado(const CentralDespacho *central) {
    if (central == NULL) {
        return NULL;
    }
    NoChamado *proximo = fp_chamados_consultar_proximo(central->chamados);
    return (proximo != NULL) ? proximo->chamado : NULL;
}

void central_listar_chamados_pendentes(const CentralDespacho *central) {
    if (central != NULL) {
        fp_chamados_listar_pendentes(central->chamados);
    }
}

/* Modulo 3: Equipes e Despacho */

CodigoRetorno central_cadastrar_equipe(CentralDespacho *central, const char *nome, TipoEquipe tipo) {
    if (central == NULL || !texto_valido_limite(nome, MAX_NOME) ||
        (tipo != EQUIPE_LINHA_VIVA && tipo != EQUIPE_REDE)) {
        return RET_PARAMETRO_INVALIDO;
    }
    if (central_consultar_equipe(central, nome) != NULL) {
        return RET_JA_EXISTE;
    }

    Equipe *equipe = equipe_criar(nome, tipo);
    if (equipe == NULL) {
        return RET_ERRO_MEMORIA;
    }
    NoEquipe *no = no_equipe_criar(equipe);
    if (no == NULL) {
        free(equipe);
        return RET_ERRO_MEMORIA;
    }

    fila_equipes_enfileirar(obter_fila_por_tipo(central, tipo), no);
    return RET_OK;
}

Equipe *central_consultar_equipe(const CentralDespacho *central, const char *nome) {
    if (central == NULL || !texto_valido_limite(nome, MAX_NOME)) {
        return NULL;
    }

    NoEquipe *no = fila_equipes_buscar_por_nome(central->equipes_linha_viva, nome);
    if (no == NULL) {
        no = fila_equipes_buscar_por_nome(central->equipes_rede, nome);
    }
    if (no == NULL) {
        no = lista_equipes_buscar_por_nome(central->equipes_atendendo, nome);
    }
    return (no != NULL) ? no->equipe : NULL;
}

Equipe *central_consultar_equipe_por_instalacao(const CentralDespacho *central, int uc) {
    if (central == NULL || uc <= 0) {
        return NULL;
    }
    NoEquipe *no = lista_equipes_buscar_por_uc(central->equipes_atendendo, uc);
    return (no != NULL) ? no->equipe : NULL;
}

void central_listar_equipes_disponiveis(const CentralDespacho *central) {
    if (central == NULL) {
        return;
    }
    printf("\n--- Equipes Disponiveis (Linha Viva) ---\n");
    fila_equipes_listar(central->equipes_linha_viva);
    printf("\n--- Equipes Disponiveis (Rede) ---\n");
    fila_equipes_listar(central->equipes_rede);
}

void central_listar_equipes_em_atendimento(const CentralDespacho *central) {
    if (central != NULL) {
        lista_equipes_listar_em_atendimento(central->equipes_atendendo);
    }
}

void central_listar_todas_equipes(const CentralDespacho *central) {
    if (central == NULL) {
        return;
    }
    central_listar_equipes_disponiveis(central);
    printf("\n--- Equipes em Atendimento ---\n");
    central_listar_equipes_em_atendimento(central);
}

CodigoRetorno central_despachar_proximo_chamado(CentralDespacho *central) {
    if (central == NULL) {
        return RET_PARAMETRO_INVALIDO;
    }
    if (fp_chamados_esta_vazia(central->chamados)) {
        return RET_SEM_CHAMADOS;
    }

    NoChamado *proximo = fp_chamados_consultar_proximo(central->chamados);
    if (proximo == NULL || proximo->chamado == NULL) {
        return RET_SEM_CHAMADOS;
    }

    FilaEquipes *fila_adequada = obter_fila_por_tipo(central, chamado_tipo_equipe_necessaria(proximo->chamado->tipo));
    if (fila_equipes_esta_vazia(fila_adequada)) {
        return RET_SEM_EQUIPE_DISPONIVEL;
    }

    /* Move os mesmos nos sem liberar nem realocar memoria */
    NoChamado *no_chamado = fp_chamados_extrair_proximo(central->chamados);
    NoEquipe *no_equipe = fila_equipes_desenfileirar(fila_adequada);

    no_chamado->chamado->status = CHAMADO_EM_ATENDIMENTO;
    snprintf(no_chamado->chamado->nome_equipe, MAX_NOME, "%s", no_equipe->equipe->nome);

    no_equipe->equipe->status = EQUIPE_EM_ATENDIMENTO;
    no_equipe->equipe->chamado_atual = no_chamado;

    lista_equipes_inserir(central->equipes_atendendo, no_equipe);
    return RET_OK;
}

/* Modulo 4: Encerramento e Historico */

CodigoRetorno central_encerrar_atendimento(CentralDespacho *central, const char *nome_equipe) {
    if (central == NULL || !texto_valido_limite(nome_equipe, MAX_NOME)) {
        return RET_PARAMETRO_INVALIDO;
    }

    NoEquipe *no_equipe = lista_equipes_remover_por_nome(central->equipes_atendendo, nome_equipe);
    if (no_equipe == NULL) {
        return RET_NAO_ENCONTRADO;
    }

    NoChamado *no_chamado = no_equipe->equipe->chamado_atual;
    no_equipe->equipe->chamado_atual = NULL;
    no_equipe->equipe->status = EQUIPE_DISPONIVEL;

    /* Devolve o mesmo no da equipe ao fim da fila FIFO de origem */
    fila_equipes_enfileirar(obter_fila_por_tipo(central, no_equipe->equipe->tipo), no_equipe);

    if (no_chamado != NULL && no_chamado->chamado != NULL) {
        no_chamado->chamado->status = CHAMADO_CONCLUIDO;

        Instalacao *inst = avl_buscar(central->instalacoes, no_chamado->chamado->uc_instalacao);
        if (inst != NULL) {
            avl_definir_status(central->instalacoes, inst, INST_COM_ENERGIA);
        }

        /* Move o mesmo no do chamado para o historico */
        historico_enfileirar(central->historico, no_chamado);
    } else if (no_chamado != NULL) {
        free(no_chamado);
    }

    return RET_OK;
}

void central_historico_por_equipe(const CentralDespacho *central, const char *nome_equipe) {
    if (central != NULL) {
        historico_consultar_por_equipe(central->historico, nome_equipe);
    }
}

void central_historico_por_instalacao(const CentralDespacho *central, int uc) {
    if (central != NULL) {
        historico_consultar_por_instalacao(central->historico, uc);
    }
}

void central_historico_cancelados(const CentralDespacho *central) {
    if (central != NULL) {
        historico_consultar_cancelados(central->historico);
    }
}

void central_historico_por_tipo(const CentralDespacho *central, TipoChamado tipo) {
    if (central != NULL) {
        historico_consultar_por_tipo(central->historico, tipo);
    }
}
