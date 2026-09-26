#ifndef SYMTAB_H
#define SYMTAB_H
#define MAX_PARAMS 10

#include "lex.h" // Para usar as categorias como sINT, sLOGIC, sCHR

// Indica a natureza do símbolo guardado
typedef enum {
    CLASS_VAR,   // Variável simples ou vetor
    CLASS_PROC,  // Procedimento (não tem tipo de retorno)
    CLASS_FUNC   // Função (tem tipo de retorno)
} TSymClass;

// O registo completo de um símbolo
typedef struct TSymbol{
    char nome[256];      // O lexema (nome da variável ou função)
    TSymClass classe;    // Se é variável, função ou procedimento
    TCatToken tipo;      // O tipo de dados (sINT, sLOGIC, sCHR)
    int escopo;          // 0 para Global, 1 para Local
    int num_params;
    TCatToken params[MAX_PARAMS];
    int endereco;        // (Opcional por agora) Posição na memória/pilha
    int visivel; // 1 = ativa, 0 = ocultada pelo fim do escopo
    struct TSymbol *next;
} TSymbol;

// Interface pública do módulo
int symtab_insert(const char *nome, TSymClass classe, TCatToken tipo, int escopo);
TSymbol* ts_lookup(const char *nome);
void symtab_remove_local(void);
void ts_init(void);
void symtab_close(void);
void symtab_dump_to_file(FILE *fout);

#endif