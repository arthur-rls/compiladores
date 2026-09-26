#ifndef LEX_H
#define LEX_H
#include <stdio.h>

typedef enum {
    TOKEN_ERRO = 0,
    sEOF,           // Necessidade técnica do compilador para Fim de Arquivo

    
    // Identificadores e Constantes literais
    sIDENTIF,       // Identificador (variáveis, nomes de funções)
    sCTEINT,        // Constante Inteira
    sCTECHAR,       // Constante Caractere
    sSTRING,        // Cadeia de Caracteres

    // Palavras-reservadas de Estrutura e Declaração
    sGLOBVARS,      // globvars
    sLOCVARS,       // locvars
    sKIND,          // is (usado na declaração de variáveis)
    sINT,           // int
    sLOGIC,         // logic
    sCHR,           // chr
    sPROC,          // proc
    sFUNC,          // func
    sREF,           // ref
    sRETURN,        // return
    sSTART,         // start
    sEND,           // end

    // Palavras-reservadas de I/O
    sECHO,          // echo
    sGET,           // get

    // Palavras-reservadas de Decisão
    sCASE,          // case
    sOTHERWISE,     // otherwise
    sCHOOSE,        // choose
    sMATCH,         // match
    sOTHERS,        // others
    sIMPLIC,        // -> (Implicação no choose)

    // Palavras-reservadas de Repetição
    sFOR,           // for
    sFROM,          // from
    sTO,            // to
    sBY,            // by
    sDO,            // do
    sWHILE,         // while
    sREPEAT,        // repeat
    sUNTIL,         // until

    // Operadores Aritméticos e de Atribuição
    sATRIB,         // <<
    sSOMA,          // +
    sSUBRAT,        // - (Usado tanto para unário quanto para binário)
    sMULT,          // *
    sDIV,           // //

    // Operadores Relacionais
    sMAIOR,         // >
    sMAIORIGUAL,    // >=
    sIGUAL,         // = (Note que a igualdade em SLAC² é '=' e não '==')
    sMENOR,         // <
    sMENORIGUAL,    // <=
    sDIFERENTE,     // ~=

    // Operadores Lógicos
    sOR,            // |
    sAND,           // &
    sNEG,           // ~

    // --- Delimitadores ---
    // A gramática usa literais (";", "(", ")", etc.), mas o Lexer precisa
    // retornar um código inteiro. Abaixo estão os nomes lógicos para eles:
    sPONTOVIRG,     // ;
    sVIRGULA,       // ,
    sDOISPONTOS,    // :
    sABREPAR,       // (
    sFECHAPAR,      // )
    sABRECOL,       // [
    sFECHACOL,       // ]

} TCatToken;

typedef struct {
    TCatToken categoria;
    char lexema[256];
    int linha;
} TToken;

int lex_init(const char *filename);
TToken lex_next(void);
const char* lex_cat_to_string(TCatToken cat);
void lex_close(void);

#endif