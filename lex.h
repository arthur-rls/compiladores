#ifndef LEX_H
#define LEX_H
#include <stdio.h>

typedef enum {
    TOKEN_ERRO = 0,
    sEOF,
    sIDENTIF,       // Identificador (variáveis, nomes de funções)
    sCTEINT,        // Constante Inteira
    sCTECHAR,       // Constante Caractere
    sSTRING,        // Cadeia de Caracteres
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
    sECHO,          // echo
    sGET,           // get
    sCASE,          // case
    sOTHERWISE,     // otherwise
    sCHOOSE,        // choose
    sMATCH,         // match
    sOTHERS,        // others
    sIMPLIC,        // ->
    sFOR,           // for
    sFROM,          // from
    sTO,            // to
    sBY,            // by
    sDO,            // do
    sWHILE,         // while
    sREPEAT,        // repeat
    sUNTIL,         // until
    sATRIB,         // <<
    sSOMA,          // +
    sSUBRAT,        // - 
    sMULT,          // *
    sDIV,           // //
    sMAIOR,         // >
    sMAIORIGUAL,    // >=
    sIGUAL,         // = 
    sMENOR,         // <
    sMENORIGUAL,    // <=
    sDIFERENTE,     // ~=
    sOR,            // |
    sAND,           // &
    sNEG,           // ~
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