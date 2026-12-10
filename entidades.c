#include "OpTemporal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

/* ============================================================================
 * CRIAÇÃO DE ENTIDADES E NÓS REUTILIZÁVEIS
 * ============================================================================ */

bool texto_valido_limite(const char *texto, size_t max_tam) {
    if (texto == NULL || max_tam == 0) {
        return false;
    }

    size_t len = 0;
    bool tem_conteudo = false;
    while (texto[len] != '\0') {
        if (len + 1 >= max_tam) {
            return false;
        }
        if (!isspace((unsigned char)texto[len])) {
            tem_conteudo = true;
        }
        len++;
    }

    return tem_conteudo;
}

Instalacao *instalacao_criar(int uc, const char *nome_titular, TipoInstalacao tipo) {
    if (uc <= 0 || !texto_valido_limite(nome_titular, MAX_NOME)) {
        return NULL;
    }
    if (tipo < INST_RESIDENCIAL || tipo > INST_SERVICO_ESSENCIAL) {
        return NULL;
    }

    Instalacao *inst = (Instalacao *)malloc(sizeof(Instalacao));
    if (inst == NULL) {
        return NULL;
    }

    inst->uc = uc;
    snprintf(inst->nome_titular, MAX_NOME, "%s", nome_titular);
    inst->tipo = tipo;
    inst->status = INST_COM_ENERGIA;

    return inst;
}

Chamado *chamado_criar(int uc_instalacao, TipoChamado tipo, FaixaUrgencia urgencia) {
    if (uc_instalacao <= 0) {
        return NULL;
    }
    if (tipo < CHAMADO_FIO_CAIDO || tipo > CHAMADO_FALTA_ENERGIA) {
        return NULL;
    }
    if (urgencia < URGENCIA_RISCO_VIDA || urgencia > URGENCIA_DEMAIS_CASOS) {
        return NULL;
    }

    Chamado *chamado = (Chamado *)malloc(sizeof(Chamado));
    if (chamado == NULL) {
        return NULL;
    }

    chamado->uc_instalacao = uc_instalacao;
    chamado->tipo = tipo;
    chamado->urgencia = urgencia;
    chamado->nome_equipe[0] = '\0';
    chamado->status = CHAMADO_ABERTO;

    return chamado;
}

NoChamado *no_chamado_criar(Chamado *chamado) {
    if (chamado == NULL) {
        return NULL;
    }

    NoChamado *no = (NoChamado *)malloc(sizeof(NoChamado));
    if (no == NULL) {
        return NULL;
    }

    no->chamado = chamado;
    no->ant = NULL;
    no->prox = NULL;

    return no;
}

Equipe *equipe_criar(const char *nome, TipoEquipe tipo) {
    if (!texto_valido_limite(nome, MAX_NOME)) {
        return NULL;
    }
    if (tipo != EQUIPE_LINHA_VIVA && tipo != EQUIPE_REDE) {
        return NULL;
    }

    Equipe *equipe = (Equipe *)malloc(sizeof(Equipe));
    if (equipe == NULL) {
        return NULL;
    }

    snprintf(equipe->nome, MAX_NOME, "%s", nome);
    equipe->tipo = tipo;
    equipe->status = EQUIPE_DISPONIVEL;
    equipe->chamado_atual = NULL;

    return equipe;
}

NoEquipe *no_equipe_criar(Equipe *equipe) {
    if (equipe == NULL) {
        return NULL;
    }

    NoEquipe *no = (NoEquipe *)malloc(sizeof(NoEquipe));
    if (no == NULL) {
        return NULL;
    }

    no->equipe = equipe;
    no->prox = NULL;

    return no;
}

/* ============================================================================
 * REGRAS AUXILIARES DE CHAMADO
 * ============================================================================ */

FaixaUrgencia chamado_calcular_urgencia(TipoChamado tipo_chamado, TipoInstalacao tipo_instalacao) {
    if (tipo_chamado == CHAMADO_FIO_CAIDO) {
        return URGENCIA_RISCO_VIDA;
    }
    if (tipo_instalacao == INST_SERVICO_ESSENCIAL) {
        return URGENCIA_SERVICO_ESSENCIAL;
    }
    return URGENCIA_DEMAIS_CASOS;
}

TipoEquipe chamado_tipo_equipe_necessaria(TipoChamado tipo_chamado) {
    /*
     * Decisão de projeto (documentar no README):
     * - Fio caído e transformador com defeito envolvem rede energizada / alto risco -> Linha viva.
     * - Poste danificado e falta de energia -> reparos comuns de Rede.
     */
    if (tipo_chamado == CHAMADO_FIO_CAIDO || tipo_chamado == CHAMADO_TRANSFORMADOR_DEFEITO) {
        return EQUIPE_LINHA_VIVA;
    }
    return EQUIPE_REDE;
}

/* ============================================================================
 * UTILITÁRIOS DE FORMATAÇÃO E IMPRESSÃO
 * ============================================================================ */

const char *tipo_instalacao_para_str(TipoInstalacao tipo) {
    switch (tipo) {
        case INST_RESIDENCIAL:
            return "Residencial";
        case INST_COMERCIAL:
            return "Comercial";
        case INST_INDUSTRIAL:
            return "Industrial";
        case INST_SERVICO_ESSENCIAL:
            return "Servico essencial";
        default:
            return "Desconhecido";
    }
}

const char *status_instalacao_para_str(StatusInstalacao status) {
    switch (status) {
        case INST_COM_ENERGIA:
            return "Com energia";
        case INST_SEM_ENERGIA:
            return "Sem energia";
        default:
            return "Desconhecido";
    }
}

const char *tipo_equipe_para_str(TipoEquipe tipo) {
    switch (tipo) {
        case EQUIPE_LINHA_VIVA:
            return "Linha viva";
        case EQUIPE_REDE:
            return "Rede";
        default:
            return "Desconhecido";
    }
}

const char *status_equipe_para_str(StatusEquipe status) {
    switch (status) {
        case EQUIPE_DISPONIVEL:
            return "Disponivel";
        case EQUIPE_EM_ATENDIMENTO:
            return "Em atendimento";
        default:
            return "Desconhecido";
    }
}

const char *tipo_chamado_para_str(TipoChamado tipo) {
    switch (tipo) {
        case CHAMADO_FIO_CAIDO:
            return "Fio caido";
        case CHAMADO_POSTE_DANIFICADO:
            return "Poste danificado";
        case CHAMADO_TRANSFORMADOR_DEFEITO:
            return "Transformador com defeito";
        case CHAMADO_FALTA_ENERGIA:
            return "Falta de energia";
        default:
            return "Desconhecido";
    }
}

const char *urgencia_para_str(FaixaUrgencia urgencia) {
    switch (urgencia) {
        case URGENCIA_RISCO_VIDA:
            return "1 - Risco a vida";
        case URGENCIA_SERVICO_ESSENCIAL:
            return "2 - Servico essencial";
        case URGENCIA_DEMAIS_CASOS:
            return "3 - Demais casos";
        default:
            return "Desconhecida";
    }
}

const char *status_chamado_para_str(StatusChamado status) {
    switch (status) {
        case CHAMADO_ABERTO:
            return "Aberto";
        case CHAMADO_EM_ATENDIMENTO:
            return "Em atendimento";
        case CHAMADO_CONCLUIDO:
            return "Concluido";
        case CHAMADO_CANCELADO:
            return "Cancelado";
        default:
            return "Desconhecido";
    }
}

const char *codigo_retorno_para_str(CodigoRetorno codigo) {
    switch (codigo) {
        case RET_OK:
            return "Operacao realizada com sucesso.";
        case RET_ERRO_MEMORIA:
            return "Erro ao alocar memoria.";
        case RET_PARAMETRO_INVALIDO:
            return "Parametro invalido.";
        case RET_NAO_ENCONTRADO:
            return "Registro nao encontrado.";
        case RET_JA_EXISTE:
            return "Registro ja cadastrado.";
        case RET_CHAMADO_DUPLICADO:
            return "Ja existe um chamado ativo para esta instalacao.";
        case RET_CHAMADO_ESCALADO:
            return "Chamado pendente existente foi atualizado para Fio caido (Risco a vida).";
        case RET_SEM_CHAMADOS:
            return "Nao ha chamados pendentes na central.";
        case RET_SEM_EQUIPE_DISPONIVEL:
            return "Nao ha equipe adequada disponivel no momento.";
        case RET_INSTALACAO_COM_CHAMADO_ATIVO:
            return "Nao e possivel remover instalacao com chamado ativo.";
        default:
            return "Codigo de retorno desconhecido.";
    }
}

void instalacao_imprimir(const Instalacao *instalacao) {
    if (instalacao == NULL) {
        return;
    }
    printf("UC: %d | Titular: %s | Tipo: %s | Status: %s\n",
           instalacao->uc,
           instalacao->nome_titular,
           tipo_instalacao_para_str(instalacao->tipo),
           status_instalacao_para_str(instalacao->status));
}

void equipe_imprimir(const Equipe *equipe) {
    if (equipe == NULL) {
        return;
    }
    printf("Equipe: %s | Tipo: %s | Status: %s",
           equipe->nome,
           tipo_equipe_para_str(equipe->tipo),
           status_equipe_para_str(equipe->status));
    if (equipe->chamado_atual != NULL && equipe->chamado_atual->chamado != NULL) {
        printf(" | Atendendo UC: %d (%s)",
               equipe->chamado_atual->chamado->uc_instalacao,
               tipo_chamado_para_str(equipe->chamado_atual->chamado->tipo));
    }
    printf("\n");
}

void chamado_imprimir(const Chamado *chamado) {
    if (chamado == NULL) {
        return;
    }
    printf("UC: %d | Tipo: %s | Urgencia: %s | Status: %s | Equipe: %s\n",
           chamado->uc_instalacao,
           tipo_chamado_para_str(chamado->tipo),
           urgencia_para_str(chamado->urgencia),
           status_chamado_para_str(chamado->status),
           chamado->nome_equipe[0] != '\0' ? chamado->nome_equipe : "(nao despachado)");
}
