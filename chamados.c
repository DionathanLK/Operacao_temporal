#include "OpTemporal.h"

#include <stdio.h>
#include <stdlib.h>

/* ============================================================================
 * OPERAÇÕES DE UMA FILA FIFO INDIVIDUAL DE CHAMADOS
 * ============================================================================ */

FilaChamados *fila_chamados_criar(void) {
    FilaChamados *fila = (FilaChamados *)malloc(sizeof(FilaChamados));
    if (fila == NULL) {
        return NULL;
    }
    fila->inicio = NULL;
    fila->fim = NULL;
    fila->tamanho = 0;
    return fila;
}

void fila_chamados_destruir(FilaChamados *fila) {
    if (fila == NULL) {
        return;
    }

    NoChamado *atual = fila->inicio;
    while (atual != NULL) {
        NoChamado *proximo = atual->prox;
        free(atual->chamado);
        free(atual);
        atual = proximo;
    }

    free(fila);
}

bool fila_chamados_esta_vazia(const FilaChamados *fila) {
    return (fila == NULL || fila->inicio == NULL);
}

void fila_chamados_enfileirar(FilaChamados *fila, NoChamado *no) {
    if (fila == NULL || no == NULL) {
        return;
    }

    no->ant = fila->fim;
    no->prox = NULL;

    if (fila->fim == NULL) {
        fila->inicio = no;
    } else {
        fila->fim->prox = no;
    }

    fila->fim = no;
    fila->tamanho++;
}

NoChamado *fila_chamados_desenfileirar(FilaChamados *fila) {
    if (fila_chamados_esta_vazia(fila)) {
        return NULL;
    }

    NoChamado *removido = fila->inicio;
    fila->inicio = removido->prox;

    if (fila->inicio != NULL) {
        fila->inicio->ant = NULL;
    } else {
        fila->fim = NULL;
    }

    removido->ant = NULL;
    removido->prox = NULL;
    fila->tamanho--;

    return removido;
}

NoChamado *fila_chamados_consultar_inicio(const FilaChamados *fila) {
    if (fila_chamados_esta_vazia(fila)) {
        return NULL;
    }
    return fila->inicio;
}

NoChamado *fila_chamados_buscar_por_uc(const FilaChamados *fila, int uc) {
    if (fila == NULL || uc <= 0) {
        return NULL;
    }

    NoChamado *atual = fila->inicio;
    while (atual != NULL) {
        if (atual->chamado != NULL && atual->chamado->uc_instalacao == uc) {
            return atual;
        }
        atual = atual->prox;
    }
    return NULL;
}

static void fila_chamados_desvincular(FilaChamados *fila, NoChamado *alvo) {
    if (alvo->ant != NULL) {
        alvo->ant->prox = alvo->prox;
    } else {
        fila->inicio = alvo->prox;
    }

    if (alvo->prox != NULL) {
        alvo->prox->ant = alvo->ant;
    } else {
        fila->fim = alvo->ant;
    }

    alvo->ant = NULL;
    alvo->prox = NULL;
    fila->tamanho--;
}

NoChamado *fila_chamados_remover_por_uc(FilaChamados *fila, int uc) {
    NoChamado *alvo = fila_chamados_buscar_por_uc(fila, uc);
    if (alvo == NULL) {
        return NULL;
    }

    fila_chamados_desvincular(fila, alvo);
    return alvo;
}

void fila_chamados_listar(const FilaChamados *fila) {
    if (fila_chamados_esta_vazia(fila)) {
        return;
    }

    const NoChamado *atual = fila->inicio;
    while (atual != NULL) {
        chamado_imprimir(atual->chamado);
        atual = atual->prox;
    }
}

/* ============================================================================
 * OPERAÇÕES DA CENTRAL DE CHAMADOS (3 FILAS DE PRIORIDADE)
 * ============================================================================ */

FilaPrioridadeChamados *fp_chamados_criar(void) {
    FilaPrioridadeChamados *fp = (FilaPrioridadeChamados *)malloc(sizeof(FilaPrioridadeChamados));
    if (fp == NULL) {
        return NULL;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        fp->filas[i] = fila_chamados_criar();
        if (fp->filas[i] == NULL) {
            for (int j = 0; j < i; j++) {
                fila_chamados_destruir(fp->filas[j]);
            }
            free(fp);
            return NULL;
        }
    }

    fp->total = 0;
    return fp;
}

void fp_chamados_destruir(FilaPrioridadeChamados *fp) {
    if (fp == NULL) {
        return;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        fila_chamados_destruir(fp->filas[i]);
    }
    free(fp);
}

bool fp_chamados_esta_vazia(const FilaPrioridadeChamados *fp) {
    return (fp == NULL || fp->total == 0);
}

CodigoRetorno fp_chamados_inserir(FilaPrioridadeChamados *fp, NoChamado *no) {
    if (fp == NULL || no == NULL || no->chamado == NULL) {
        return RET_PARAMETRO_INVALIDO;
    }

    int indice = (int)no->chamado->urgencia - 1;
    if (indice < 0 || indice >= NUM_FAIXAS_URGENCIA) {
        return RET_PARAMETRO_INVALIDO;
    }

    fila_chamados_enfileirar(fp->filas[indice], no);
    fp->total++;
    return RET_OK;
}

NoChamado *fp_chamados_consultar_proximo(const FilaPrioridadeChamados *fp) {
    if (fp_chamados_esta_vazia(fp)) {
        return NULL;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        if (!fila_chamados_esta_vazia(fp->filas[i])) {
            return fila_chamados_consultar_inicio(fp->filas[i]);
        }
    }
    return NULL;
}

NoChamado *fp_chamados_extrair_proximo(FilaPrioridadeChamados *fp) {
    if (fp_chamados_esta_vazia(fp)) {
        return NULL;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        if (!fila_chamados_esta_vazia(fp->filas[i])) {
            NoChamado *no = fila_chamados_desenfileirar(fp->filas[i]);
            if (no != NULL) {
                fp->total--;
            }
            return no;
        }
    }
    return NULL;
}

NoChamado *fp_chamados_buscar_por_uc(const FilaPrioridadeChamados *fp, int uc) {
    if (fp == NULL || uc <= 0) {
        return NULL;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        NoChamado *encontrado = fila_chamados_buscar_por_uc(fp->filas[i], uc);
        if (encontrado != NULL) {
            return encontrado;
        }
    }
    return NULL;
}

NoChamado *fp_chamados_remover_por_uc(FilaPrioridadeChamados *fp, int uc) {
    if (fp == NULL || uc <= 0) {
        return NULL;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        NoChamado *removido = fila_chamados_remover_por_uc(fp->filas[i], uc);
        if (removido != NULL) {
            fp->total--;
            return removido;
        }
    }
    return NULL;
}

bool fp_chamados_reclassificar_por_uc(FilaPrioridadeChamados *fp, int uc, FaixaUrgencia nova_urgencia) {
    if (fp == NULL || uc <= 0) {
        return false;
    }

    int novo_indice = (int)nova_urgencia - 1;
    if (novo_indice < 0 || novo_indice >= NUM_FAIXAS_URGENCIA) {
        return false;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        NoChamado *alvo = fila_chamados_buscar_por_uc(fp->filas[i], uc);
        if (alvo != NULL) {
            if (alvo->chamado == NULL) {
                return false;
            }
            if (i == novo_indice && alvo->chamado->urgencia == nova_urgencia) {
                return false;
            }

            fila_chamados_desvincular(fp->filas[i], alvo);
            alvo->chamado->urgencia = nova_urgencia;
            fila_chamados_enfileirar(fp->filas[novo_indice], alvo);
            return true;
        }
    }

    return false;
}

void fp_chamados_listar_pendentes(const FilaPrioridadeChamados *fp) {
    if (fp_chamados_esta_vazia(fp)) {
        printf("Nenhum chamado pendente na central.\n");
        return;
    }

    for (int i = 0; i < NUM_FAIXAS_URGENCIA; i++) {
        if (!fila_chamados_esta_vazia(fp->filas[i])) {
            printf("--- %s (%d) ---\n",
                   urgencia_para_str((FaixaUrgencia)(i + 1)),
                   fp->filas[i]->tamanho);
            fila_chamados_listar(fp->filas[i]);
        }
    }
}
