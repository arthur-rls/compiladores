#include "symtab.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "lex.h"


static TSymbol *tabela_head = NULL;

void ts_init(void) {
    // Garante que o ponteiro da lista começa limpo a cada execução
    tabela_head = NULL;
}

// Função auxiliar para imprimir na ordem de inserção cronológica
static void symtab_dump_recursivo(TSymbol *atual, FILE *fout) {
    if (atual == NULL) return;
    
    // Desce até ao fim da lista (o símbolo mais antigo)
    symtab_dump_recursivo(atual->next, fout);
    
    // Na volta da recursão, imprime com a formatação exata exigida
    const char* scope_str = (atual->escopo == 0) ? "global" : "local";
    
    // Escreve no formato: SCOPE=<descr> id="<lexema>" cat=<categ> tipo=<tipo> extra=<atrib>[cite: 1]
    fprintf(fout, "SCOPE=%-8s id=\"%-15s\" cat=%-10d tipo=%-10d extra=%d\n",
            scope_str,
            atual->nome,
            atual->classe,
            atual->tipo,
            atual->num_params);
}


void symtab_dump_to_file(FILE *fout) {
    if (fout == NULL) return;
    
    // Dispara a impressão recursiva a partir do topo da lista
    symtab_dump_recursivo(tabela_head, fout);
}

int symtab_insert(const char *nome, TSymClass classe, TCatToken tipo, int escopo) {

    TSymbol *novo_simbolo = (TSymbol *) malloc(sizeof(TSymbol));

    if (novo_simbolo == NULL) {
        return 0;
    }

    strcpy(novo_simbolo->nome, nome);
    novo_simbolo->classe = classe;
    novo_simbolo->tipo = tipo;
    novo_simbolo->escopo = escopo;
    novo_simbolo->num_params = 0;
    novo_simbolo->visivel = 1;
    novo_simbolo->next = tabela_head;
    tabela_head = novo_simbolo;

    

    return 1;
}

TSymbol* ts_lookup(const char *nome) {
    TSymbol *atual = tabela_head;

    while(atual != NULL){
        // Só devolve se o símbolo estiver visível!
        if (atual->visivel == 1 && strcmp(atual->nome, nome) == 0) {
            return atual;
        }
        atual = atual->next;
    }

    return NULL;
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

void symtab_remove_local(void) {
    TSymbol *atual = tabela_head;
    // Varre toda a lista e "apaga as luzes" das variáveis de escopo 1
    while (atual != NULL) {
        if (atual->escopo == 1) {
            atual->visivel = 0; 
        }
        atual = atual->next;
    }
}