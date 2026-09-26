#include "lex.h"
#include<stdio.h>
#include <ctype.h>
#include <string.h>
static FILE *arquivo = NULL;
static int linha_atual = 1;

int lex_init(const char *filename) {
    // (A sua variável global do ficheiro fonte provavelmente chama-se 'arquivo' ou 'fonte')
    arquivo = fopen(filename, "r");
    if (arquivo == NULL) {
        return 0; // Falhou a abrir
    }
    // (Qualquer outra inicialização de linha que você já tenha aqui...)
    linha_atual = 1;
    return 1; // Sucesso
}

TToken lex_next(void) {
    TToken t = {TOKEN_ERRO, "", 0};
    char caractere;
    char lexema[256];
buscar_proximo_token:
    int i = 0;
    caractere = fgetc(arquivo);

    if (caractere == EOF) {
        t.categoria = sEOF;
        t.linha = linha_atual;
        strcpy(t.lexema, "EOF");
        return t;
    }


    while(isspace(caractere)){
        if (caractere == '\n')
        {
            linha_atual++;
        }
        caractere = fgetc(arquivo);
        if (caractere == EOF) goto buscar_proximo_token;
    }

    if(isalpha(caractere)){ //é letra
        while(isalnum(caractere)){
            lexema[i] = caractere;
            i++;
            caractere = fgetc(arquivo);
        }
        lexema[i] = '\0';
        ungetc(caractere, arquivo);
    }
    else if (isdigit(caractere)){
        while(isdigit(caractere)){
            lexema[i] = caractere;
            i++;
            caractere = fgetc(arquivo);
        }
        lexema[i] = '\0';
        ungetc(caractere, arquivo);
    }
    else { // Pode ser Comentário, String ou Símbolo
        
        // Comentário de Linha
        if (caractere == '#') {
            while (caractere != '\n' && caractere != EOF) {
                caractere = fgetc(arquivo);
            }
            if (caractere == '\n') {
                linha_atual++;
            }
            goto buscar_proximo_token; // Descarta e recomeça a busca
        }
        
        // Strings
        else if (caractere == '"') {
            lexema[0] = '"';
            i = 1;
            caractere = fgetc(arquivo);
            
            while (caractere != '"' && caractere != EOF) {
                if (caractere == '\n') linha_atual++;
                lexema[i] = caractere;
                i++;
                caractere = fgetc(arquivo);
            }
            
            lexema[i] = '"';
            lexema[i + 1] = '\0';
            
            t.linha = linha_atual;
            strcpy(t.lexema, lexema);
            t.categoria = sSTRING;
            return t; // A string é retornada imediatamente
        }
        
        // 5. Símbolos Matemáticos, Delimitadores e Comentários de Bloco (/#)
        else {
            lexema[0] = caractere;
            
            if (caractere == '<' || caractere == '/' || caractere == '>' || 
                caractere == '~' || caractere == '-') {
                
                char proximo = fgetc(arquivo); // Espia o próximo caractere
                
                // É um Comentário de Bloco 
                if (caractere == '/' && proximo == '#') {
                    char anterior = 0;
                    caractere = fgetc(arquivo);
                    
                    // Procura o fecho #/
                    while (!(anterior == '#' && caractere == '/') && caractere != EOF) {
                        if (caractere == '\n') linha_atual++;
                        anterior = caractere; // Guarda o caractere atual para testar no próximo ciclo
                        caractere = fgetc(arquivo);
                    }
                    goto buscar_proximo_token; // Descarta e recomeça a busca
                }
                
                // São símbolos compostos duplos (<<, <=, //, >=, ~=, ->)?
                else if ((caractere == '<' && (proximo == '<' || proximo == '=')) || 
                         (caractere == '/' && proximo == '/') ||                    
                         (caractere == '>' && proximo == '=') ||                    
                         (caractere == '~' && proximo == '=') ||                    
                         (caractere == '-' && proximo == '>'))                      
                {
                    lexema[1] = proximo; // Consome o segundo caractere em definitivo
                    lexema[2] = '\0';    // Fecha a string
                } 
                else {
                    // Falso alarme. Não forma par. Devolve o 'proximo' para o ficheiro!
                    ungetc(proximo, arquivo);
                    lexema[1] = '\0'; 
                }
            } 
            else {
                // Símbolos de 1 único caractere (+, *, =, ;, (, etc)
                lexema[1] = '\0';
            }
        }
    }

    t.linha = linha_atual;
    strcpy(t.lexema, lexema);
    // 1. O lexema começa com uma Letra (Palavras-reservadas ou Identificadores)
    if (isalpha(lexema[0])) {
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
        else t.categoria = sIDENTIF; // Se não for nenhuma acima, é um nome criado por você
    }
    // 2. O lexema começa com um Número (Constante Inteira)
    else if (isdigit(lexema[0])) {
        t.categoria = sCTEINT;
    }
    // 3. O lexema começa com um Símbolo (Operadores e Delimitadores)
    else {
        // Testa primeiro os símbolos de 2 caracteres
        if (!strcmp(lexema, "<<")) t.categoria = sATRIB;
        else if (!strcmp(lexema, "//")) t.categoria = sDIV;
        else if (!strcmp(lexema, ">=")) t.categoria = sMAIORIGUAL;
        else if (!strcmp(lexema, "<=")) t.categoria = sMENORIGUAL;
        else if (!strcmp(lexema, "~=")) t.categoria = sDIFERENTE;
        else if (!strcmp(lexema, "->")) t.categoria = sIMPLIC;
        // Testa os de 1 caractere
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
        else t.categoria = TOKEN_ERRO; // Símbolo desconhecido
    }
    
    return t;
}

void lex_close(void) {
    if (arquivo != NULL) {
        fclose(arquivo);
    }
}

const char* lex_cat_to_string(TCatToken cat) {
    switch (cat) {
        case TOKEN_ERRO: return "TOKEN_ERRO";
        case sEOF: return "sEOF";
        
        // Identificadores e Constantes
        case sIDENTIF: return "sIDENTIF";
        case sCTEINT: return "sCTEINT";
        case sCTECHAR: return "sCTECHAR";
        case sSTRING: return "sSTRING";
        
        // Palavras-reservadas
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
        
        // Operadores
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
        
        // Delimitadores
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