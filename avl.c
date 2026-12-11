#include "OpTemporal.h"

#include <stdio.h>
#include <stdlib.h>

static int altura_no(const NoAVL *no) {
    return (no != NULL) ? no->altura : 0;
}

static void atualizar_altura(NoAVL *no) {
    int he = altura_no(no->esq);
    int hd = altura_no(no->dir);
    no->altura = 1 + ((he > hd) ? he : hd);
}

static int fator_balanceamento(const NoAVL *no) {
    return (no != NULL) ? altura_no(no->esq) - altura_no(no->dir) : 0;
}

static NoAVL *rotacao_direita(NoAVL *y) {
    NoAVL *x = y->esq;
    y->esq = x->dir;
    x->dir = y;
    atualizar_altura(y);
    atualizar_altura(x);
    return x;
}

static NoAVL *rotacao_esquerda(NoAVL *x) {
    NoAVL *y = x->dir;
    x->dir = y->esq;
    y->esq = x;
    atualizar_altura(x);
    atualizar_altura(y);
    return y;
}

static NoAVL *balancear_no(NoAVL *no) {
    atualizar_altura(no);
    int fb = fator_balanceamento(no);

    if (fb > 1) {
        if (fator_balanceamento(no->esq) < 0) {
            no->esq = rotacao_esquerda(no->esq);
        }
        return rotacao_direita(no);
    }
    if (fb < -1) {
        if (fator_balanceamento(no->dir) > 0) {
            no->dir = rotacao_direita(no->dir);
        }
        return rotacao_esquerda(no);
    }
    return no;
}

static void destruir_subarvore(NoAVL *no) {
    if (no == NULL) {
        return;
    }
    destruir_subarvore(no->esq);
    destruir_subarvore(no->dir);
    free(no->instalacao);
    free(no);
}

static NoAVL *inserir_recursivo(NoAVL *no, Instalacao *instalacao, CodigoRetorno *status) {
    if (no == NULL) {
        NoAVL *novo = (NoAVL *)malloc(sizeof(NoAVL));
        if (novo == NULL) {
            *status = RET_ERRO_MEMORIA;
            return NULL;
        }
        novo->instalacao = instalacao;
        novo->esq = NULL;
        novo->dir = NULL;
        novo->altura = 1;
        *status = RET_OK;
        return novo;
    }

    if (instalacao->uc < no->instalacao->uc) {
        no->esq = inserir_recursivo(no->esq, instalacao, status);
    } else if (instalacao->uc > no->instalacao->uc) {
        no->dir = inserir_recursivo(no->dir, instalacao, status);
    } else {
        *status = RET_JA_EXISTE;
        return no;
    }

    return (*status == RET_OK) ? balancear_no(no) : no;
}

static NoAVL *extrair_minimo(NoAVL *no, NoAVL **minimo) {
    if (no->esq == NULL) {
        *minimo = no;
        return no->dir;
    }
    no->esq = extrair_minimo(no->esq, minimo);
    return balancear_no(no);
}

static NoAVL *remover_recursivo(NoAVL *no, int uc, CodigoRetorno *status) {
    if (no == NULL) {
        *status = RET_NAO_ENCONTRADO;
        return NULL;
    }

    if (uc < no->instalacao->uc) {
        no->esq = remover_recursivo(no->esq, uc, status);
    } else if (uc > no->instalacao->uc) {
        no->dir = remover_recursivo(no->dir, uc, status);
    } else {
        if (no->instalacao->status == INST_SEM_ENERGIA) {
            *status = RET_INSTALACAO_COM_CHAMADO_ATIVO;
            return no;
        }

        *status = RET_OK;
        if (no->esq == NULL || no->dir == NULL) {
            NoAVL *filho = (no->esq != NULL) ? no->esq : no->dir;
            free(no->instalacao);
            free(no);
            return filho;
        }

        /* Dois filhos: transfere apenas o ponteiro da instalacao do sucessor */
        NoAVL *sucessor = NULL;
        no->dir = extrair_minimo(no->dir, &sucessor);
        free(no->instalacao);
        no->instalacao = sucessor->instalacao;
        free(sucessor);
    }

    return (*status == RET_OK) ? balancear_no(no) : no;
}

static void listar_todas_rec(const NoAVL *no) {
    if (no == NULL) {
        return;
    }
    listar_todas_rec(no->esq);
    instalacao_imprimir(no->instalacao);
    listar_todas_rec(no->dir);
}

static void listar_sem_energia_rec(const NoAVL *no, int *encontradas) {
    if (no == NULL) {
        return;
    }
    listar_sem_energia_rec(no->esq, encontradas);
    if (no->instalacao->status == INST_SEM_ENERGIA) {
        instalacao_imprimir(no->instalacao);
        (*encontradas)++;
    }
    listar_sem_energia_rec(no->dir, encontradas);
}

static void listar_por_tipo_rec(const NoAVL *no, TipoInstalacao tipo, int *encontradas) {
    if (no == NULL) {
        return;
    }
    listar_por_tipo_rec(no->esq, tipo, encontradas);
    if (no->instalacao->tipo == tipo) {
        instalacao_imprimir(no->instalacao);
        (*encontradas)++;
    }
    listar_por_tipo_rec(no->dir, tipo, encontradas);
}

ArvoreAVL *avl_criar(void) {
    ArvoreAVL *arvore = (ArvoreAVL *)malloc(sizeof(ArvoreAVL));
    if (arvore == NULL) {
        return NULL;
    }
    arvore->raiz = NULL;
    arvore->total = 0;
    arvore->total_sem_energia = 0;
    return arvore;
}

void avl_destruir(ArvoreAVL *arvore) {
    if (arvore == NULL) {
        return;
    }
    destruir_subarvore(arvore->raiz);
    free(arvore);
}

CodigoRetorno avl_inserir(ArvoreAVL *arvore, Instalacao *instalacao) {
    if (arvore == NULL || instalacao == NULL || instalacao->uc <= 0) {
        return RET_PARAMETRO_INVALIDO;
    }

    CodigoRetorno status = RET_OK;
    arvore->raiz = inserir_recursivo(arvore->raiz, instalacao, &status);
    if (status == RET_OK) {
        arvore->total++;
        if (instalacao->status == INST_SEM_ENERGIA) {
            arvore->total_sem_energia++;
        }
    }
    return status;
}

Instalacao *avl_buscar(const ArvoreAVL *arvore, int uc) {
    if (arvore == NULL || uc <= 0) {
        return NULL;
    }

    const NoAVL *atual = arvore->raiz;
    while (atual != NULL) {
        if (uc < atual->instalacao->uc) {
            atual = atual->esq;
        } else if (uc > atual->instalacao->uc) {
            atual = atual->dir;
        } else {
            return atual->instalacao;
        }
    }
    return NULL;
}

void avl_definir_status(ArvoreAVL *arvore, Instalacao *instalacao, StatusInstalacao novo_status) {
    if (arvore == NULL || instalacao == NULL ||
        (novo_status != INST_COM_ENERGIA && novo_status != INST_SEM_ENERGIA) ||
        instalacao->status == novo_status) {
        return;
    }

    instalacao->status = novo_status;
    if (novo_status == INST_SEM_ENERGIA) {
        arvore->total_sem_energia++;
    } else if (arvore->total_sem_energia > 0) {
        arvore->total_sem_energia--;
    }
}

CodigoRetorno avl_remover(ArvoreAVL *arvore, int uc) {
    if (arvore == NULL || uc <= 0) {
        return RET_PARAMETRO_INVALIDO;
    }

    CodigoRetorno status = RET_OK;
    arvore->raiz = remover_recursivo(arvore->raiz, uc, &status);
    if (status == RET_OK) {
        arvore->total--;
    }
    return status;
}

void avl_listar_todas(const ArvoreAVL *arvore) {
    if (arvore == NULL || arvore->raiz == NULL) {
        printf("Nenhuma instalacao cadastrada.\n");
        return;
    }
    listar_todas_rec(arvore->raiz);
}

void avl_listar_sem_energia(const ArvoreAVL *arvore) {
    if (arvore == NULL || arvore->raiz == NULL || arvore->total_sem_energia == 0) {
        printf("Nenhuma instalacao sem energia.\n");
        return;
    }
    int encontradas = 0;
    listar_sem_energia_rec(arvore->raiz, &encontradas);
    if (encontradas == 0) {
        printf("Nenhuma instalacao sem energia.\n");
    }
}

int avl_contar_sem_energia(const ArvoreAVL *arvore) {
    return (arvore != NULL) ? arvore->total_sem_energia : 0;
}

void avl_listar_por_tipo(const ArvoreAVL *arvore, TipoInstalacao tipo) {
    if (arvore == NULL || arvore->raiz == NULL) {
        printf("Nenhuma instalacao cadastrada para o tipo %s.\n", tipo_instalacao_para_str(tipo));
        return;
    }
    int encontradas = 0;
    listar_por_tipo_rec(arvore->raiz, tipo, &encontradas);
    if (encontradas == 0) {
        printf("Nenhuma instalacao encontrada para o tipo %s.\n", tipo_instalacao_para_str(tipo));
    }
}
