#ifndef SYMTAB_H
#define SYMTAB_H

#include <stdio.h>
#include "lex.h"

#define MAX_PARAMS 32

typedef enum {
    CLASS_VAR,    // Variável simples
    CLASS_VET,    // Vetor
    CLASS_PARAM,  // Parâmetro de sub-rotina
    CLASS_PROC,   // Procedimento
    CLASS_FUNC    // Função
} TSymClass;

typedef struct TSymbol {
    char nome[256];
    char scope_name[320];
    char sub_label[32];          // Rótulo MEPA de entrada (ex: "L1") para func/proc
    TSymClass classe;
    TCatToken tipo;              // sINT, sLOGIC, sCHR (ou TOKEN_ERRO para proc)
    int escopo_nivel;            // 0 = global, >= 1 = local/bloco
    int nivel_lexico;            // 0 = global ou main; 1 = sub-rotinas
    int offset;                  // Deslocamento relativo a D[nivel_lexico]
    int extra;                   // Tamanho do vetor (para CLASS_VET / param vetor) ou num_params
    int is_ref;                  // 1 se passado por referência (ref ou vetor), 0 caso contrário
    TCatToken params[MAX_PARAMS];
    int params_ref[MAX_PARAMS];
    int params_vet_size[MAX_PARAMS];
    int visivel;                 // 1 = ativo no escopo atual, 0 = encerrado
    struct TSymbol *next;
} TSymbol;

void ts_init(void);
void symtab_close(void);

// Controle de escopos hierárquicos e endereçamento MEPA
void symtab_enter_subroutine(const char *prefix, const char *nome, int is_main);
void symtab_finalize_params(TSymbol *sub_sym);
void symtab_enter_block(void);
void symtab_exit_block(void);
void symtab_exit_subroutine(void);
const char* symtab_current_scope(void);

// Contadores de palavras alocadas na pilha MEPA
int symtab_get_global_words(void);
int symtab_get_local_words(void);
int symtab_get_current_lex_level(void);

// Alocação/liberação de temporários ocultos na pilha (usado em choose)
int symtab_alloc_temp(void);
void symtab_free_temp(void);

// Inserção e consulta
TSymbol* ts_insert(const char *nome, TSymClass classe, TCatToken tipo, int extra, int is_ref);
TSymbol* ts_lookup(const char *nome);
TSymbol* ts_lookup_current_scope(const char *nome);

void symtab_dump_to_file(FILE *fout);

#endif