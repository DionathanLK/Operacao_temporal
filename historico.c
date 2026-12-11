#include "OpTemporal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

FilaHistorico *historico_criar(void) {
    FilaHistorico *historico = (FilaHistorico *)malloc(sizeof(FilaHistorico));
    if (historico == NULL) {
        return NULL;
    }
    historico->inicio = NULL;
    historico->fim = NULL;
    historico->tamanho = 0;
    return historico;
}

void historico_destruir(FilaHistorico *historico) {
    if (historico == NULL) {
        return;
    }
    NoChamado *atual = historico->inicio;
    while (atual != NULL) {
        NoChamado *proximo = atual->prox;
        free(atual->chamado);
        free(atual);
        atual = proximo;
    }
    free(historico);
}

bool historico_esta_vazio(const FilaHistorico *historico) {
    return (historico == NULL || historico->inicio == NULL);
}

void historico_enfileirar(FilaHistorico *historico, NoChamado *no) {
    if (historico == NULL || no == NULL) {
        return;
    }
    no->ant = historico->fim;
    no->prox = NULL;
    if (historico->fim == NULL) {
        historico->inicio = no;
    } else {
        historico->fim->prox = no;
    }
    historico->fim = no;
    historico->tamanho++;
}

int historico_total_paginas(const FilaHistorico *historico, int itens_por_pagina) {
    if (historico_esta_vazio(historico) || itens_por_pagina <= 0) {
        return 0;
    }
    return 1 + (historico->tamanho - 1) / itens_por_pagina;
}

NoChamado *historico_avancar_pagina(NoChamado *inicio_atual, int itens_por_pagina) {
    if (inicio_atual == NULL || itens_por_pagina <= 0) {
        return NULL;
    }
    NoChamado *cursor = inicio_atual;
    for (int i = 0; i < itens_por_pagina; i++) {
        cursor = cursor->prox;
        if (cursor == NULL) {
            return NULL;
        }
    }
    return cursor;
}

NoChamado *historico_voltar_pagina(NoChamado *inicio_atual, int itens_por_pagina) {
    if (inicio_atual == NULL || inicio_atual->ant == NULL || itens_por_pagina <= 0) {
        return NULL;
    }
    NoChamado *cursor = inicio_atual;
    for (int i = 0; i < itens_por_pagina && cursor->ant != NULL; i++) {
        cursor = cursor->ant;
    }
    return cursor;
}

void historico_exibir_pagina(const NoChamado *inicio_pagina, int numero_pagina, int total_paginas, int itens_por_pagina) {
    if (inicio_pagina == NULL || itens_por_pagina <= 0) {
        printf("Historico vazio.\n");
        return;
    }

    printf("\n=== Historico - Pagina %d de %d ===\n", numero_pagina, total_paginas);
    const NoChamado *atual = inicio_pagina;
    for (int exibidos = 0; atual != NULL && exibidos < itens_por_pagina; exibidos++, atual = atual->prox) {
        printf("[%d] ", (numero_pagina - 1) * itens_por_pagina + exibidos + 1);
        chamado_imprimir(atual->chamado);
    }
}

void historico_consultar_por_equipe(const FilaHistorico *historico, const char *nome_equipe) {
    if (historico_esta_vazio(historico) || !texto_valido_limite(nome_equipe, MAX_NOME)) {
        printf("Nenhum chamado encontrado no historico para a equipe informada.\n");
        return;
    }

    int concluidos = 0;
    int cancelados = 0;
    for (const NoChamado *atual = historico->inicio; atual != NULL; atual = atual->prox) {
        if (atual->chamado != NULL && strcmp(atual->chamado->nome_equipe, nome_equipe) == 0) {
            chamado_imprimir(atual->chamado);
            if (atual->chamado->status == CHAMADO_CANCELADO) {
                cancelados++;
            } else {
                concluidos++;
            }
        }
    }

    int total = concluidos + cancelados;
    if (total == 0) {
        printf("Nenhum chamado encontrado no historico para a equipe \"%s\".\n", nome_equipe);
    } else if (cancelados > 0) {
        printf("Total da equipe \"%s\": %d (Concluidos: %d, Cancelados apos despacho: %d)\n",
               nome_equipe, total, concluidos, cancelados);
    } else {
        printf("Total de chamados atendidos pela equipe \"%s\": %d\n", nome_equipe, concluidos);
    }
}

void historico_consultar_por_instalacao(const FilaHistorico *historico, int uc) {
    if (historico_esta_vazio(historico) || uc <= 0) {
        printf("Nenhum chamado encontrado no historico para a UC %d.\n", uc);
        return;
    }

    int encontrados = 0;
    for (const NoChamado *atual = historico->inicio; atual != NULL; atual = atual->prox) {
        if (atual->chamado != NULL && atual->chamado->uc_instalacao == uc) {
            chamado_imprimir(atual->chamado);
            encontrados++;
        }
    }

    if (encontrados == 0) {
        printf("Nenhum chamado encontrado no historico para a UC %d.\n", uc);
    } else {
        printf("Total de chamados da UC %d: %d\n", uc, encontrados);
    }
}

void historico_consultar_cancelados(const FilaHistorico *historico) {
    if (historico_esta_vazio(historico)) {
        printf("Nenhum chamado cancelado no historico.\n");
        return;
    }

    int encontrados = 0;
    for (const NoChamado *atual = historico->inicio; atual != NULL; atual = atual->prox) {
        if (atual->chamado != NULL && atual->chamado->status == CHAMADO_CANCELADO) {
            chamado_imprimir(atual->chamado);
            encontrados++;
        }
    }

    if (encontrados == 0) {
        printf("Nenhum chamado cancelado no historico.\n");
    } else {
        printf("Total de chamados cancelados: %d\n", encontrados);
    }
}

void historico_consultar_por_tipo(const FilaHistorico *historico, TipoChamado tipo) {
    if (historico_esta_vazio(historico)) {
        printf("Nenhum chamado do tipo \"%s\" no historico.\n", tipo_chamado_para_str(tipo));
        return;
    }

    int encontrados = 0;
    for (const NoChamado *atual = historico->inicio; atual != NULL; atual = atual->prox) {
        if (atual->chamado != NULL && atual->chamado->tipo == tipo) {
            chamado_imprimir(atual->chamado);
            encontrados++;
        }
    }

    if (encontrados == 0) {
        printf("Nenhum chamado do tipo \"%s\" no historico.\n", tipo_chamado_para_str(tipo));
    } else {
        printf("Total de chamados do tipo \"%s\": %d\n", tipo_chamado_para_str(tipo), encontrados);
    }
}
