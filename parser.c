#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lex.h"
#include "symtab.h"
#include "diag.h"
#include "log.h"

static TToken token_atual;

static void next_token(void) {
    token_atual = lex_next();
    log_write_token(token_atual);
}

static void match(TCatToken esperado) {
    if (token_atual.categoria == esperado) {
        next_token();
    } else {
        diag_error(token_atual.linha, lex_cat_to_string(esperado), token_atual.lexema);
    }
}

static void erro_semantico(const char *msg) {
    diag_error_msg(token_atual.linha, "semantico", msg);
}

static void parse_gvars(void);
static void parse_subs(void);
static void parse_princ(void);
static void parse_decls(void);
static void parse_type(TCatToken *tipo_out, int *tam_vetor_out);
static void parse_param(TSymbol *sub_sym);
static int  parse_bco(int is_sub_root);
static void parse_cmd(void);
static void parse_echo(void);
static void parse_get(void);
static void parse_case(void);
static void parse_chse(void);
static void parse_for(void);
static void parse_while(void);
static void parse_repeat(void);
static void parse_return(void);
static void parse_call(void);
static void parse_atr(void);
static void parse_elogc(void);
static void parse_erlac(void);
static void parse_earit(void);
static void parse_earip(void);
static void parse_fact(void);
static void parse_vetr(TSymbol *sym_vetor);
static void parse_mlst(void);
static void parse_mtch(void);
static void parse_mvlrs(void);
static void parse_othr(void);
static void parse_proc_normal(void);

// Regra: <prg> ::= [<gvars>] {<subs>} <princ>
void parser_parse(void) {
    next_token();
    diag_info("Entrando na analise do Programa Principal <prg>", token_atual.linha);

    if (token_atual.categoria == sGLOBVARS) {
        parse_gvars();
    }

    int encontrou_main = 0;
    while (token_atual.categoria == sFUNC || token_atual.categoria == sPROC) {
        if (token_atual.categoria == sFUNC) {
            parse_subs();
        } else {
            match(sPROC);
            if (strcmp(token_atual.lexema, "main") == 0) {
                parse_princ();
                encontrou_main = 1;
                break;
            } else {
                parse_proc_normal();
            }
        }
    }

    if (!encontrou_main) {
        diag_error(token_atual.linha, "proc main()", token_atual.lexema);
    }

    match(sEOF);
    diag_info("Analise concluida com sucesso.", token_atual.linha);
}

// Regra: <gvars> ::= "sGLOBVARS" <decls> {<decls>}
static void parse_gvars(void) {
    diag_info("Entrando em <gvars>", token_atual.linha);
    match(sGLOBVARS);
    parse_decls();
    while (token_atual.categoria == sIDENTIF) {
        parse_decls();
    }
    diag_info("Saindo de <gvars>", token_atual.linha);
}

// Regra: <func> ::= "sFUNC" <id> "(" [<param>] ")" ":" <type> [<lvars>] <bco>
static void parse_subs(void) {
    diag_info("Entrando em <func>", token_atual.linha);
    match(sFUNC);

    char nome_func[256];
    strcpy(nome_func, token_atual.lexema);
    int linha_decl = token_atual.linha;
    match(sIDENTIF);

    TSymbol *func_sym = ts_insert(nome_func, CLASS_FUNC, TOKEN_ERRO, 0, 0);
    if (func_sym == NULL) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Identificador '%s' ja declarado neste escopo.", nome_func);
        diag_error_msg(linha_decl, "semantico", msg);
    }

    symtab_enter_subroutine("fn", nome_func);

    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        parse_param(func_sym);
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            parse_param(func_sym);
        }
    }
    match(sFECHAPAR);
    match(sDOISPONTOS);

    TCatToken tipo_retorno;
    int tam_ret = 0;
    parse_type(&tipo_retorno, &tam_ret);
    func_sym->tipo = tipo_retorno;

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls();
        while (token_atual.categoria == sIDENTIF) {
            parse_decls();
        }
    }

    parse_bco(1);
    symtab_exit_subroutine();
    diag_info("Saindo de <func>", token_atual.linha);
}

// Regra: <proc> ::= "sPROC" <id> "(" [<param>] ")" [<lvars>] <bco>
static void parse_proc_normal(void) {
    diag_info("Entrando em <proc>", token_atual.linha);
    char nome_proc[256];
    strcpy(nome_proc, token_atual.lexema);
    int linha_decl = token_atual.linha;
    match(sIDENTIF);

    TSymbol *proc_sym = ts_insert(nome_proc, CLASS_PROC, TOKEN_ERRO, 0, 0);
    if (proc_sym == NULL) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Identificador '%s' ja declarado neste escopo.", nome_proc);
        diag_error_msg(linha_decl, "semantico", msg);
    }

    symtab_enter_subroutine("proc", nome_proc);

    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        parse_param(proc_sym);
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            parse_param(proc_sym);
        }
    }
    match(sFECHAPAR);

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls();
        while (token_atual.categoria == sIDENTIF) {
            parse_decls();
        }
    }

    parse_bco(1);
    symtab_exit_subroutine();
    diag_info("Saindo de <proc>", token_atual.linha);
}

// Tratamento do procedimento principal (main)
static void parse_princ(void) {
    diag_info("Entrando no bloco principal <princ>", token_atual.linha);
    int linha_decl = token_atual.linha;
    match(sIDENTIF); // main

    TSymbol *main_sym = ts_insert("main", CLASS_PROC, TOKEN_ERRO, 0, 0);
    if (main_sym == NULL) {
        diag_error_msg(linha_decl, "semantico", "Procedimento 'main' duplicado.");
    }

    symtab_enter_subroutine("proc", "main");

    match(sABREPAR);
    match(sFECHAPAR);

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls();
        while (token_atual.categoria == sIDENTIF) {
            parse_decls();
        }
    }

    parse_bco(1);
    symtab_exit_subroutine();
    diag_info("Saindo do bloco principal <princ>", token_atual.linha);
}

// Regra: <param> ::= ["sREF"] <id> ":" <type> {"," ["sREF"] <id> ":" <type>}
static void parse_param(TSymbol *sub_sym) {
    diag_info("Entrando em <param>", token_atual.linha);
    int is_ref = 0;
    if (token_atual.categoria == sREF) {
        is_ref = 1;
        match(sREF);
    }

    char nome_param[256];
    strcpy(nome_param, token_atual.lexema);
    int linha_decl = token_atual.linha;
    match(sIDENTIF);

    match(sDOISPONTOS);

    TCatToken tipo_parametro;
    int tam_vetor = 0;
    parse_type(&tipo_parametro, &tam_vetor);

    if (tam_vetor > 0) {
        is_ref = 1; // Vetores são sempre passados por referência em SLAC²
    }

    if (ts_insert(nome_param, CLASS_PARAM, tipo_parametro, tam_vetor, is_ref) == NULL) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Parametro '%s' duplicado.", nome_param);
        diag_error_msg(linha_decl, "semantico", msg);
    }

    if (sub_sym != NULL && sub_sym->extra < MAX_PARAMS) {
        sub_sym->params[sub_sym->extra] = tipo_parametro;
        sub_sym->extra++;
    }

    diag_info("Saindo de <param>", token_atual.linha);
}

// Regra: <bco> ::= "sSTART" {<cmd> ";"} "sEND"
// Retorna 1 se o 'end' foi consumido normalmente; 0 se já havia sido consumido por laço sem ';'
static int parse_bco(int is_sub_root) {
    diag_info("Entrando em <bco>", token_atual.linha);
    match(sSTART);

    if (!is_sub_root) {
        symtab_enter_block();
    }

    while (token_atual.categoria != sEND && token_atual.categoria != sEOF) {
        parse_cmd();
        if (token_atual.categoria == sPONTOVIRG) {
            match(sPONTOVIRG);
        } else if (token_atual.categoria == sEND) {
            // Caso um laço interno sem 'end;' tenha consumido o 'end' da sub-rotina
            break;
        } else {
            diag_error(token_atual.linha, "sPONTOVIRG", token_atual.lexema);
        }
    }

    if (token_atual.categoria == sEND) {
        match(sEND);
    } else if (!is_sub_root) {
        diag_error(token_atual.linha, "sEND", token_atual.lexema);
    }

    if (!is_sub_root) {
        symtab_exit_block();
    }

    diag_info("Saindo de <bco>", token_atual.linha);
    return 1;
}

// Regra: <cmd> ::= <echo> | <get> | <case> | <chse> | <for> | <whle> | <rept> | <call> | <ret> | <atr> | <bco>
static void parse_cmd(void) {
    diag_info("Entrando em <cmd>", token_atual.linha);
    if (token_atual.categoria == sECHO) {
        parse_echo();
    }
    else if (token_atual.categoria == sGET) {
        parse_get();
    }
    else if (token_atual.categoria == sCASE) {
        parse_case();
    }
    else if (token_atual.categoria == sCHOOSE) {
        parse_chse();
    }
    else if (token_atual.categoria == sFOR) {
        parse_for();
    }
    else if (token_atual.categoria == sWHILE) {
        parse_while();
    }
    else if (token_atual.categoria == sREPEAT) {
        parse_repeat();
    }
    else if (token_atual.categoria == sSTART) {
        parse_bco(0);
    }
    else if (token_atual.categoria == sIDENTIF) {
        char nome_id[256];
        strcpy(nome_id, token_atual.lexema);
        int linha_uso = token_atual.linha;
        match(sIDENTIF);

        TSymbol *sym = ts_lookup(nome_id);
        if (sym == NULL) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", nome_id);
            diag_error_msg(linha_uso, "semantico", msg);
        }

        if (token_atual.categoria == sABREPAR) {
            if (sym->classe != CLASS_PROC && sym->classe != CLASS_FUNC) {
                char msg[320];
                snprintf(msg, sizeof(msg), "'%s' nao e uma sub-rotina.", nome_id);
                diag_error_msg(linha_uso, "semantico", msg);
            }
            parse_call();
        }
        else if (token_atual.categoria == sATRIB) {
            if (sym->classe == CLASS_VET) {
                char msg[320];
                snprintf(msg, sizeof(msg), "Vetor '%s' exige indice na atribuicao.", nome_id);
                diag_error_msg(linha_uso, "semantico", msg);
            }
            if (sym->classe == CLASS_PROC || sym->classe == CLASS_FUNC) {
                char msg[320];
                snprintf(msg, sizeof(msg), "Nao e possivel atribuir valor a sub-rotina '%s'.", nome_id);
                diag_error_msg(linha_uso, "semantico", msg);
            }
            parse_atr();
        }
        else if (token_atual.categoria == sABRECOL) {
            parse_vetr(sym);
            parse_atr();
        }
        else {
            diag_error(token_atual.linha, "sATRIB, sABRECOL ou sABREPAR", token_atual.lexema);
        }
    }
    else if (token_atual.categoria == sRETURN) {
        parse_return();
    }
    else {
        diag_error(token_atual.linha, "comando valido", token_atual.lexema);
    }
    diag_info("Saindo de <cmd>", token_atual.linha);
}

// Regra: <vetr> ::= <id> "[" ("sCTEINT" | <id>) "]"
static void parse_vetr(TSymbol *sym_vetor) {
    diag_info("Entrando em <vetr>", token_atual.linha);

    if (sym_vetor != NULL && sym_vetor->classe != CLASS_VET && !(sym_vetor->classe == CLASS_PARAM && sym_vetor->extra > 0)) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Identificador '%s' nao e um vetor.", sym_vetor->nome);
        erro_semantico(msg);
    }

    match(sABRECOL);
    if (token_atual.categoria == sCTEINT) {
        match(sCTEINT);
    } else if (token_atual.categoria == sIDENTIF) {
        char nome_idx[256];
        strcpy(nome_idx, token_atual.lexema);
        int linha_idx = token_atual.linha;
        match(sIDENTIF);

        TSymbol *sym_idx = ts_lookup(nome_idx);
        if (sym_idx == NULL) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Variavel de indice '%s' nao declarada.", nome_idx);
            diag_error_msg(linha_idx, "semantico", msg);
        }
    } else {
        diag_error(token_atual.linha, "sCTEINT ou sIDENTIF", token_atual.lexema);
    }
    match(sFECHACOL);
    diag_info("Saindo de <vetr>", token_atual.linha);
}

// Regra: <echo> ::= "sECHO" "(" <elem> {"," <elem>} ")"
static void parse_echo(void) {
    diag_info("Entrando em <echo>", token_atual.linha);
    match(sECHO);
    match(sABREPAR);
    parse_expr();
    while (token_atual.categoria == sVIRGULA) {
        match(sVIRGULA);
        parse_expr();
    }
    match(sFECHAPAR);
    diag_info("Saindo de <echo>", token_atual.linha);
}

// Regra: <get> ::= "sGET" "(" (<id> | <vetr>) ")"
static void parse_get(void) {
    diag_info("Entrando em <get>", token_atual.linha);
    match(sGET);
    match(sABREPAR);

    char nome_var[256];
    strcpy(nome_var, token_atual.lexema);
    int linha_uso = token_atual.linha;
    match(sIDENTIF);

    TSymbol *sym = ts_lookup(nome_var);
    if (sym == NULL) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Variavel '%s' nao declarada em get().", nome_var);
        diag_error_msg(linha_uso, "semantico", msg);
    }

    if (token_atual.categoria == sABRECOL) {
        parse_vetr(sym);
    } else if (sym->classe == CLASS_VET) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Vetor '%s' exige indice em get().", nome_var);
        diag_error_msg(linha_uso, "semantico", msg);
    }

    match(sFECHAPAR);
    diag_info("Saindo de <get>", token_atual.linha);
}

// Regra: <case> ::= "sCASE" "(" <expr> ")" {<cmd> [";"]} ["sOTHERWISE" {<cmd> [";"]}] "sEND"
static void parse_case(void) {
    diag_info("Entrando em <case>", token_atual.linha);
    match(sCASE);
    match(sABREPAR);
    parse_expr();
    match(sFECHAPAR);

    while (token_atual.categoria != sOTHERWISE &&
           token_atual.categoria != sEND &&
           token_atual.categoria != sEOF) {
        parse_cmd();
        if (token_atual.categoria == sPONTOVIRG) {
            match(sPONTOVIRG);
        }
    }

    if (token_atual.categoria == sOTHERWISE) {
        match(sOTHERWISE);
        while (token_atual.categoria != sEND && token_atual.categoria != sEOF) {
            parse_cmd();
            if (token_atual.categoria == sPONTOVIRG) {
                match(sPONTOVIRG);
            }
        }
    }

    match(sEND);
    diag_info("Saindo de <case>", token_atual.linha);
}

// Regra: <type> ::= ("sINT" | "sLOGIC" | "sCHR") ["[" "sCTEINT" "]"]
static void parse_type(TCatToken *tipo_out, int *tam_vetor_out) {
    diag_info("Entrando em <type>", token_atual.linha);
    *tam_vetor_out = 0;

    if (token_atual.categoria == sINT || token_atual.categoria == sLOGIC || token_atual.categoria == sCHR) {
        *tipo_out = token_atual.categoria;
        match(token_atual.categoria);
    } else {
        diag_error(token_atual.linha, "sINT, sLOGIC ou sCHR", token_atual.lexema);
    }

    if (token_atual.categoria == sABRECOL) {
        match(sABRECOL);
        if (token_atual.categoria == sCTEINT) {
            *tam_vetor_out = atoi(token_atual.lexema);
            if (*tam_vetor_out <= 0) {
                erro_semantico("Tamanho do vetor deve ser maior que zero.");
            }
        }
        match(sCTEINT);
        match(sFECHACOL);
    }
    diag_info("Saindo de <type>", token_atual.linha);
}

// Regra: <decls> ::= <id> {"," <id>} "sKIND" <type> ";"
static void parse_decls(void) {
    diag_info("Entrando em <decls>", token_atual.linha);
    char vars_temporarias[128][256];
    int linhas_vars[128];
    int total_vars = 0;

    if (total_vars < 128) {
        strcpy(vars_temporarias[total_vars], token_atual.lexema);
        linhas_vars[total_vars] = token_atual.linha;
        total_vars++;
    }
    match(sIDENTIF);

    while (token_atual.categoria == sVIRGULA) {
        match(sVIRGULA);
        if (total_vars < 128) {
            strcpy(vars_temporarias[total_vars], token_atual.lexema);
            linhas_vars[total_vars] = token_atual.linha;
            total_vars++;
        }
        match(sIDENTIF);
    }

    match(sKIND); // is

    TCatToken tipo_da_linha;
    int tam_vetor = 0;
    parse_type(&tipo_da_linha, &tam_vetor);

    TSymClass classe_simbolo = (tam_vetor > 0) ? CLASS_VET : CLASS_VAR;

    for (int i = 0; i < total_vars; i++) {
        if (ts_insert(vars_temporarias[i], classe_simbolo, tipo_da_linha, tam_vetor, 0) == NULL) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Identificador '%s' ja declarado no escopo '%s'.",
                     vars_temporarias[i], symtab_current_scope());
            diag_error_msg(linhas_vars[i], "semantico", msg);
        }
    }

    match(sPONTOVIRG);
    diag_info("Saindo de <decls>", token_atual.linha);
}

// Regra: <chse> ::= "sCHOOSE" "(" <expr> ")" <mlst> "sEND"
static void parse_chse(void) {
    diag_info("Entrando em <chse>", token_atual.linha);
    match(sCHOOSE);
    match(sABREPAR);
    parse_expr();
    match(sFECHAPAR);
    parse_mlst();
    match(sEND);
    diag_info("Saindo de <chse>", token_atual.linha);
}

// Regra: <mlst> ::= <mtch> {<mtch>} [<othr>]
static void parse_mlst(void) {
    diag_info("Entrando em <mlst>", token_atual.linha);
    parse_mtch();
    while (token_atual.categoria == sMATCH) {
        parse_mtch();
    }
    if (token_atual.categoria == sOTHERS) {
        parse_othr();
    }
    diag_info("Saindo de <mlst>", token_atual.linha);
}

// Regra: <mtch> ::= "sMATCH" <mvlrs> "sIMPLIC" <cmd> ";"
static void parse_mtch(void) {
    diag_info("Entrando em <mtch>", token_atual.linha);
    match(sMATCH);
    parse_mvlrs();
    match(sIMPLIC);
    parse_cmd();
    match(sPONTOVIRG);
    diag_info("Saindo de <mtch>", token_atual.linha);
}

// Regra: <mvlrs> ::= ["sSUBRAT"] "sCTEINT" {"," ["sSUBRAT"] "sCTEINT"}
static void parse_mvlrs(void) {
    diag_info("Entrando em <mvlrs>", token_atual.linha);
    if (token_atual.categoria == sSUBRAT) {
        match(sSUBRAT);
    }
    match(sCTEINT);
    while (token_atual.categoria == sVIRGULA) {
        match(sVIRGULA);
        if (token_atual.categoria == sSUBRAT) {
            match(sSUBRAT);
        }
        match(sCTEINT);
    }
    diag_info("Saindo de <mvlrs>", token_atual.linha);
}

// Regra: <othr> ::= "sOTHERS" "sIMPLIC" <cmd> ";"
static void parse_othr(void) {
    diag_info("Entrando em <othr>", token_atual.linha);
    match(sOTHERS);
    match(sIMPLIC);
    parse_cmd();
    match(sPONTOVIRG);
    diag_info("Saindo de <othr>", token_atual.linha);
}

// Corpo de laço (for / while): aceita <bco>, <cmd> único (com ou sem ';') ou bloco {<cmd> ";"} "sEND"
static void parse_loop_body(void) {
    if (token_atual.categoria == sSTART) {
        parse_bco(0);
    } else {
        parse_cmd();
        if (token_atual.categoria == sPONTOVIRG) {
            match(sPONTOVIRG);
            while (token_atual.categoria != sEND && token_atual.categoria != sEOF) {
                parse_cmd();
                if (token_atual.categoria == sPONTOVIRG) {
                    match(sPONTOVIRG);
                } else {
                    break;
                }
            }
            if (token_atual.categoria == sEND) {
                match(sEND);
            }
        }
    }
}

// Regra: <for> ::= "sFOR" <id> "sFROM" (<id> | ["-"] "sCTEINT") "sTO" (<id> | ["-"] "sCTEINT") ["sBY" ["-"] "sCTEINT"] "sDO" <corpo>
static void parse_for(void) {
    diag_info("Entrando em <for>", token_atual.linha);
    match(sFOR);

    char var_ctrl[256];
    strcpy(var_ctrl, token_atual.lexema);
    int linha_ctrl = token_atual.linha;
    match(sIDENTIF);

    if (ts_lookup(var_ctrl) == NULL) {
        char msg[320];
        snprintf(msg, sizeof(msg), "Variavel de controle '%s' nao declarada no comando for.", var_ctrl);
        diag_error_msg(linha_ctrl, "semantico", msg);
    }

    match(sFROM);
    if (token_atual.categoria == sIDENTIF) {
        char id_ini[256];
        strcpy(id_ini, token_atual.lexema);
        int l = token_atual.linha;
        match(sIDENTIF);
        if (ts_lookup(id_ini) == NULL) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", id_ini);
            diag_error_msg(l, "semantico", msg);
        }
    } else {
        if (token_atual.categoria == sSUBRAT) match(sSUBRAT);
        match(sCTEINT);
    }

    match(sTO);
    if (token_atual.categoria == sIDENTIF) {
        char id_fim[256];
        strcpy(id_fim, token_atual.lexema);
        int l = token_atual.linha;
        match(sIDENTIF);
        if (ts_lookup(id_fim) == NULL) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", id_fim);
            diag_error_msg(l, "semantico", msg);
        }
    } else {
        if (token_atual.categoria == sSUBRAT) match(sSUBRAT);
        match(sCTEINT);
    }

    if (token_atual.categoria == sBY) {
        match(sBY);
        if (token_atual.categoria == sSUBRAT) match(sSUBRAT);
        match(sCTEINT);
    }

    match(sDO);
    parse_loop_body();
    diag_info("Saindo de <for>", token_atual.linha);
}

// Regra: <whle> ::= "sWHILE" "(" <expr> ")" "sDO" <corpo>
static void parse_while(void) {
    diag_info("Entrando em <whle>", token_atual.linha);
    match(sWHILE);
    match(sABREPAR);
    parse_expr();
    match(sFECHAPAR);
    match(sDO);
    parse_loop_body();
    diag_info("Saindo de <whle>", token_atual.linha);
}

// Regra: <rept> ::= "sREPEAT" {<cmd> ";"} "sUNTIL" "(" <expr> ")"
static void parse_repeat(void) {
    diag_info("Entrando em <rept>", token_atual.linha);
    match(sREPEAT);
    while (token_atual.categoria != sUNTIL && token_atual.categoria != sEOF) {
        parse_cmd();
        match(sPONTOVIRG);
    }
    match(sUNTIL);
    match(sABREPAR);
    parse_expr();
    match(sFECHAPAR);
    diag_info("Saindo de <rept>", token_atual.linha);
}

// Regra: <ret> ::= "sRETURN" <elem>
static void parse_return(void) {
    diag_info("Entrando em <ret>", token_atual.linha);
    match(sRETURN);
    parse_expr();
    diag_info("Saindo de <ret>", token_atual.linha);
}

// Regra: <expr> ::= <elogc> {"sOR" <elogc>}
void parse_expr(void) {
    diag_info("Entrando em <expr>", token_atual.linha);
    parse_elogc();
    while (token_atual.categoria == sOR) {
        match(sOR);
        parse_elogc();
    }
    diag_info("Saindo de <expr>", token_atual.linha);
}

// Regra: <elogc> ::= <erlac> {"sAND" <erlac>}
static void parse_elogc(void) {
    diag_info("Entrando em <elogc>", token_atual.linha);
    parse_erlac();
    while (token_atual.categoria == sAND) {
        match(sAND);
        parse_erlac();
    }
    diag_info("Saindo de <elogc>", token_atual.linha);
}

// Regra: <erlac> ::= <earit> {<oprel> <earit>}
static void parse_erlac(void) {
    diag_info("Entrando em <erlac>", token_atual.linha);
    parse_earit();
    while (token_atual.categoria == sMAIOR || token_atual.categoria == sMAIORIGUAL ||
           token_atual.categoria == sIGUAL || token_atual.categoria == sMENOR ||
           token_atual.categoria == sMENORIGUAL || token_atual.categoria == sDIFERENTE) {
        match(token_atual.categoria);
        parse_earit();
    }
    diag_info("Saindo de <erlac>", token_atual.linha);
}

// Regra: <earit> ::= <earip> {<opari> <earip>}
static void parse_earit(void) {
    diag_info("Entrando em <earit>", token_atual.linha);
    parse_earip();
    while (token_atual.categoria == sSOMA || token_atual.categoria == sSUBRAT) {
        match(token_atual.categoria);
        parse_earip();
    }
    diag_info("Saindo de <earit>", token_atual.linha);
}

// Regra: <earip> ::= <fact> {<oparp> <fact>}
static void parse_earip(void) {
    diag_info("Entrando em <earip>", token_atual.linha);
    parse_fact();
    while (token_atual.categoria == sMULT || token_atual.categoria == sDIV) {
        match(token_atual.categoria);
        parse_fact();
    }
    diag_info("Saindo de <earip>", token_atual.linha);
}

// Regra: <fact> ::= <elem> | "sNEG" <fact> | "sSUBRAT" <fact> | "(" <expr> ")"
static void parse_fact(void) {
    diag_info("Entrando em <fact>", token_atual.linha);
    if (token_atual.categoria == sNEG) {
        match(sNEG);
        parse_fact();
    } else if (token_atual.categoria == sSUBRAT) {
        match(sSUBRAT);
        parse_fact();
    } else if (token_atual.categoria == sABREPAR) {
        match(sABREPAR);
        parse_expr();
        match(sFECHAPAR);
    } else {
        parse_elem();
    }
    diag_info("Saindo de <fact>", token_atual.linha);
}

// Regra: <call> ::= <id> "(" [<expr> {"," <expr>}] ")"
static void parse_call(void) {
    diag_info("Entrando em <call>", token_atual.linha);
    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        parse_expr();
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            parse_expr();
        }
    }
    match(sFECHAPAR);
    diag_info("Saindo de <call>", token_atual.linha);
}

// Regra: <atr> ::= (<id> | <vetr>) "sATRIB" <elem>
static void parse_atr(void) {
    diag_info("Entrando em <atr>", token_atual.linha);
    match(sATRIB);
    parse_expr();
    diag_info("Saindo de <atr>", token_atual.linha);
}

// Regra: <elem> ::= <litl> | <id> | <vetr> | <call> | <expr>
void parse_elem(void) {
    diag_info("Entrando em <elem>", token_atual.linha);
    if (token_atual.categoria == sSTRING || token_atual.categoria == sCTEINT || token_atual.categoria == sCTECHAR) {
        match(token_atual.categoria);
    }
    else if (token_atual.categoria == sNEG || token_atual.categoria == sSUBRAT || token_atual.categoria == sABREPAR) {
        parse_fact();
    }
    else if (token_atual.categoria == sIDENTIF) {
        char nome_id[256];
        strcpy(nome_id, token_atual.lexema);
        int linha_uso = token_atual.linha;
        match(sIDENTIF);

        TSymbol *sym = ts_lookup(nome_id);
        if (sym == NULL) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", nome_id);
            diag_error_msg(linha_uso, "semantico", msg);
        }

        if (token_atual.categoria == sABRECOL) {
            parse_vetr(sym);
        } else if (token_atual.categoria == sABREPAR) {
            if (sym->classe != CLASS_FUNC) {
                char msg[320];
                snprintf(msg, sizeof(msg), "'%s' nao e uma funcao valida em expressao.", nome_id);
                diag_error_msg(linha_uso, "semantico", msg);
            }
            parse_call();
        } else if (sym->classe == CLASS_VET) {
            char msg[320];
            snprintf(msg, sizeof(msg), "Vetor '%s' usado sem indice na expressao.", nome_id);
            diag_error_msg(linha_uso, "semantico", msg);
        }
    }
    else {
        diag_error(token_atual.linha, "literal, identificador ou expressao", token_atual.lexema);
    }
    diag_info("Saindo de <elem>", token_atual.linha);
}