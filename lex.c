#include "lex.h"
#include "diag.h"
#include <stdio.h>
#include <ctype.h>
#include <string.h>

static FILE *arquivo = NULL;
static int linha_atual = 1;

int lex_init(const char *filename) {
    arquivo = fopen(filename, "r");
    if (arquivo == NULL) {
        return 0;
    }
    linha_atual = 1;
    return 1;
}

TToken lex_next(void) {
    TToken t = {TOKEN_ERRO, "", 0};
    int caractere;
    char lexema[256];

buscar_proximo_token:
    caractere = fgetc(arquivo);

    if (caractere == EOF) {
        t.categoria = sEOF;
        t.linha = linha_atual;
        strcpy(t.lexema, "EOF");
        return t;
    }

    while (isspace(caractere)) {
        if (caractere == '\n') {
            linha_atual++;
        }
        caractere = fgetc(arquivo);
        if (caractere == EOF) goto buscar_proximo_token;
    }

    int i = 0;

    // Identificadores e palavras reservadas
    if (isalpha((unsigned char)caractere) || caractere == '_') {
        while (isalnum(caractere) || caractere == '_') {
            if (i >= 255) {
                diag_error_msg(linha_atual, "lexico", "Identificador excede o tamanho maximo de 255 caracteres.");
            }
            lexema[i++] = (char)caractere;
            caractere = fgetc(arquivo);
        }
        lexema[i] = '\0';
        if (caractere != EOF) {
            ungetc(caractere, arquivo);
        }
    }
    // Constantes inteiras
    else if (isdigit(caractere)) {
        while (isdigit(caractere)) {
            if (i >= 255) {
                diag_error_msg(linha_atual, "lexico", "Constante inteira excede o tamanho maximo de 255 digitos.");
            }
            lexema[i++] = (char)caractere;
            caractere = fgetc(arquivo);
        }
        lexema[i] = '\0';
        if (caractere != EOF) {
            ungetc(caractere, arquivo);
        }
    }
    // Comentário de linha (#...)
    else if (caractere == '#') {
        while (caractere != '\n' && caractere != EOF) {
            caractere = fgetc(arquivo);
        }
        if (caractere == '\n') {
            linha_atual++;
        }
        goto buscar_proximo_token;
    }
    // Literal String ("...")
    else if (caractere == '"') {
        int linha_inicio = linha_atual;
        lexema[0] = '"';
        i = 1;
        caractere = fgetc(arquivo);

        while (caractere != '"' && caractere != EOF) {
            if (caractere == '\n') {
                diag_error_msg(linha_inicio, "lexico", "Cadeia de caracteres (string) nao fechada antes do fim da linha.");
            }
            if (caractere == '\\') {
                int esc = fgetc(arquivo);
                if (esc == EOF || esc == '\n') {
                    diag_error_msg(linha_inicio, "lexico", "Sequencia de escape incompleta na string.");
                }
                if (i >= 253) {
                    diag_error_msg(linha_inicio, "lexico", "Cadeia de caracteres (string) excede 255 caracteres.");
                }
                lexema[i++] = '\\';
                lexema[i++] = (char)esc;
                caractere = fgetc(arquivo);
                continue;
            }
            if (i >= 254) {
                diag_error_msg(linha_inicio, "lexico", "Cadeia de caracteres (string) excede 255 caracteres.");
            }
            lexema[i++] = (char)caractere;
            caractere = fgetc(arquivo);
        }

        if (caractere == EOF) {
            diag_error_msg(linha_inicio, "lexico", "Cadeia de caracteres (string) nao fechada antes do fim do arquivo.");
        }

        lexema[i++] = '"';
        lexema[i] = '\0';

        t.linha = linha_inicio;
        strcpy(t.lexema, lexema);
        t.categoria = sSTRING;
        return t;
    }
    // Literal Caractere ('x' ou '\n')
    else if (caractere == '\'') {
        int linha_inicio = linha_atual;
        int ch = fgetc(arquivo);

        if (ch == EOF || ch == '\n' || ch == '\'') {
            diag_error_msg(linha_inicio, "lexico", "Constante caractere vazia ou malformada.");
        }

        if (ch == '\\') {
            int esc = fgetc(arquivo);
            if (esc == EOF || esc == '\n') {
                diag_error_msg(linha_inicio, "lexico", "Sequencia de escape malformada em constante caractere.");
            }
            int fecha = fgetc(arquivo);
            if (fecha != '\'') {
                diag_error_msg(linha_inicio, "lexico", "Constante caractere deve fechar com aspas simples (').");
            }
            lexema[0] = '\'';
            lexema[1] = '\\';
            lexema[2] = (char)esc;
            lexema[3] = '\'';
            lexema[4] = '\0';
        } else {
            int fecha = fgetc(arquivo);
            if (fecha != '\'') {
                diag_error_msg(linha_inicio, "lexico", "Constante caractere deve conter exatamente um caractere e fechar com aspas simples (').");
            }
            lexema[0] = '\'';
            lexema[1] = (char)ch;
            lexema[2] = '\'';
            lexema[3] = '\0';
        }

        t.linha = linha_inicio;
        strcpy(t.lexema, lexema);
        t.categoria = sCTECHAR;
        return t;
    }
    // Operadores, delimitadores e comentário de bloco (/# ... #/)
    else {
        lexema[0] = (char)caractere;

        if (caractere == '<' || caractere == '/' || caractere == '>' ||
            caractere == '~' || caractere == '-') {

            int proximo = fgetc(arquivo);

            // Comentário de bloco /# ... #/
            if (caractere == '/' && proximo == '#') {
                int linha_inicio = linha_atual;
                int anterior = 0;
                caractere = fgetc(arquivo);

                while (!(anterior == '#' && caractere == '/') && caractere != EOF) {
                    if (caractere == '\n') linha_atual++;
                    anterior = caractere;
                    caractere = fgetc(arquivo);
                }

                if (caractere == EOF) {
                    diag_error_msg(linha_inicio, "lexico", "Comentario de bloco '/#' nao fechado antes do fim do arquivo.");
                }
                goto buscar_proximo_token;
            }
            // Operadores compostos de 2 caracteres
            else if ((caractere == '<' && (proximo == '<' || proximo == '=')) ||
                     (caractere == '/' && proximo == '/') ||
                     (caractere == '>' && proximo == '=') ||
                     (caractere == '~' && proximo == '=') ||
                     (caractere == '-' && proximo == '>')) {
                lexema[1] = (char)proximo;
                lexema[2] = '\0';
            } else {
                if (proximo != EOF) {
                    ungetc(proximo, arquivo);
                }
                lexema[1] = '\0';
            }
        } else {
            lexema[1] = '\0';
        }
    }

    // Classificação final do token
    t.linha = linha_atual;
    strcpy(t.lexema, lexema);

    if (isalpha((unsigned char)lexema[0]) || lexema[0] == '_') {
        if (!strcmp(lexema, "globvars")) t.categoria = sGLOBVARS;
        else if (!strcmp(lexema, "locvars")) t.categoria = sLOCVARS;
        else if (!strcmp(lexema, "is")) t.categoria = sKIND;
        else if (!strcmp(lexema, "int")) t.categoria = sINT;
        else if (!strcmp(lexema, "logic")) t.categoria = sLOGIC;
        else if (!strcmp(lexema, "chr")) t.categoria = sCHR;
        else if (!strcmp(lexema, "proc")) t.categoria = sPROC;
        else if (!strcmp(lexema, "func")) t.categoria = sFUNC;
        else if (!strcmp(lexema, "ref")) t.categoria = sREF;
        else if (!strcmp(lexema, "return")) t.categoria = sRETURN;
        else if (!strcmp(lexema, "start")) t.categoria = sSTART;
        else if (!strcmp(lexema, "end")) t.categoria = sEND;
        else if (!strcmp(lexema, "echo")) t.categoria = sECHO;
        else if (!strcmp(lexema, "get")) t.categoria = sGET;
        else if (!strcmp(lexema, "case")) t.categoria = sCASE;
        else if (!strcmp(lexema, "otherwise")) t.categoria = sOTHERWISE;
        else if (!strcmp(lexema, "choose")) t.categoria = sCHOOSE;
        else if (!strcmp(lexema, "match")) t.categoria = sMATCH;
        else if (!strcmp(lexema, "others")) t.categoria = sOTHERS;
        else if (!strcmp(lexema, "for")) t.categoria = sFOR;
        else if (!strcmp(lexema, "from")) t.categoria = sFROM;
        else if (!strcmp(lexema, "to")) t.categoria = sTO;
        else if (!strcmp(lexema, "by")) t.categoria = sBY;
        else if (!strcmp(lexema, "do")) t.categoria = sDO;
        else if (!strcmp(lexema, "while")) t.categoria = sWHILE;
        else if (!strcmp(lexema, "repeat")) t.categoria = sREPEAT;
        else if (!strcmp(lexema, "until")) t.categoria = sUNTIL;
        else t.categoria = sIDENTIF;
    } else if (isdigit((unsigned char)lexema[0])) {
        t.categoria = sCTEINT;
    } else {
        if (!strcmp(lexema, "<<")) t.categoria = sATRIB;
        else if (!strcmp(lexema, "//")) t.categoria = sDIV;
        else if (!strcmp(lexema, ">=")) t.categoria = sMAIORIGUAL;
        else if (!strcmp(lexema, "<=")) t.categoria = sMENORIGUAL;
        else if (!strcmp(lexema, "~=")) t.categoria = sDIFERENTE;
        else if (!strcmp(lexema, "->")) t.categoria = sIMPLIC;
        else if (lexema[0] == '+') t.categoria = sSOMA;
        else if (lexema[0] == '-') t.categoria = sSUBRAT;
        else if (lexema[0] == '*') t.categoria = sMULT;
        else if (lexema[0] == '=') t.categoria = sIGUAL;
        else if (lexema[0] == '>') t.categoria = sMAIOR;
        else if (lexema[0] == '<') t.categoria = sMENOR;
        else if (lexema[0] == '|') t.categoria = sOR;
        else if (lexema[0] == '&') t.categoria = sAND;
        else if (lexema[0] == '~') t.categoria = sNEG;
        else if (lexema[0] == ';') t.categoria = sPONTOVIRG;
        else if (lexema[0] == ',') t.categoria = sVIRGULA;
        else if (lexema[0] == ':') t.categoria = sDOISPONTOS;
        else if (lexema[0] == '(') t.categoria = sABREPAR;
        else if (lexema[0] == ')') t.categoria = sFECHAPAR;
        else if (lexema[0] == '[') t.categoria = sABRECOL;
        else if (lexema[0] == ']') t.categoria = sFECHACOL;
        else {
            char msg[320];
            snprintf(msg, sizeof(msg), "Simbolo ou caractere invalido '%s'.", lexema);
            diag_error_msg(linha_atual, "lexico", msg);
        }
    }

    return t;
}

void lex_close(void) {
    if (arquivo != NULL) {
        fclose(arquivo);
        arquivo = NULL;
    }
}

const char* lex_cat_to_string(TCatToken cat) {
    switch (cat) {
        case TOKEN_ERRO: return "TOKEN_ERRO";
        case sEOF: return "sEOF";
        case sIDENTIF: return "sIDENTIF";
        case sCTEINT: return "sCTEINT";
        case sCTECHAR: return "sCTECHAR";
        case sSTRING: return "sSTRING";
        case sGLOBVARS: return "sGLOBVARS";
        case sLOCVARS: return "sLOCVARS";
        case sKIND: return "sKIND";
        case sINT: return "sINT";
        case sLOGIC: return "sLOGIC";
        case sCHR: return "sCHR";
        case sPROC: return "sPROC";
        case sFUNC: return "sFUNC";
        case sREF: return "sREF";
        case sRETURN: return "sRETURN";
        case sSTART: return "sSTART";
        case sEND: return "sEND";
        case sECHO: return "sECHO";
        case sGET: return "sGET";
        case sCASE: return "sCASE";
        case sOTHERWISE: return "sOTHERWISE";
        case sCHOOSE: return "sCHOOSE";
        case sMATCH: return "sMATCH";
        case sOTHERS: return "sOTHERS";
        case sIMPLIC: return "sIMPLIC";
        case sFOR: return "sFOR";
        case sFROM: return "sFROM";
        case sTO: return "sTO";
        case sBY: return "sBY";
        case sDO: return "sDO";
        case sWHILE: return "sWHILE";
        case sREPEAT: return "sREPEAT";
        case sUNTIL: return "sUNTIL";
        case sATRIB: return "sATRIB";
        case sSOMA: return "sSOMA";
        case sSUBRAT: return "sSUBRAT";
        case sMULT: return "sMULT";
        case sDIV: return "sDIV";
        case sMAIOR: return "sMAIOR";
        case sMAIORIGUAL: return "sMAIORIGUAL";
        case sIGUAL: return "sIGUAL";
        case sMENOR: return "sMENOR";
        case sMENORIGUAL: return "sMENORIGUAL";
        case sDIFERENTE: return "sDIFERENTE";
        case sOR: return "sOR";
        case sAND: return "sAND";
        case sNEG: return "sNEG";
        case sPONTOVIRG: return "sPONTOVIRG";
        case sVIRGULA: return "sVIRGULA";
        case sDOISPONTOS: return "sDOISPONTOS";
        case sABREPAR: return "sABREPAR";
        case sFECHAPAR: return "sFECHAPAR";
        case sABRECOL: return "sABRECOL";
        case sFECHACOL: return "sFECHACOL";
        default: return "DESCONHECIDO";
    }
}