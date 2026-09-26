#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include "lex.h"
#include "symtab.h"
#include "diag.h"
#include <string.h>
#include "log.h"

TSymbol* subrotina_atual = NULL;
static TToken token_atual;

static void next_token(void) {
    token_atual = lex_next();
    log_write_token(token_atual); // O token lido é imediatamente gravado no .tk
}

// O coração do Parser: verifica se a gramática bate certo
static void match(TCatToken esperado) {
    if (token_atual.categoria == esperado) {
        next_token(); 
    } else {
        // Usa lex_cat_to_string para converter 'esperado' em texto e adiciona o ';' no final
        diag_error(token_atual.linha, lex_cat_to_string(esperado), token_atual.lexema);
        exit(EXIT_FAILURE); 
    }
}

// Protótipos das funções da gramática

static void parse_gvars(void);
static void parse_subs(void);
static void parse_princ(void);
static void parse_decls(int escopo);
static void parse_type(void);
static TCatToken parse_param(void);
static void parse_bco(void);
static void parse_cmd(void);
static void parse_echo(void);
static void parse_get(void);
static void parse_case(void);
static void parse_chse(void);
static void parse_for(void);
static void parse_while(void);
static void parse_repeat(void);
static void parse_return(void);
static void parse_call(TSymbol* subrotina);
static void parse_atr(TSymbol* recebedor); // <-- Recebe o símbolo!
static TCatToken parse_elem(void);
static TCatToken parse_expr(void);
static TCatToken parse_elogc(void);
static TCatToken parse_erlac(void);
static TCatToken parse_earit(void);
static TCatToken parse_earip(void);
static TCatToken parse_fact(void);
static void parse_vetr(void);
static void parse_mlst(void);
static void parse_mtch(void);
static void parse_mvlrs(void);
static void parse_othr(void);
static void parse_proc_normal(void);

// Regra: <prg> ::= [<gvars>] {<subs>} <princ>
void parser_parse(void) {
    next_token(); 
    
    if (token_atual.categoria == sGLOBVARS) {
        parse_gvars();
    }
    
    // Laço unificado para lidar com funções, procs normais e o proc main
    while (token_atual.categoria == sFUNC || token_atual.categoria == sPROC) {
        if (token_atual.categoria == sFUNC) {
            parse_subs(); // É uma função, caminho seguro
        } else {
            // É um PROC. Consumimos a palavra 'proc' para poder ver o nome
            match(sPROC);
            
            // Agora sim, o token_atual é o nome (sIDENTIF)!
            if (strcmp(token_atual.lexema, "main") == 0) {
                parse_princ(); // Era o main! Trata e sai.
                break; // O main é sempre a última coisa do programa
            } else {
                parse_proc_normal(); // Era uma sub-rotina normal
            }
        }
    }
    
    match(sEOF);
    printf("SUCESSO: O codigo fonte respeita a gramatica SLAC2!\n");
}

// --- ESQUELETOS DAS REGRAS (Vamos preenchê-los um por um) ---

static void parse_gvars(void) {
    // Por enquanto, apenas consumimos a palavra 'globvars'
    match(sGLOBVARS);
    printf("-> Bloco de variaveis globais detetado.\n");
    parse_decls(0);
    printf("-> Bloco de variaveis globais processado com sucesso.\n");
}

static void parse_subs(void) {
    match(sFUNC);
    
    // 1. Regista o nome da função
    char nome_func[256];
    strcpy(nome_func, token_atual.lexema);
    match(sIDENTIF);
    
    // Insere a função com um tipo provisório (0)
    symtab_insert(nome_func, CLASS_FUNC, 0, 0); 
    subrotina_atual = ts_lookup(nome_func); // Aponta o contexto para esta função!

    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        // 2. Regista os parâmetros
        subrotina_atual->params[subrotina_atual->num_params++] = parse_param(); 
        
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            subrotina_atual->params[subrotina_atual->num_params++] = parse_param(); 
        }
    }
    match(sFECHAPAR);
    match(sDOISPONTOS); 
    
    // 3. Captura o tipo de retorno real e atualiza na tabela
    TCatToken tipo_retorno = token_atual.categoria;
    parse_type();
    subrotina_atual->tipo = tipo_retorno;

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls(1);
        while(token_atual.categoria == sIDENTIF) {
            parse_decls(1);
        }
    }
    
    parse_bco();
    
    // 4. Limpa a memória das variáveis locais após o bloco acabar!
    symtab_remove_local(); 
    subrotina_atual = NULL; // Sai do contexto da função
}

static void parse_proc_normal(void) {
    // 1. Captura o nome do procedimento ANTES do match
    char nome_proc[256];
    strcpy(nome_proc, token_atual.lexema);
    match(sIDENTIF);
    
    // 2. Insere na tabela de símbolos (Classe PROC, Tipo 0/vazio, Escopo Global)
    symtab_insert(nome_proc, CLASS_PROC, 0, 0); 
    TSymbol* proc_atual = ts_lookup(nome_proc);
    
    // Se já tiver criado o ponteiro global para a promessa de retorno, atualize-o aqui:
    // subrotina_atual = proc_atual; 

    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        // 3. Regista o primeiro parâmetro na estrutura do proc
        proc_atual->params[proc_atual->num_params++] = parse_param();
        
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            // Regista os restantes parâmetros
            proc_atual->params[proc_atual->num_params++] = parse_param();
        }
    }
    match(sFECHAPAR);
    // PROCEDIMENTOS NÃO TÊM sDOISPONTOS NEM TIPO!

    // Tratamento correto das variáveis locais
    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls(1);
        while(token_atual.categoria == sIDENTIF) {
            parse_decls(1);
        }
    }
    
    parse_bco();
    symtab_remove_local();
}

static TCatToken parse_param(void) {
    match(sREF); 
    
    // 1. Salva o nome do parâmetro antes de o consumir
    char nome_param[256];
    strcpy(nome_param, token_atual.lexema);
    match(sIDENTIF);
    
    match(sPONTOVIRG); 
    
    // 2. Descobre o tipo
    TCatToken tipo_parametro = token_atual.categoria; 
    parse_type();
    
    // 3. Insere o parâmetro na Tabela de Símbolos como variável local (escopo 1)
    symtab_insert(nome_param, CLASS_VAR, tipo_parametro, 1);
    
    return tipo_parametro;
}

static void parse_bco(void) {
    match(sSTART);
    while(token_atual.categoria != sEND){
        parse_cmd();
        match(sPONTOVIRG);
    }
    match(sEND);
}

static void parse_cmd(void){
    if(token_atual.categoria == sECHO){
        parse_echo();
    }
    else if(token_atual.categoria == sGET){
        parse_get();
    }
    else if(token_atual.categoria == sCASE){
        parse_case();
    }
    else if(token_atual.categoria == sCHOOSE){
        parse_chse();
    }
    else if(token_atual.categoria == sFOR){
        parse_for();
    }
    else if(token_atual.categoria == sWHILE){
        parse_while();
    }
    else if(token_atual.categoria == sREPEAT){
        parse_repeat();
    }
    else if(token_atual.categoria == sIDENTIF){
        TSymbol* atual = ts_lookup(token_atual.lexema);
        if(atual != NULL){
            match(sIDENTIF);
        } else {
            printf("ERRO SEMANTICO [Linha %d]: Variavel '%s' nunca declarada.\n", token_atual.linha, token_atual.lexema);
            exit(EXIT_FAILURE);
        }
        
        if(token_atual.categoria == sABREPAR){
            if(token_atual.categoria == sABREPAR){
                parse_call(atual); // Passe a variável para dentro!
            }
        }
        else if(token_atual.categoria == sATRIB){
            parse_atr(atual); // Passa a variável guardada!
        }
        else if(token_atual.categoria == sABRECOL){
            parse_vetr();
        }
    }
    else if(token_atual.categoria == sRETURN){
        parse_return();
    }
    else{
        printf("ERRO SINTATICO [Linha %d]: Valor inesperado.\n", token_atual.linha);
        exit(EXIT_FAILURE);
    }
}

static void parse_vetr(void){
    match(sABRECOL);
    if(token_atual.categoria == sCTEINT) {match(sCTEINT);}
    else if(token_atual.categoria == sIDENTIF) {match(sIDENTIF);}
    else{
        printf("ERRO SINTATICO [Linha %d]: Valor inesperado.\n", token_atual.linha);
        exit(EXIT_FAILURE);
    }
    match(sFECHACOL);
}

static void parse_echo(void) {
    match(sECHO);
    match(sABREPAR);
    parse_expr(); // Alterado
    while (token_atual.categoria == sVIRGULA) {
        match(sVIRGULA);
        parse_expr(); // Alterado
    }
    match(sFECHAPAR);
}

static void parse_get(void){
    match(sGET);
    match(sABREPAR);
    TSymbol* atual = ts_lookup(token_atual.lexema);
    if(atual != NULL){
        match(sIDENTIF);
    }
    else{
        printf("ERRO SEMÂNTICO [Linha %d]: Variável %s nunca declarada.\n", token_atual.linha, token_atual.lexema);
        exit(EXIT_FAILURE);
    }
    if(token_atual.categoria == sABRECOL) parse_vetr();
    match(sFECHAPAR);
}

static void parse_case(void){
    match(sCASE);
    match(sABREPAR);
    parse_expr();
    match(sFECHAPAR);
    parse_cmd();
    while (token_atual.categoria == sOTHERWISE){
        match(sOTHERWISE);
        parse_cmd();
    }
    match(sEND);
}

static void parse_princ(void) {
    // O match(sPROC) já foi feito, e sabemos que o nome é "main"
    match(sIDENTIF); // Consome o 'main'
    match(sABREPAR);
    match(sFECHAPAR);
    
    printf("-> Bloco principal (main) detetado.\n");
    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        
        // Lê a primeira declaração (obrigatória após o locvars)
        parse_decls(1); 
        
        // Continua a ler as próximas declarações enquanto o token for um identificador
        while (token_atual.categoria == sIDENTIF) {
            parse_decls(1);
        }
    }
    
    parse_bco();
    symtab_remove_local();
}

static void parse_type(void){
    if (token_atual.categoria == sINT) {
        match(sINT);
    } 
    else if (token_atual.categoria == sLOGIC) {
        match(sLOGIC);
    } 
    else if (token_atual.categoria == sCHR) {
        match(sCHR);
    } 
    else {
        // Se chegou aqui, o tipo é inválido! Disparamos o erro manualmente.
        printf("ERRO SINTATICO [Linha %d]: Esperava um tipo (int, logic ou chr), mas encontrou '%s'\n", 
               token_atual.linha, token_atual.lexema);
        exit(EXIT_FAILURE);
    }

    if (token_atual.categoria == sABRECOL) {
        match(sABRECOL);   // Consome o '['
        match(sCTEINT);    // Consome o número (o tamanho do vetor)
        match(sFECHACOL);  // Consome o ']'
    }
}


static void parse_decls(int escopo){
    char vars_temporarias[20][256]; 
    int total_vars = 0;
    strcpy(vars_temporarias[total_vars++], token_atual.lexema);
    match(sIDENTIF);
    while(token_atual.categoria == sVIRGULA){
        match(sVIRGULA);
        strcpy(vars_temporarias[total_vars++], token_atual.lexema);
        match(sIDENTIF);
    }
    match(sKIND);
    TCatToken tipo_da_linha = token_atual.categoria; 
    parse_type();
    
    for (int i = 0; i < total_vars; i++) {
        symtab_insert(vars_temporarias[i],  CLASS_VAR, tipo_da_linha, escopo);
        
    }
    
    match(sPONTOVIRG);
}

static void parse_chse(void) {
    match(sCHOOSE);
    match(sABREPAR);
    parse_expr();
    match(sFECHAPAR);
    parse_mlst();
    match(sEND);
}

static void parse_mlst(void) {
    parse_mtch();
    while (token_atual.categoria == sMATCH) {
        parse_mtch();
    }
    if (token_atual.categoria == sOTHERS) {
        parse_othr();
    }
}

static void parse_mtch(void) {
    match(sMATCH);
    parse_mvlrs();
    match(sIMPLIC);
    parse_cmd();
    match(sPONTOVIRG);
}

static void parse_mvlrs(void) {
    match(sCTEINT);
    while (token_atual.categoria == sVIRGULA) {
        match(sVIRGULA);
        match(sCTEINT);
    }
}

static void parse_othr(void) {
    match(sOTHERS);
    match(sIMPLIC);
    parse_cmd();
    match(sPONTOVIRG);
}

static void parse_for(void) {
    match(sFOR);
    TSymbol* atual = ts_lookup(token_atual.lexema);
    if(atual != NULL){
        if (atual->tipo != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: O contador do 'for' ('%s') deve ser do tipo int.\n", token_atual.linha, token_atual.lexema);
            exit(EXIT_FAILURE);
        }
        match(sIDENTIF);
    }
    else{
        printf("ERRO SEMÂNTICO [Linha %d]: Variável %s nunca declarada.\n", token_atual.linha, token_atual.lexema);
        exit(EXIT_FAILURE);
    }
    match(sFROM);
    
    // Pode ser ID ou Constante
    if (token_atual.categoria == sIDENTIF) {
        TSymbol* limite_inicio = ts_lookup(token_atual.lexema);
        if (limite_inicio == NULL || limite_inicio->tipo != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: O limite de inicio deve ser uma variavel do tipo int.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        match(sIDENTIF);
    } else {
        match(sCTEINT);
    }
    
    match(sTO);
    
    if (token_atual.categoria == sIDENTIF) {
        TSymbol* limite_fim = ts_lookup(token_atual.lexema);
        if (limite_fim == NULL || limite_fim->tipo != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: O limite final deve ser uma variavel do tipo int.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        match(sIDENTIF);
    } else {
        match(sCTEINT);
    }
    
    // Passo opcional
    if (token_atual.categoria == sBY) {
        match(sBY);
        match(sCTEINT);
    }
    
    match(sDO);
    parse_cmd();
}

static void parse_while(void) {
    match(sWHILE);
    match(sABREPAR);
    TCatToken tipo_condicao = parse_expr();
    if (tipo_condicao != sLOGIC) {
        printf("ERRO SEMANTICO [Linha %d]: A condicao do 'while' deve ser uma expressao logica.\n", token_atual.linha);
        exit(EXIT_FAILURE);
    }
    match(sFECHAPAR);
    match(sDO);
    parse_cmd();
}

static void parse_repeat(void) {
    match(sREPEAT);
    
    // Repete os comandos até encontrar o sUNTIL
    while (token_atual.categoria != sUNTIL) {
        parse_cmd();
        match(sPONTOVIRG);
    }
    
    match(sUNTIL);
    match(sABREPAR);
    TCatToken tipo_condicao = parse_expr();
    if (tipo_condicao != sLOGIC) {
        printf("ERRO SEMANTICO [Linha %d]: A condicao do 'repeat until' deve ser uma expressao logica.\n", token_atual.linha);
        exit(EXIT_FAILURE);
    }
    match(sFECHAPAR);
}

static void parse_return(void) {
    match(sRETURN);
    TCatToken tipo_retornado = parse_expr(); 
    
    // Verifica se o return está dentro de uma função (e não no escopo global ou proc sem retorno)
    if (subrotina_atual != NULL) {
        if (subrotina_atual->classe == CLASS_FUNC && tipo_retornado != subrotina_atual->tipo) {
            printf("ERRO SEMANTICO [Linha %d]: Retorno incompativel. A funcao '%s' espera devolver %s.\n", 
                   token_atual.linha, subrotina_atual->nome, lex_cat_to_string(subrotina_atual->tipo));
            exit(EXIT_FAILURE);
        } else if (subrotina_atual->classe == CLASS_PROC) {
            printf("ERRO SEMANTICO [Linha %d]: Procedimentos (proc) nao podem ter retorno de valores.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
    }
}

TCatToken parse_expr(void) {
    TCatToken tipo_esq = parse_elogc();
    
    while (token_atual.categoria == sOR) {
        if (tipo_esq != sLOGIC) {
            printf("ERRO SEMANTICO [Linha %d]: Operador OR exige tipo logic.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        match(sOR);
        TCatToken tipo_dir = parse_elogc();
        if (tipo_dir != sLOGIC) {
            printf("ERRO SEMANTICO [Linha %d]: Operador OR exige tipo logic.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        tipo_esq = sLOGIC; // O resultado de um OR é logic
    }
    return tipo_esq;
}

static TCatToken parse_elogc(void) {
    TCatToken tipo_esq = parse_erlac();
    
    while (token_atual.categoria == sAND) {
        if (tipo_esq != sLOGIC) {
            printf("ERRO SEMANTICO [Linha %d]: Operador AND exige tipo logic.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        match(sAND);
        TCatToken tipo_dir = parse_erlac();
        if (tipo_dir != sLOGIC) {
            printf("ERRO SEMANTICO [Linha %d]: Operador AND exige tipo logic.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        tipo_esq = sLOGIC; // O resultado de um AND é logic
    }
    return tipo_esq;
}

static TCatToken parse_erlac(void) {
    TCatToken tipo_esq = parse_earit();
    
    while (token_atual.categoria == sMAIOR || token_atual.categoria == sMAIORIGUAL ||
           token_atual.categoria == sIGUAL || token_atual.categoria == sMENOR ||
           token_atual.categoria == sMENORIGUAL || token_atual.categoria == sDIFERENTE) {
        
        // Consome o operador
        if (token_atual.categoria == sMAIOR) match(sMAIOR);
        else if (token_atual.categoria == sMAIORIGUAL) match(sMAIORIGUAL);
        else if (token_atual.categoria == sIGUAL) match(sIGUAL);
        else if (token_atual.categoria == sMENOR) match(sMENOR);
        else if (token_atual.categoria == sMENORIGUAL) match(sMENORIGUAL);
        else match(sDIFERENTE);
        
        TCatToken tipo_dir = parse_earit();
        
        if (tipo_esq != tipo_dir) {
            printf("ERRO SEMANTICO [Linha %d]: Comparacao entre tipos incompativeis.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        // O resultado de qualquer comparação relacional (ex: 5 > 3) é LOGIC
        tipo_esq = sLOGIC; 
    }
    return tipo_esq;
}

static TCatToken parse_earit(void) {
    TCatToken tipo_esq = parse_earip();
    
    while (token_atual.categoria == sSOMA || token_atual.categoria == sSUBRAT) {
        if (tipo_esq != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: Soma/Subtracao exige numeros inteiros.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        
        if (token_atual.categoria == sSOMA) match(sSOMA);
        else match(sSUBRAT);
        
        TCatToken tipo_dir = parse_earip();
        
        if (tipo_dir != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: Soma/Subtracao exige numeros inteiros.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        tipo_esq = sINT; // O resultado de inteiros é um inteiro
    }
    return tipo_esq;
}

static TCatToken parse_earip(void) {
    TCatToken tipo_esq = parse_fact();
    
    while (token_atual.categoria == sMULT || token_atual.categoria == sDIV) {
        if (tipo_esq != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: Multiplicacao/Divisao exige numeros inteiros.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        
        if (token_atual.categoria == sMULT) match(sMULT);
        else match(sDIV);
        
        TCatToken tipo_dir = parse_fact();
        
        if (tipo_dir != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: Multiplicacao/Divisao exige numeros inteiros.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        tipo_esq = sINT;
    }
    return tipo_esq;
}

TCatToken parse_fact(void) {
    if (token_atual.categoria == sNEG) { // Negação Lógica
        match(sNEG);
        TCatToken tipo = parse_fact();
        if (tipo != sLOGIC) {
            printf("ERRO SEMANTICO [Linha %d]: Negacao (NEG) exige tipo logic.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        return sLOGIC;
        
    } else if (token_atual.categoria == sSUBRAT) { // Menos Unário (ex: -5)
        match(sSUBRAT);
        TCatToken tipo = parse_fact();
        if (tipo != sINT) {
            printf("ERRO SEMANTICO [Linha %d]: Menos unario exige numero inteiro.\n", token_atual.linha);
            exit(EXIT_FAILURE);
        }
        return sINT;
        
    } else if (token_atual.categoria == sABREPAR) {
        match(sABREPAR);
        TCatToken tipo = parse_expr(); // Resolve a expressão entre parênteses
        match(sFECHAPAR);
        return tipo;
        
    } else {
        return parse_elem(); // Elemento base propaga o seu próprio tipo
    }
}

static void parse_call(TSymbol* subrotina) {
    if (subrotina->classe != CLASS_FUNC && subrotina->classe != CLASS_PROC) {
        printf("ERRO SEMANTICO [Linha %d]: '%s' nao e uma sub-rotina.\n", token_atual.linha, subrotina->nome);
        exit(EXIT_FAILURE);
    }

    match(sABREPAR);
    int arg_idx = 0;
    
    if (token_atual.categoria != sFECHAPAR) {
        // Avalia o 1º argumento e compara com o tipo exigido
        TCatToken tipo_arg = parse_expr(); 
        if (arg_idx < subrotina->num_params && tipo_arg != subrotina->params[arg_idx]) {
            printf("ERRO SEMANTICO [Linha %d]: Tipo do argumento %d incompativel em '%s'.\n", token_atual.linha, arg_idx + 1, subrotina->nome);
            exit(EXIT_FAILURE);
        }
        arg_idx++;
        
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            tipo_arg = parse_expr();
            
            if (arg_idx < subrotina->num_params && tipo_arg != subrotina->params[arg_idx]) {
                printf("ERRO SEMANTICO [Linha %d]: Tipo do argumento %d incompativel.\n", token_atual.linha, arg_idx + 1);
                exit(EXIT_FAILURE);
            }
            arg_idx++;
        }
    }
    match(sFECHAPAR);
    
    // Verificação final: Passou a quantidade certa de parâmetros?
    if (arg_idx != subrotina->num_params) {
        printf("ERRO SEMANTICO [Linha %d]: A funcao '%s' espera %d parametros, mas recebeu %d.\n", 
               token_atual.linha, subrotina->nome, subrotina->num_params, arg_idx);
        exit(EXIT_FAILURE);
    }
}


static void parse_atr(TSymbol* recebedor) {
    match(sATRIB);
    TCatToken tipo_expressao = parse_expr(); // Calcula tudo à direita
    
    if (recebedor->tipo != tipo_expressao) {
        printf("ERRO SEMANTICO [Linha %d]: Tentativa de atribuir um tipo incompativel a '%s'.\n", token_atual.linha, recebedor->nome);
        exit(EXIT_FAILURE);
    }
}

TCatToken parse_elem(void) {
    if (token_atual.categoria == sSTRING || token_atual.categoria == sCTEINT || token_atual.categoria == sCTECHAR) {
        
        // 1. Mapeamento Semântico: Converte o literal no seu tipo real
        TCatToken tipo_retorno;
        if (token_atual.categoria == sCTEINT) tipo_retorno = sINT;
        else if (token_atual.categoria == sCTECHAR) tipo_retorno = sCHR;
        else tipo_retorno = sSTRING; 

        if (token_atual.categoria == sSTRING) match(sSTRING);
        else if (token_atual.categoria == sCTEINT) match(sCTEINT);
        else match(sCTECHAR);

        return tipo_retorno;
    } 
    else if (token_atual.categoria == sIDENTIF) {
        // 2. Lembrar de usar o ponteiro (*) para poder verificar NULL
        TSymbol* atual = ts_lookup(token_atual.lexema);
        
        if (atual != NULL) {
            // 3. O Pulo do Gato: O tipo real vem da memória do compilador!
            TCatToken tipo_retorno = atual->tipo; 
            match(sIDENTIF);
            
            if (token_atual.categoria == sABRECOL) {
                match(sABRECOL);
                
                // 4. Verificação de Tipos: O índice TEM de ser inteiro
                if (token_atual.categoria == sCTEINT) {
                    match(sCTEINT);
                } else {
                    TSymbol* indice = ts_lookup(token_atual.lexema);
                    if (indice != NULL) {
                        // Verifica se a variável usada como índice é do tipo int
                        if (indice->tipo != sINT) {
                            printf("ERRO SEMANTICO [Linha %d]: O indice do vetor deve ser inteiro.\n", token_atual.linha);
                            exit(EXIT_FAILURE);
                        }
                        match(sIDENTIF);
                    } else {
                        printf("ERRO SEMANTICO [Linha %d]: Indice '%s' nao declarado.\n", token_atual.linha, token_atual.lexema);
                        exit(EXIT_FAILURE);
                    }
                }
                match(sFECHACOL);
                
                return tipo_retorno; // Retorna o tipo do vetor (atual->tipo)
                
            } else if (token_atual.categoria == sABREPAR) {
                if(token_atual.categoria == sABREPAR){
                    parse_call(atual); // Passe a variável para dentro!
                }
                return tipo_retorno; // Retorna o tipo da função (atual->tipo)
            }
            
            return tipo_retorno; // Retorna o tipo da variável normal
            
        } else {
            printf("ERRO SEMANTICO [Linha %d]: Variavel '%s' nao declarada.\n", token_atual.linha, token_atual.lexema);
            exit(EXIT_FAILURE);
        }
    }
    else {
        printf("ERRO SINTATICO [Linha %d]: Elemento invalido.\n", token_atual.linha);
        exit(EXIT_FAILURE);
    }
}