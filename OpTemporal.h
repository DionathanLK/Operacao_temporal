#ifndef OP_TEMPORAL_H
#define OP_TEMPORAL_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_NOME 100
#define NUM_FAIXAS_URGENCIA 3
#define HISTORICO_ITENS_POR_PAGINA 5

/* Códigos de retorno */
typedef enum {
    RET_OK = 0,
    RET_ERRO_MEMORIA,
    RET_PARAMETRO_INVALIDO,
    RET_NAO_ENCONTRADO,
    RET_JA_EXISTE,
    RET_CHAMADO_DUPLICADO,
    RET_CHAMADO_ESCALADO,
    RET_SEM_CHAMADOS,
    RET_SEM_EQUIPE_DISPONIVEL,
    RET_INSTALACAO_COM_CHAMADO_ATIVO
} CodigoRetorno;

/* Enums das entidades */
typedef enum {
    INST_RESIDENCIAL = 1,
    INST_COMERCIAL = 2,
    INST_INDUSTRIAL = 3,
    INST_SERVICO_ESSENCIAL = 4
} TipoInstalacao;

typedef enum {
    INST_COM_ENERGIA = 0,
    INST_SEM_ENERGIA = 1
} StatusInstalacao;

typedef enum {
    EQUIPE_LINHA_VIVA = 1,
    EQUIPE_REDE = 2
} TipoEquipe;

typedef enum {
    EQUIPE_DISPONIVEL = 0,
    EQUIPE_EM_ATENDIMENTO = 1
} StatusEquipe;

typedef enum {
    CHAMADO_FIO_CAIDO = 1,
    CHAMADO_POSTE_DANIFICADO = 2,
    CHAMADO_TRANSFORMADOR_DEFEITO = 3,
    CHAMADO_FALTA_ENERGIA = 4
} TipoChamado;

/* Índice da fila = urgencia - 1 */
typedef enum {
    URGENCIA_RISCO_VIDA = 1,        /* Fila 0: Fio caído */
    URGENCIA_SERVICO_ESSENCIAL = 2, /* Fila 1: Serviço essencial */
    URGENCIA_DEMAIS_CASOS = 3       /* Fila 2: Demais casos */
} FaixaUrgencia;

typedef enum {
    CHAMADO_ABERTO = 0,
    CHAMADO_EM_ATENDIMENTO = 1,
    CHAMADO_CONCLUIDO = 2,
    CHAMADO_CANCELADO = 3
} StatusChamado;

/* Entidades (alocadas uma única vez) e nós reutilizáveis */
typedef struct Instalacao {
    int uc;
    char nome_titular[MAX_NOME];
    TipoInstalacao tipo;
    StatusInstalacao status;
} Instalacao;

typedef struct Chamado {
    int uc_instalacao;
    TipoChamado tipo;
    FaixaUrgencia urgencia;
    char nome_equipe[MAX_NOME];
    StatusChamado status;
} Chamado;

typedef struct NoChamado {
    Chamado *chamado;
    struct NoChamado *ant;
    struct NoChamado *prox;
} NoChamado;

typedef struct Equipe {
    char nome[MAX_NOME];
    TipoEquipe tipo;
    StatusEquipe status;
    NoChamado *chamado_atual; /* NULL quando disponível */
} Equipe;

typedef struct NoEquipe {
    Equipe *equipe;
    struct NoEquipe *prox;
} NoEquipe;

/* Módulo 1: Árvore AVL */
typedef struct NoAVL {
    Instalacao *instalacao;
    struct NoAVL *esq;
    struct NoAVL *dir;
    int altura;
} NoAVL;

typedef struct ArvoreAVL {
    NoAVL *raiz;
    int total;
    int total_sem_energia;
} ArvoreAVL;

/* Módulo 2: 3 Filas de Prioridade */
typedef struct FilaChamados {
    NoChamado *inicio;
    NoChamado *fim;
    int tamanho;
} FilaChamados;

typedef struct FilaPrioridadeChamados {
    FilaChamados *filas[NUM_FAIXAS_URGENCIA];
    int total;
} FilaPrioridadeChamados;

/* Módulo 3: 2 Filas FIFO + Lista Simplesmente Encadeada */
typedef struct FilaEquipes {
    NoEquipe *inicio;
    NoEquipe *fim;
    int tamanho;
} FilaEquipes;

typedef struct ListaEquipes {
    NoEquipe *inicio;
    int tamanho;
} ListaEquipes;

/* Módulo 4: Histórico (Fila Duplamente Encadeada) */
typedef struct FilaHistorico {
    NoChamado *inicio;
    NoChamado *fim;
    int tamanho;
} FilaHistorico;

/* Central de Despacho */
typedef struct CentralDespacho {
    ArvoreAVL *instalacoes;
    FilaPrioridadeChamados *chamados;
    FilaEquipes *equipes_linha_viva;
    FilaEquipes *equipes_rede;
    ListaEquipes *equipes_atendendo;
    FilaHistorico *historico;
} CentralDespacho;

/* Entidades, regras auxiliares e formatação (entidades.c) */
Instalacao *instalacao_criar(int uc, const char *nome_titular, TipoInstalacao tipo);
Chamado *chamado_criar(int uc_instalacao, TipoChamado tipo, FaixaUrgencia urgencia);
NoChamado *no_chamado_criar(Chamado *chamado);
Equipe *equipe_criar(const char *nome, TipoEquipe tipo);
NoEquipe *no_equipe_criar(Equipe *equipe);

FaixaUrgencia chamado_calcular_urgencia(TipoChamado tipo_chamado, TipoInstalacao tipo_instalacao);
TipoEquipe chamado_tipo_equipe_necessaria(TipoChamado tipo_chamado);
bool texto_valido_limite(const char *texto, size_t max_tam);

const char *tipo_instalacao_para_str(TipoInstalacao tipo);
const char *tipo_equipe_para_str(TipoEquipe tipo);
const char *tipo_chamado_para_str(TipoChamado tipo);
const char *urgencia_para_str(FaixaUrgencia urgencia);
const char *codigo_retorno_para_str(CodigoRetorno codigo);

void instalacao_imprimir(const Instalacao *instalacao);
void equipe_imprimir(const Equipe *equipe);
void chamado_imprimir(const Chamado *chamado);

/* Módulo 1: AVL (avl.c) */
ArvoreAVL *avl_criar(void);
void avl_destruir(ArvoreAVL *arvore);
CodigoRetorno avl_inserir(ArvoreAVL *arvore, Instalacao *instalacao);
Instalacao *avl_buscar(const ArvoreAVL *arvore, int uc);
void avl_definir_status(ArvoreAVL *arvore, Instalacao *instalacao, StatusInstalacao novo_status);
CodigoRetorno avl_remover(ArvoreAVL *arvore, int uc);
void avl_listar_todas(const ArvoreAVL *arvore);
void avl_listar_sem_energia(const ArvoreAVL *arvore);
int avl_contar_sem_energia(const ArvoreAVL *arvore);
void avl_listar_por_tipo(const ArvoreAVL *arvore, TipoInstalacao tipo);

/* Módulo 2: 3 Filas de Prioridade (chamados.c) */
FilaPrioridadeChamados *fp_chamados_criar(void);
void fp_chamados_destruir(FilaPrioridadeChamados *fp);
bool fp_chamados_esta_vazia(const FilaPrioridadeChamados *fp);
CodigoRetorno fp_chamados_inserir(FilaPrioridadeChamados *fp, NoChamado *no);
NoChamado *fp_chamados_consultar_proximo(const FilaPrioridadeChamados *fp);
NoChamado *fp_chamados_extrair_proximo(FilaPrioridadeChamados *fp);
NoChamado *fp_chamados_buscar_por_uc(const FilaPrioridadeChamados *fp, int uc);
NoChamado *fp_chamados_remover_por_uc(FilaPrioridadeChamados *fp, int uc);
bool fp_chamados_reclassificar_por_uc(FilaPrioridadeChamados *fp, int uc, FaixaUrgencia nova_urgencia);
void fp_chamados_listar_pendentes(const FilaPrioridadeChamados *fp);

/* Módulo 3: Equipes (equipes.c) */
FilaEquipes *fila_equipes_criar(void);
void fila_equipes_destruir(FilaEquipes *fila);
bool fila_equipes_esta_vazia(const FilaEquipes *fila);
void fila_equipes_enfileirar(FilaEquipes *fila, NoEquipe *no);
NoEquipe *fila_equipes_desenfileirar(FilaEquipes *fila);
NoEquipe *fila_equipes_buscar_por_nome(const FilaEquipes *fila, const char *nome);
void fila_equipes_listar(const FilaEquipes *fila);

ListaEquipes *lista_equipes_criar(void);
void lista_equipes_destruir(ListaEquipes *lista);
void lista_equipes_inserir(ListaEquipes *lista, NoEquipe *no);
NoEquipe *lista_equipes_remover_por_nome(ListaEquipes *lista, const char *nome);
NoEquipe *lista_equipes_remover_por_uc(ListaEquipes *lista, int uc);
NoEquipe *lista_equipes_buscar_por_nome(const ListaEquipes *lista, const char *nome);
NoEquipe *lista_equipes_buscar_por_uc(const ListaEquipes *lista, int uc);
void lista_equipes_listar_em_atendimento(const ListaEquipes *lista);

/* Módulo 4: Histórico (historico.c) */
FilaHistorico *historico_criar(void);
void historico_destruir(FilaHistorico *historico);
bool historico_esta_vazio(const FilaHistorico *historico);
void historico_enfileirar(FilaHistorico *historico, NoChamado *no);
int historico_total_paginas(const FilaHistorico *historico, int itens_por_pagina);
NoChamado *historico_avancar_pagina(NoChamado *inicio_atual, int itens_por_pagina);
NoChamado *historico_voltar_pagina(NoChamado *inicio_atual, int itens_por_pagina);
void historico_exibir_pagina(const NoChamado *inicio_pagina, int numero_pagina, int total_paginas, int itens_por_pagina);
void historico_consultar_por_equipe(const FilaHistorico *historico, const char *nome_equipe);
void historico_consultar_por_instalacao(const FilaHistorico *historico, int uc);
void historico_consultar_cancelados(const FilaHistorico *historico);
void historico_consultar_por_tipo(const FilaHistorico *historico, TipoChamado tipo);

/* Central de Despacho (central.c) */
CentralDespacho *central_criar(void);
void central_destruir(CentralDespacho *central);

CodigoRetorno central_cadastrar_instalacao(CentralDespacho *central, int uc, const char *nome_titular, TipoInstalacao tipo);
CodigoRetorno central_atualizar_instalacao(CentralDespacho *central, int uc, const char *novo_nome, TipoInstalacao novo_tipo);
CodigoRetorno central_remover_instalacao(CentralDespacho *central, int uc);
Instalacao *central_consultar_instalacao(const CentralDespacho *central, int uc);
void central_listar_todas_instalacoes(const CentralDespacho *central);
void central_listar_instalacoes_sem_energia(const CentralDespacho *central);
int central_contar_instalacoes_sem_energia(const CentralDespacho *central);
void central_listar_instalacoes_por_tipo(const CentralDespacho *central, TipoInstalacao tipo);

CodigoRetorno central_abrir_chamado(CentralDespacho *central, int uc, TipoChamado tipo);
CodigoRetorno central_cancelar_chamado(CentralDespacho *central, int uc);
Chamado *central_consultar_proximo_chamado(const CentralDespacho *central);
void central_listar_chamados_pendentes(const CentralDespacho *central);

CodigoRetorno central_cadastrar_equipe(CentralDespacho *central, const char *nome, TipoEquipe tipo);
Equipe *central_consultar_equipe(const CentralDespacho *central, const char *nome);
Equipe *central_consultar_equipe_por_instalacao(const CentralDespacho *central, int uc);
void central_listar_todas_equipes(const CentralDespacho *central);
void central_listar_equipes_disponiveis(const CentralDespacho *central);
void central_listar_equipes_em_atendimento(const CentralDespacho *central);
CodigoRetorno central_despachar_proximo_chamado(CentralDespacho *central);

CodigoRetorno central_encerrar_atendimento(CentralDespacho *central, const char *nome_equipe);
void central_historico_por_equipe(const CentralDespacho *central, const char *nome_equipe);
void central_historico_por_instalacao(const CentralDespacho *central, int uc);
void central_historico_cancelados(const CentralDespacho *central);
void central_historico_por_tipo(const CentralDespacho *central, TipoChamado tipo);

#endif /* OP_TEMPORAL_H */
