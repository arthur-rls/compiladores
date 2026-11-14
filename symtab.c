#include "symtab.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static TSymbol *tabela_head = NULL;
static char sub_prefix[300] = "global";
static char current_scope[320] = "global";
static int scope_level = 0;
static int block_counter = 0;

void ts_init(void) {
    tabela_head = NULL;
    strcpy(sub_prefix, "global");
    strcpy(current_scope, "global");
    scope_level = 0;
    block_counter = 0;
}

void symtab_enter_subroutine(const char *prefix, const char *nome) {
    snprintf(sub_prefix, sizeof(sub_prefix), "%s:%s", prefix, nome);
    snprintf(current_scope, sizeof(current_scope), "%s.locals", sub_prefix);
    scope_level = 1;
    block_counter = 0;
}

void symtab_enter_block(void) {
    if (scope_level >= 1) {
        block_counter++;
        scope_level++;
        snprintf(current_scope, sizeof(current_scope), "%s.block#%d", sub_prefix, block_counter);
    }
}

void symtab_exit_block(void) {
    if (scope_level > 1) {
        scope_level--;
        if (scope_level == 1) {
            snprintf(current_scope, sizeof(current_scope), "%s.locals", sub_prefix);
        }
    }
}

void symtab_exit_subroutine(void) {
    TSymbol *atual = tabela_head;
    while (atual != NULL) {
        if (atual->escopo_nivel >= 1) {
            atual->visivel = 0;
        }
        atual = atual->next;
    }
    strcpy(sub_prefix, "global");
    strcpy(current_scope, "global");
    scope_level = 0;
    block_counter = 0;
}

const char* symtab_current_scope(void) {
    return current_scope;
}

TSymbol* ts_lookup_current_scope(const char *nome) {
    TSymbol *atual = tabela_head;
    while (atual != NULL) {
        if (atual->visivel == 1 &&
            atual->escopo_nivel == scope_level &&
            strcmp(atual->nome, nome) == 0) {
            return atual;
        }
        atual = atual->next;
    }
    return NULL;
}

TSymbol* ts_lookup(const char *nome) {
    TSymbol *atual = tabela_head;
    while (atual != NULL) {
        if (atual->visivel == 1 && strcmp(atual->nome, nome) == 0) {
            return atual;
        }
        atual = atual->next;
    }
    return NULL;
}

TSymbol* ts_insert(const char *nome, TSymClass classe, TCatToken tipo, int extra, int is_ref) {
    if (ts_lookup_current_scope(nome) != NULL) {
        return NULL; // Identificador duplicado no mesmo escopo
    }

    TSymbol *novo = (TSymbol *)malloc(sizeof(TSymbol));
    if (novo == NULL) {
        return NULL;
    }

    strncpy(novo->nome, nome, sizeof(novo->nome) - 1);
    novo->nome[sizeof(novo->nome) - 1] = '\0';

    strncpy(novo->scope_name, current_scope, sizeof(novo->scope_name) - 1);
    novo->scope_name[sizeof(novo->scope_name) - 1] = '\0';

    novo->classe = classe;
    novo->tipo = tipo;
    novo->escopo_nivel = scope_level;
    novo->extra = extra;
    novo->is_ref = is_ref;
    novo->visivel = 1;
    novo->next = tabela_head;
    tabela_head = novo;

    return novo;
}

static const char* class_to_string(TSymClass classe) {
    switch (classe) {
        case CLASS_VAR:   return "var";
        case CLASS_VET:   return "vet";
        case CLASS_PARAM: return "param";
        case CLASS_PROC:  return "proc";
        case CLASS_FUNC:  return "func";
        default:          return "desconhecido";
    }
}

static const char* type_to_string(TCatToken tipo) {
    switch (tipo) {
        case sINT:   return "int";
        case sLOGIC: return "logic";
        case sCHR:   return "chr";
        default:     return "void";
    }
}

static void symtab_dump_recursivo(TSymbol *atual, FILE *fout) {
    if (atual == NULL) return;

    symtab_dump_recursivo(atual->next, fout);

    fprintf(fout, "SCOPE=%s  id=\"%s\"  cat=%s  tipo=%s  extra=%d\n",
            atual->scope_name,
            atual->nome,
            class_to_string(atual->classe),
            type_to_string(atual->tipo),
            atual->extra);
}

void symtab_dump_to_file(FILE *fout) {
    if (fout == NULL) return;
    symtab_dump_recursivo(tabela_head, fout);
}

void symtab_close(void) {
    TSymbol *atual = tabela_head;
    while (atual != NULL) {
        TSymbol *proximo = atual->next;
        free(atual);
        atual = proximo;
    }
    tabela_head = NULL;
}