#include "OpTemporal.h"

#include <stdio.h>
#include <stdlib.h>

/* ============================================================================
 * FUNÇÕES AUXILIARES INTERNAS DA ÁRVORE AVL
 * ============================================================================ */

static int max_int(int a, int b) {
    return (a > b) ? a : b;
}

static int altura_no(const NoAVL *no) {
    return (no != NULL) ? no->altura : 0;
}

static void atualizar_altura(NoAVL *no) {
    if (no != NULL) {
        no->altura = 1 + max_int(altura_no(no->esq), altura_no(no->dir));
    }
}

static int fator_balanceamento(const NoAVL *no) {
    if (no == NULL) {
        return 0;
    }
    return altura_no(no->esq) - altura_no(no->dir);
}

static NoAVL *rotacao_direita(NoAVL *y) {
    NoAVL *x = y->esq;
    NoAVL *t2 = x->dir;

    x->dir = y;
    y->esq = t2;

    atualizar_altura(y);
    atualizar_altura(x);

    return x;
}

static NoAVL *rotacao_esquerda(NoAVL *x) {
    NoAVL *y = x->dir;
    NoAVL *t2 = y->esq;

    y->esq = x;
    x->dir = t2;

    atualizar_altura(x);
    atualizar_altura(y);

    return y;
}

static NoAVL *balancear_no(NoAVL *no) {
    if (no == NULL) {
        return NULL;
    }

    atualizar_altura(no);
    int fb = fator_balanceamento(no);

    /* Desbalanceamento à esquerda (LL ou LR) */
    if (fb > 1) {
        if (fator_balanceamento(no->esq) < 0) {
            no->esq = rotacao_esquerda(no->esq);
        }
        return rotacao_direita(no);
    }

    /* Desbalanceamento à direita (RR ou RL) */
    if (fb < -1) {
        if (fator_balanceamento(no->dir) > 0) {
            no->dir = rotacao_direita(no->dir);
        }
        return rotacao_esquerda(no);
    }

    return no;
}

static NoAVL *criar_no_avl(Instalacao *instalacao) {
    NoAVL *no = (NoAVL *)malloc(sizeof(NoAVL));
    if (no == NULL) {
        return NULL;
    }
    no->instalacao = instalacao;
    no->esq = NULL;
    no->dir = NULL;
    no->altura = 1;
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
        NoAVL *novo = criar_no_avl(instalacao);
        if (novo == NULL) {
            *status = RET_ERRO_MEMORIA;
            return NULL;
        }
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

    if (*status != RET_OK) {
        return no;
    }

    return balancear_no(no);
}

/* Destaca o menor nó da subárvore direita mantendo o balanceamento AVL */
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

        /* Caso 1: zero ou um filho */
        if (no->esq == NULL || no->dir == NULL) {
            NoAVL *filho = (no->esq != NULL) ? no->esq : no->dir;
            free(no->instalacao);
            free(no);
            return filho;
        }

        /* Caso 2: dois filhos — substitui apenas o ponteiro da instalação pelo sucessor */
        NoAVL *sucessor = NULL;
        no->dir = extrair_minimo(no->dir, &sucessor);
        free(no->instalacao);
        no->instalacao = sucessor->instalacao;
        free(sucessor);
    }

    if (*status != RET_OK) {
        return no;
    }

    return balancear_no(no);
}

static void listar_todas_recursivo(const NoAVL *no) {
    if (no == NULL) {
        return;
    }
    listar_todas_recursivo(no->esq);
    instalacao_imprimir(no->instalacao);
    listar_todas_recursivo(no->dir);
}

static void listar_sem_energia_recursivo(const NoAVL *no, int *encontradas) {
    if (no == NULL) {
        return;
    }
    listar_sem_energia_recursivo(no->esq, encontradas);
    if (no->instalacao->status == INST_SEM_ENERGIA) {
        instalacao_imprimir(no->instalacao);
        (*encontradas)++;
    }
    listar_sem_energia_recursivo(no->dir, encontradas);
}

static void listar_por_tipo_recursivo(const NoAVL *no, TipoInstalacao tipo, int *encontradas) {
    if (no == NULL) {
        return;
    }
    listar_por_tipo_recursivo(no->esq, tipo, encontradas);
    if (no->instalacao->tipo == tipo) {
        instalacao_imprimir(no->instalacao);
        (*encontradas)++;
    }
    listar_por_tipo_recursivo(no->dir, tipo, encontradas);
}

/* ============================================================================
 * INTERFACE PÚBLICA DO MÓDULO 1 (ÁRVORE AVL)
 * ============================================================================ */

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
    if (arvore == NULL || instalacao == NULL) {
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

CodigoRetorno avl_atualizar(ArvoreAVL *arvore, int uc, const char *novo_nome, TipoInstalacao novo_tipo) {
    if (arvore == NULL || uc <= 0 || !texto_valido_limite(novo_nome, MAX_NOME)) {
        return RET_PARAMETRO_INVALIDO;
    }
    if (novo_tipo < INST_RESIDENCIAL || novo_tipo > INST_SERVICO_ESSENCIAL) {
        return RET_PARAMETRO_INVALIDO;
    }

    Instalacao *inst = avl_buscar(arvore, uc);
    if (inst == NULL) {
        return RET_NAO_ENCONTRADO;
    }

    snprintf(inst->nome_titular, MAX_NOME, "%s", novo_nome);
    inst->tipo = novo_tipo;
    return RET_OK;
}

void avl_definir_status(ArvoreAVL *arvore, Instalacao *instalacao, StatusInstalacao novo_status) {
    if (arvore == NULL || instalacao == NULL) {
        return;
    }
    if (novo_status != INST_COM_ENERGIA && novo_status != INST_SEM_ENERGIA) {
        return;
    }
    if (instalacao->status == novo_status) {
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
    listar_todas_recursivo(arvore->raiz);
}

void avl_listar_sem_energia(const ArvoreAVL *arvore) {
    if (arvore == NULL || arvore->raiz == NULL || arvore->total_sem_energia == 0) {
        printf("Nenhuma instalacao sem energia.\n");
        return;
    }

    int encontradas = 0;
    listar_sem_energia_recursivo(arvore->raiz, &encontradas);
    if (encontradas == 0) {
        printf("Nenhuma instalacao sem energia.\n");
    }
}

int avl_contar_sem_energia(const ArvoreAVL *arvore) {
    if (arvore == NULL) {
        return 0;
    }
    return arvore->total_sem_energia;
}

void avl_listar_por_tipo(const ArvoreAVL *arvore, TipoInstalacao tipo) {
    if (arvore == NULL || arvore->raiz == NULL) {
        printf("Nenhuma instalacao cadastrada para o tipo %s.\n", tipo_instalacao_para_str(tipo));
        return;
    }

    int encontradas = 0;
    listar_por_tipo_recursivo(arvore->raiz, tipo, &encontradas);
    if (encontradas == 0) {
        printf("Nenhuma instalacao encontrada para o tipo %s.\n", tipo_instalacao_para_str(tipo));
    }
}
