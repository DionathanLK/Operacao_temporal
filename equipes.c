#include "OpTemporal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * OPERAÇÕES DAS FILAS FIFO DE EQUIPES DISPONÍVEIS (LINHA VIVA E REDE)
 * ============================================================================ */

FilaEquipes *fila_equipes_criar(void) {
    FilaEquipes *fila = (FilaEquipes *)malloc(sizeof(FilaEquipes));
    if (fila == NULL) {
        return NULL;
    }
    fila->inicio = NULL;
    fila->fim = NULL;
    fila->tamanho = 0;
    return fila;
}

void fila_equipes_destruir(FilaEquipes *fila) {
    if (fila == NULL) {
        return;
    }

    NoEquipe *atual = fila->inicio;
    while (atual != NULL) {
        NoEquipe *proximo = atual->prox;
        if (atual->equipe != NULL) {
            if (atual->equipe->chamado_atual != NULL) {
                free(atual->equipe->chamado_atual->chamado);
                free(atual->equipe->chamado_atual);
            }
            free(atual->equipe);
        }
        free(atual);
        atual = proximo;
    }

    free(fila);
}

bool fila_equipes_esta_vazia(const FilaEquipes *fila) {
    return (fila == NULL || fila->inicio == NULL);
}

void fila_equipes_enfileirar(FilaEquipes *fila, NoEquipe *no) {
    if (fila == NULL || no == NULL) {
        return;
    }

    no->prox = NULL;
    if (fila->fim == NULL) {
        fila->inicio = no;
    } else {
        fila->fim->prox = no;
    }

    fila->fim = no;
    fila->tamanho++;
}

NoEquipe *fila_equipes_desenfileirar(FilaEquipes *fila) {
    if (fila_equipes_esta_vazia(fila)) {
        return NULL;
    }

    NoEquipe *removido = fila->inicio;
    fila->inicio = removido->prox;

    if (fila->inicio == NULL) {
        fila->fim = NULL;
    }

    removido->prox = NULL;
    fila->tamanho--;

    return removido;
}

NoEquipe *fila_equipes_buscar_por_nome(const FilaEquipes *fila, const char *nome) {
    if (fila == NULL || nome == NULL) {
        return NULL;
    }

    NoEquipe *atual = fila->inicio;
    while (atual != NULL) {
        if (atual->equipe != NULL && strcmp(atual->equipe->nome, nome) == 0) {
            return atual;
        }
        atual = atual->prox;
    }
    return NULL;
}

void fila_equipes_listar(const FilaEquipes *fila) {
    if (fila_equipes_esta_vazia(fila)) {
        printf("  (nenhuma equipe disponivel)\n");
        return;
    }

    const NoEquipe *atual = fila->inicio;
    while (atual != NULL) {
        equipe_imprimir(atual->equipe);
        atual = atual->prox;
    }
}

/* ============================================================================
 * OPERAÇÕES DA LISTA SIMPLESMENTE ENCADEADA (EQUIPES EM ATENDIMENTO)
 * ============================================================================ */

ListaEquipes *lista_equipes_criar(void) {
    ListaEquipes *lista = (ListaEquipes *)malloc(sizeof(ListaEquipes));
    if (lista == NULL) {
        return NULL;
    }
    lista->inicio = NULL;
    lista->tamanho = 0;
    return lista;
}

void lista_equipes_destruir(ListaEquipes *lista) {
    if (lista == NULL) {
        return;
    }

    NoEquipe *atual = lista->inicio;
    while (atual != NULL) {
        NoEquipe *proximo = atual->prox;
        if (atual->equipe != NULL) {
            /* Libera chamado em aberto caso o sistema encerre durante atendimento */
            if (atual->equipe->chamado_atual != NULL) {
                free(atual->equipe->chamado_atual->chamado);
                free(atual->equipe->chamado_atual);
            }
            free(atual->equipe);
        }
        free(atual);
        atual = proximo;
    }

    free(lista);
}

bool lista_equipes_esta_vazia(const ListaEquipes *lista) {
    return (lista == NULL || lista->inicio == NULL);
}

void lista_equipes_inserir(ListaEquipes *lista, NoEquipe *no) {
    if (lista == NULL || no == NULL) {
        return;
    }

    no->prox = lista->inicio;
    lista->inicio = no;
    lista->tamanho++;
}

NoEquipe *lista_equipes_remover_por_nome(ListaEquipes *lista, const char *nome) {
    if (lista_equipes_esta_vazia(lista) || nome == NULL) {
        return NULL;
    }

    NoEquipe *anterior = NULL;
    NoEquipe *atual = lista->inicio;

    while (atual != NULL) {
        if (atual->equipe != NULL && strcmp(atual->equipe->nome, nome) == 0) {
            if (anterior == NULL) {
                lista->inicio = atual->prox;
            } else {
                anterior->prox = atual->prox;
            }
            atual->prox = NULL;
            lista->tamanho--;
            return atual;
        }
        anterior = atual;
        atual = atual->prox;
    }

    return NULL;
}

NoEquipe *lista_equipes_remover_por_uc(ListaEquipes *lista, int uc) {
    if (lista_equipes_esta_vazia(lista) || uc <= 0) {
        return NULL;
    }

    NoEquipe *anterior = NULL;
    NoEquipe *atual = lista->inicio;

    while (atual != NULL) {
        if (atual->equipe != NULL &&
            atual->equipe->chamado_atual != NULL &&
            atual->equipe->chamado_atual->chamado != NULL &&
            atual->equipe->chamado_atual->chamado->uc_instalacao == uc) {
            if (anterior == NULL) {
                lista->inicio = atual->prox;
            } else {
                anterior->prox = atual->prox;
            }
            atual->prox = NULL;
            lista->tamanho--;
            return atual;
        }
        anterior = atual;
        atual = atual->prox;
    }

    return NULL;
}

NoEquipe *lista_equipes_buscar_por_nome(const ListaEquipes *lista, const char *nome) {
    if (lista == NULL || nome == NULL) {
        return NULL;
    }

    NoEquipe *atual = lista->inicio;
    while (atual != NULL) {
        if (atual->equipe != NULL && strcmp(atual->equipe->nome, nome) == 0) {
            return atual;
        }
        atual = atual->prox;
    }
    return NULL;
}

NoEquipe *lista_equipes_buscar_por_uc(const ListaEquipes *lista, int uc) {
    if (lista == NULL || uc <= 0) {
        return NULL;
    }

    NoEquipe *atual = lista->inicio;
    while (atual != NULL) {
        if (atual->equipe != NULL &&
            atual->equipe->chamado_atual != NULL &&
            atual->equipe->chamado_atual->chamado != NULL &&
            atual->equipe->chamado_atual->chamado->uc_instalacao == uc) {
            return atual;
        }
        atual = atual->prox;
    }
    return NULL;
}

void lista_equipes_listar_em_atendimento(const ListaEquipes *lista) {
    if (lista_equipes_esta_vazia(lista)) {
        printf("Nenhuma equipe em atendimento no momento.\n");
        return;
    }

    const NoEquipe *atual = lista->inicio;
    while (atual != NULL) {
        equipe_imprimir(atual->equipe);
        if (atual->equipe != NULL &&
            atual->equipe->chamado_atual != NULL &&
            atual->equipe->chamado_atual->chamado != NULL) {
            printf("  -> ");
            chamado_imprimir(atual->equipe->chamado_atual->chamado);
        }
        atual = atual->prox;
    }
}
