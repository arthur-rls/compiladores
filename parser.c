#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lex.h"
#include "symtab.h"
#include "diag.h"
#include "log.h"
#include "gerador.h"

typedef struct {
    TCatToken tipo;       // sINT, sLOGIC, sCHR, sSTRING
    int is_zero_or_one;   // 1 se for constante literal 0 ou 1 (aceita atribuição para logic)
    int is_string_var;    // 1 se for variável/parâmetro vetor chr[N]
    int vet_size;         // tamanho N se for vetor chr[N]
} TExprInfo;

static TToken token_atual;
static TSymbol *subrotina_atual = NULL; // NULL quando dentro de main
static int encontrou_return_na_func = 0;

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

static void erro_semantico(int linha, const char *msg) {
    diag_error_msg(linha, "semantico", msg);
}

static const char* nome_tipo(TCatToken t) {
    switch (t) {
        case sINT:    return "int";
        case sLOGIC:  return "logic";
        case sCHR:    return "chr";
        case sSTRING: return "string";
        default:      return "indefinido";
    }
}

static int tipos_compativeis(TCatToken esperado, TExprInfo expr) {
    if (esperado == expr.tipo) return 1;
    if (esperado == sLOGIC && expr.tipo == sINT && expr.is_zero_or_one) return 1;
    return 0;
}

// Calcula comprimento lógico de literal string (ex: "\"Hello\\n\"" -> 6)
static int calcular_tamanho_string_literal(const char *lexema) {
    int len = (int)strlen(lexema);
    int count = 0;
    for (int i = 1; i < len - 1; i++) {
        if (lexema[i] == '\\' && i + 1 < len - 1) {
            i++;
        }
        count++;
    }
    return count;
}

// Converte literal caractere (ex: "'A'" ou "'\\n'") para código ASCII
static int extrair_ascii_char(const char *lexema) {
    if (lexema[1] == '\\') {
        switch (lexema[2]) {
            case 'n':  return '\n';
            case 't':  return '\t';
            case 'r':  return '\r';
            case '\\': return '\\';
            case '\'': return '\'';
            default:   return (unsigned char)lexema[2];
        }
    }
    return (unsigned char)lexema[1];
}

// Emissão de carga/armazenamento MEPA para variáveis e parâmetros
static void emitir_load_escalar(TSymbol *sym) {
    if (sym->is_ref) {
        gera_instr_mepa_int(NULL, "CRVI", 2, sym->nivel_lexico, sym->offset);
    } else {
        gera_instr_mepa_int(NULL, "CRVL", 2, sym->nivel_lexico, sym->offset);
    }
}

static void emitir_store_escalar(TSymbol *sym) {
    if (sym->is_ref) {
        gera_instr_mepa_int(NULL, "ARMI", 2, sym->nivel_lexico, sym->offset);
    } else {
        gera_instr_mepa_int(NULL, "ARMZ", 2, sym->nivel_lexico, sym->offset);
    }
}

static void emitir_base_vetor(TSymbol *sym) {
    if (sym->classe == CLASS_PARAM) {
        // Parâmetro vetor já contém o endereço base na pilha
        gera_instr_mepa_int(NULL, "CRVL", 2, sym->nivel_lexico, sym->offset);
    } else {
        gera_instr_mepa_int(NULL, "CREN", 2, sym->nivel_lexico, sym->offset);
    }
}

static void emitir_endereco_ref(TSymbol *sym) {
    if (sym->classe == CLASS_PARAM && sym->is_ref) {
        // Repassando parâmetro por referência ou vetor
        gera_instr_mepa_int(NULL, "CRVL", 2, sym->nivel_lexico, sym->offset);
    } else {
        gera_instr_mepa_int(NULL, "CREN", 2, sym->nivel_lexico, sym->offset);
    }
}

// Declarações antecipadas do ASDR
static void parse_gvars(void);
static void parse_subs(void);
static void parse_princ(void);
static int  parse_decls(void);
static void parse_type(TCatToken *tipo_out, int *tam_vetor_out);
static void parse_param(TSymbol *sub_sym);
static void parse_bco(int is_sub_root);
static void parse_cmd(void);
static void parse_echo(void);
static void parse_get(void);
static void parse_case(void);
static void parse_chse(void);
static void parse_for(void);
static void parse_while(void);
static void parse_repeat(void);
static void parse_return(void);
static void parse_call(TSymbol *sub_sym, int linha_chamada);
static void parse_atr(TSymbol *sym, int is_vet_elem, int linha_atr);
static TExprInfo parse_expr(void);
static TExprInfo parse_elogc(void);
static TExprInfo parse_erlac(void);
static TExprInfo parse_earit(void);
static TExprInfo parse_earip(void);
static TExprInfo parse_fact(void);
static TExprInfo parse_elem(void);
static void parse_vetr_index(TSymbol *sym_vetor, int linha_uso);
static void parse_mlst(int temp_off, int temp_lvl, const char *rotulo_fim);
static void parse_mtch(int temp_off, int temp_lvl, const char *rotulo_fim);
static void parse_mvlrs(int temp_off, int temp_lvl);
static void parse_othr(void);
static void parse_proc_normal(void);

// Regra: <prg> ::= [<gvars>] {<subs>} <princ>
void parser_parse(void) {
    next_token();
    diag_info("Entrando na analise do Programa Principal <prg>", token_atual.linha);

    gera_instr_mepa(NULL, "INPP", NULL, NULL);

    if (token_atual.categoria == sGLOBVARS) {
        parse_gvars();
    }

    int total_globais = symtab_get_global_words();
    if (total_globais > 0) {
        gera_instr_mepa_int(NULL, "AMEM", 1, total_globais, 0);
    }

    char rotulo_main[32] = "";
    int desviou_para_main = 0;
    int encontrou_main = 0;

    while (token_atual.categoria == sFUNC || token_atual.categoria == sPROC) {
        if (token_atual.categoria == sFUNC) {
            if (!desviou_para_main) {
                novo_rotulo(rotulo_main, sizeof(rotulo_main));
                gera_instr_mepa(NULL, "DSVS", rotulo_main, NULL);
                desviou_para_main = 1;
            }
            parse_subs();
        } else {
            match(sPROC);
            if (strcmp(token_atual.lexema, "main") == 0) {
                if (desviou_para_main) {
                    gera_instr_mepa(rotulo_main, "NADA", NULL, NULL);
                }
                parse_princ();
                encontrou_main = 1;
                break;
            } else {
                if (!desviou_para_main) {
                    novo_rotulo(rotulo_main, sizeof(rotulo_main));
                    gera_instr_mepa(NULL, "DSVS", rotulo_main, NULL);
                    desviou_para_main = 1;
                }
                parse_proc_normal();
            }
        }
    }

    if (!encontrou_main) {
        diag_error(token_atual.linha, "proc main()", token_atual.lexema);
    }

    match(sEOF);

    if (total_globais > 0) {
        gera_instr_mepa_int(NULL, "DMEM", 1, total_globais, 0);
    }
    gera_instr_mepa(NULL, "PARA", NULL, NULL);
    gera_instr_mepa(NULL, "FIM", NULL, NULL);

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
        char msg[1024];
        snprintf(msg, sizeof(msg), "Identificador '%s' ja declarado neste escopo.", nome_func);
        erro_semantico(linha_decl, msg);
    }

    novo_rotulo(func_sym->sub_label, sizeof(func_sym->sub_label));
    symtab_enter_subroutine("fn", nome_func, 0);
    subrotina_atual = func_sym;
    encontrou_return_na_func = 0;

    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        parse_param(func_sym);
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            parse_param(func_sym);
        }
    }
    match(sFECHAPAR);
    symtab_finalize_params(func_sym);

    match(sDOISPONTOS);

    TCatToken tipo_retorno;
    int tam_ret = 0;
    parse_type(&tipo_retorno, &tam_ret);
    if (tam_ret > 0) {
        erro_semantico(linha_decl, "Funcoes em SLAC2 nao podem retornar vetores.");
    }
    func_sym->tipo = tipo_retorno;

    gera_instr_mepa(func_sym->sub_label, "NADA", NULL, NULL);
    gera_instr_mepa_int(NULL, "ENPR", 1, 1, 0);

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls();
        while (token_atual.categoria == sIDENTIF) {
            parse_decls();
        }
    }

    int total_locais = symtab_get_local_words();
    if (total_locais > 0) {
        gera_instr_mepa_int(NULL, "AMEM", 1, total_locais, 0);
    }

    parse_bco(1);

    if (!encontrou_return_na_func) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Funcao '%s' nao possui comando 'return'.", nome_func);
        erro_semantico(linha_decl, msg);
    }

    // Retorno de segurança caso o fluxo alcance o end sem passar por return
    if (total_locais > 0) {
        gera_instr_mepa_int(NULL, "DMEM", 1, total_locais, 0);
    }
    gera_instr_mepa_int(NULL, "RTPR", 1, func_sym->extra, 0);

    subrotina_atual = NULL;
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
        char msg[1024];
        snprintf(msg, sizeof(msg), "Identificador '%s' ja declarado neste escopo.", nome_proc);
        erro_semantico(linha_decl, msg);
    }

    novo_rotulo(proc_sym->sub_label, sizeof(proc_sym->sub_label));
    symtab_enter_subroutine("proc", nome_proc, 0);
    subrotina_atual = proc_sym;

    match(sABREPAR);
    if (token_atual.categoria != sFECHAPAR) {
        parse_param(proc_sym);
        while (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
            parse_param(proc_sym);
        }
    }
    match(sFECHAPAR);
    symtab_finalize_params(proc_sym);

    gera_instr_mepa(proc_sym->sub_label, "NADA", NULL, NULL);
    gera_instr_mepa_int(NULL, "ENPR", 1, 1, 0);

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls();
        while (token_atual.categoria == sIDENTIF) {
            parse_decls();
        }
    }

    int total_locais = symtab_get_local_words();
    if (total_locais > 0) {
        gera_instr_mepa_int(NULL, "AMEM", 1, total_locais, 0);
    }

    parse_bco(1);

    if (total_locais > 0) {
        gera_instr_mepa_int(NULL, "DMEM", 1, total_locais, 0);
    }
    gera_instr_mepa_int(NULL, "RTPR", 1, proc_sym->extra, 0);

    subrotina_atual = NULL;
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
        erro_semantico(linha_decl, "Procedimento 'main' duplicado.");
    }

    symtab_enter_subroutine("proc", "main", 1);
    subrotina_atual = NULL;

    match(sABREPAR);
    match(sFECHAPAR);

    if (token_atual.categoria == sLOCVARS) {
        match(sLOCVARS);
        parse_decls();
        while (token_atual.categoria == sIDENTIF) {
            parse_decls();
        }
    }

    int total_locais_main = symtab_get_local_words();
    if (total_locais_main > 0) {
        gera_instr_mepa_int(NULL, "AMEM", 1, total_locais_main, 0);
    }

    parse_bco(1);

    if (total_locais_main > 0) {
        gera_instr_mepa_int(NULL, "DMEM", 1, total_locais_main, 0);
    }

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
        is_ref = 1; // Vetores são sempre passados por referência
    }

    if (ts_insert(nome_param, CLASS_PARAM, tipo_parametro, tam_vetor, is_ref) == NULL) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Parametro '%s' duplicado.", nome_param);
        erro_semantico(linha_decl, msg);
    }

    if (sub_sym != NULL) {
        if (sub_sym->extra >= MAX_PARAMS) {
            erro_semantico(linha_decl, "Numero maximo de parametros excedido.");
        }
        int idx = sub_sym->extra;
        sub_sym->params[idx] = tipo_parametro;
        sub_sym->params_ref[idx] = is_ref;
        sub_sym->params_vet_size[idx] = tam_vetor;
        sub_sym->extra++;
    }

    diag_info("Saindo de <param>", token_atual.linha);
}

// Regra: <bco> ::= "sSTART" {<cmd> ";"} "sEND"
static void parse_bco(int is_sub_root) {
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
            char msg[1024];
            snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", nome_id);
            erro_semantico(linha_uso, msg);
        }

        if (token_atual.categoria == sABREPAR) {
            if (sym->classe != CLASS_PROC && sym->classe != CLASS_FUNC) {
                char msg[1024];
                snprintf(msg, sizeof(msg), "'%s' nao e uma sub-rotina.", nome_id);
                erro_semantico(linha_uso, msg);
            }
            parse_call(sym, linha_uso);
            // Se chamou função como comando isolado, descarta o valor de retorno empilhado
            if (sym->classe == CLASS_FUNC) {
                gera_instr_mepa_int(NULL, "DMEM", 1, 1, 0);
            }
        }
        else if (token_atual.categoria == sATRIB) {
            if (sym->classe == CLASS_PROC || sym->classe == CLASS_FUNC) {
                char msg[1024];
                snprintf(msg, sizeof(msg), "Nao e possivel atribuir valor a sub-rotina '%s'.", nome_id);
                erro_semantico(linha_uso, msg);
            }
            parse_atr(sym, 0, linha_uso);
        }
        else if (token_atual.categoria == sABRECOL) {
            emitir_base_vetor(sym);
            parse_vetr_index(sym, linha_uso);
            parse_atr(sym, 1, linha_uso);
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

// Consome "[" ("sCTEINT" | <id>) "]" e emite cálculo de deslocamento INDX 1 na MEPA
static void parse_vetr_index(TSymbol *sym_vetor, int linha_uso) {
    diag_info("Entrando em <vetr>", token_atual.linha);

    int eh_vetor = (sym_vetor->classe == CLASS_VET) ||
                   (sym_vetor->classe == CLASS_PARAM && sym_vetor->extra > 0);
    if (!eh_vetor) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Identificador '%s' nao e um vetor.", sym_vetor->nome);
        erro_semantico(linha_uso, msg);
    }

    match(sABRECOL);
    if (token_atual.categoria == sCTEINT) {
        int idx = atoi(token_atual.lexema);
        if (idx < 1 || (sym_vetor->extra > 0 && idx > sym_vetor->extra)) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Indice %d fora dos limites do vetor '%s' (1..%d).",
                     idx, sym_vetor->nome, sym_vetor->extra);
            erro_semantico(token_atual.linha, msg);
        }
        gera_instr_mepa_int(NULL, "CRCT", 1, idx, 0);
        match(sCTEINT);
    } else if (token_atual.categoria == sIDENTIF) {
        char nome_idx[256];
        strcpy(nome_idx, token_atual.lexema);
        int linha_idx = token_atual.linha;
        match(sIDENTIF);

        TSymbol *sym_idx = ts_lookup(nome_idx);
        if (sym_idx == NULL) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Variavel de indice '%s' nao declarada.", nome_idx);
            erro_semantico(linha_idx, msg);
        }
        if (sym_idx->classe == CLASS_VET || sym_idx->classe == CLASS_FUNC ||
            sym_idx->classe == CLASS_PROC || sym_idx->tipo != sINT) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Indice de vetor '%s' deve ser uma variavel inteira.", nome_idx);
            erro_semantico(linha_idx, msg);
        }
        emitir_load_escalar(sym_idx);
    } else {
        diag_error(token_atual.linha, "sCTEINT ou sIDENTIF", token_atual.lexema);
    }
    match(sFECHACOL);

    gera_instr_mepa_int(NULL, "INDX", 1, 1, 0);
    diag_info("Saindo de <vetr>", token_atual.linha);
}

// Regra: <echo> ::= "sECHO" "(" <elem> {"," <elem>} ")"
static void parse_echo(void) {
    diag_info("Entrando em <echo>", token_atual.linha);
    match(sECHO);
    match(sABREPAR);

    while (1) {
        int linha_arg = token_atual.linha;
        TExprInfo info = parse_expr();

        if (info.is_string_var) {
            // Vetor chr[N] já teve seu endereço base empilhado por parse_elem
            int palavras = info.vet_size + 1;
            gera_instr_mepa_int(NULL, "CRVM", 1, palavras, 0);
            gera_instr_mepa_int(NULL, "IMPS", 1, palavras, 0);
        } else if (info.tipo == sSTRING) {
            // CRST já foi emitido em parse_elem
            int palavras = info.vet_size + 1;
            gera_instr_mepa_int(NULL, "IMPS", 1, palavras, 0);
        } else if (info.tipo == sCHR) {
            gera_instr_mepa(NULL, "IMPC", NULL, NULL);
        } else if (info.tipo == sINT || info.tipo == sLOGIC) {
            gera_instr_mepa(NULL, "IMPR", NULL, NULL);
        } else {
            erro_semantico(linha_arg, "Tipo invalido em comando echo().");
        }

        if (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
        } else {
            break;
        }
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
        char msg[1024];
        snprintf(msg, sizeof(msg), "Variavel '%s' nao declarada em get().", nome_var);
        erro_semantico(linha_uso, msg);
    }
    if (sym->classe == CLASS_FUNC || sym->classe == CLASS_PROC) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "'%s' nao e uma variavel valida em get().", nome_var);
        erro_semantico(linha_uso, msg);
    }

    if (token_atual.categoria == sABRECOL) {
        emitir_base_vetor(sym);
        parse_vetr_index(sym, linha_uso);
        gera_instr_mepa(NULL, "LEIT", NULL, NULL);
        gera_instr_mepa_int(NULL, "ARVM", 1, 1, 0);
    } else {
        if (sym->classe == CLASS_VET || (sym->classe == CLASS_PARAM && sym->extra > 0)) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Vetor '%s' exige indice em get().", nome_var);
            erro_semantico(linha_uso, msg);
        }
        gera_instr_mepa(NULL, "LEIT", NULL, NULL);
        emitir_store_escalar(sym);
    }

    match(sFECHAPAR);
    diag_info("Saindo de <get>", token_atual.linha);
}

// Regra: <case> ::= "sCASE" "(" <expr> ")" {<cmd> [";"]} ["sOTHERWISE" {<cmd> [";"]}] "sEND"
static void parse_case(void) {
    diag_info("Entrando em <case>", token_atual.linha);
    match(sCASE);
    match(sABREPAR);

    int linha_cond = token_atual.linha;
    TExprInfo cond = parse_expr();
    if (cond.tipo != sLOGIC) {
        erro_semantico(linha_cond, "Expressao condicional de 'case' deve ser do tipo logic.");
    }
    match(sFECHAPAR);

    char rot_else[32], rot_fim[32];
    novo_rotulo(rot_else, sizeof(rot_else));
    novo_rotulo(rot_fim, sizeof(rot_fim));

    gera_instr_mepa(NULL, "DSVF", rot_else, NULL);

    while (token_atual.categoria != sOTHERWISE &&
           token_atual.categoria != sEND &&
           token_atual.categoria != sEOF) {
        parse_cmd();
        if (token_atual.categoria == sPONTOVIRG) {
            match(sPONTOVIRG);
        }
    }

    if (token_atual.categoria == sOTHERWISE) {
        gera_instr_mepa(NULL, "DSVS", rot_fim, NULL);
        gera_instr_mepa(rot_else, "NADA", NULL, NULL);
        match(sOTHERWISE);

        while (token_atual.categoria != sEND && token_atual.categoria != sEOF) {
            parse_cmd();
            if (token_atual.categoria == sPONTOVIRG) {
                match(sPONTOVIRG);
            }
        }
        gera_instr_mepa(rot_fim, "NADA", NULL, NULL);
    } else {
        gera_instr_mepa(rot_else, "NADA", NULL, NULL);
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
                erro_semantico(token_atual.linha, "Tamanho do vetor deve ser maior que zero.");
            }
        }
        match(sCTEINT);
        match(sFECHACOL);
    }
    diag_info("Saindo de <type>", token_atual.linha);
}

// Regra: <decls> ::= <id> {"," <id>} "sKIND" <type> ";"
static int parse_decls(void) {
    diag_info("Entrando em <decls>", token_atual.linha);
    char vars_temporarias[128][256];
    int linhas_vars[128];
    int total_vars = 0;

    strcpy(vars_temporarias[total_vars], token_atual.lexema);
    linhas_vars[total_vars] = token_atual.linha;
    total_vars++;
    match(sIDENTIF);

    while (token_atual.categoria == sVIRGULA) {
        match(sVIRGULA);
        if (total_vars >= 128) {
            erro_semantico(token_atual.linha, "Mais de 128 identificadores em uma unica declaracao.");
        }
        strcpy(vars_temporarias[total_vars], token_atual.lexema);
        linhas_vars[total_vars] = token_atual.linha;
        total_vars++;
        match(sIDENTIF);
    }

    match(sKIND); // is

    TCatToken tipo_da_linha;
    int tam_vetor = 0;
    parse_type(&tipo_da_linha, &tam_vetor);

    TSymClass classe_simbolo = (tam_vetor > 0) ? CLASS_VET : CLASS_VAR;

    for (int i = 0; i < total_vars; i++) {
        if (ts_insert(vars_temporarias[i], classe_simbolo, tipo_da_linha, tam_vetor, 0) == NULL) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Identificador '%s' ja declarado no escopo '%s'.",
                     vars_temporarias[i], symtab_current_scope());
            erro_semantico(linhas_vars[i], msg);
        }
    }

    match(sPONTOVIRG);
    diag_info("Saindo de <decls>", token_atual.linha);
    return total_vars;
}

// Regra: <chse> ::= "sCHOOSE" "(" <expr> ")" <mlst> "sEND"
static void parse_chse(void) {
    diag_info("Entrando em <chse>", token_atual.linha);
    match(sCHOOSE);
    match(sABREPAR);

    int linha_expr = token_atual.linha;
    int temp_lvl = symtab_get_current_lex_level();
    int temp_off = symtab_alloc_temp();

    gera_instr_mepa_int(NULL, "AMEM", 1, 1, 0);
    TExprInfo expr = parse_expr();
    if (expr.tipo != sINT && expr.tipo != sCHR) {
        erro_semantico(linha_expr, "Expressao de 'choose' deve ser do tipo int ou chr.");
    }
    gera_instr_mepa_int(NULL, "ARMZ", 2, temp_lvl, temp_off);

    match(sFECHAPAR);

    char rotulo_fim[32];
    novo_rotulo(rotulo_fim, sizeof(rotulo_fim));

    parse_mlst(temp_off, temp_lvl, rotulo_fim);

    match(sEND);

    gera_instr_mepa(rotulo_fim, "NADA", NULL, NULL);
    gera_instr_mepa_int(NULL, "DMEM", 1, 1, 0);
    symtab_free_temp();

    diag_info("Saindo de <chse>", token_atual.linha);
}

// Regra: <mlst> ::= <mtch> {<mtch>} [<othr>]
static void parse_mlst(int temp_off, int temp_lvl, const char *rotulo_fim) {
    diag_info("Entrando em <mlst>", token_atual.linha);
    parse_mtch(temp_off, temp_lvl, rotulo_fim);
    while (token_atual.categoria == sMATCH) {
        parse_mtch(temp_off, temp_lvl, rotulo_fim);
    }
    if (token_atual.categoria == sOTHERS) {
        parse_othr();
    }
    diag_info("Saindo de <mlst>", token_atual.linha);
}

// Regra: <mtch> ::= "sMATCH" <mvlrs> "sIMPLIC" <cmd> ";"
static void parse_mtch(int temp_off, int temp_lvl, const char *rotulo_fim) {
    diag_info("Entrando em <mtch>", token_atual.linha);
    match(sMATCH);
    parse_mvlrs(temp_off, temp_lvl);

    char rot_prox[32];
    novo_rotulo(rot_prox, sizeof(rot_prox));
    gera_instr_mepa(NULL, "DSVF", rot_prox, NULL);

    match(sIMPLIC);
    parse_cmd();
    match(sPONTOVIRG);

    gera_instr_mepa(NULL, "DSVS", rotulo_fim, NULL);
    gera_instr_mepa(rot_prox, "NADA", NULL, NULL);
    diag_info("Saindo de <mtch>", token_atual.linha);
}

// Regra: <mvlrs> ::= ["sSUBRAT"] "sCTEINT" {"," ["sSUBRAT"] "sCTEINT"}
static void parse_mvlrs(int temp_off, int temp_lvl) {
    diag_info("Entrando em <mvlrs>", token_atual.linha);
    int count = 0;

    while (1) {
        int sinal = 1;
        if (token_atual.categoria == sSUBRAT) {
            sinal = -1;
            match(sSUBRAT);
        }
        int val = sinal * atoi(token_atual.lexema);
        match(sCTEINT);

        gera_instr_mepa_int(NULL, "CRVL", 2, temp_lvl, temp_off);
        gera_instr_mepa_int(NULL, "CRCT", 1, val, 0);
        gera_instr_mepa(NULL, "CMIG", NULL, NULL);

        if (count > 0) {
            gera_instr_mepa(NULL, "DISJ", NULL, NULL);
        }
        count++;

        if (token_atual.categoria == sVIRGULA) {
            match(sVIRGULA);
        } else {
            break;
        }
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

// Corpo de laço (for / while)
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

    TSymbol *sym_ctrl = ts_lookup(var_ctrl);
    if (sym_ctrl == NULL) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Variavel de controle '%s' nao declarada no comando for.", var_ctrl);
        erro_semantico(linha_ctrl, msg);
    }
    if (sym_ctrl->classe == CLASS_VET || sym_ctrl->classe == CLASS_FUNC ||
        sym_ctrl->classe == CLASS_PROC || sym_ctrl->tipo != sINT) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Variavel de controle '%s' do comando for deve ser int.", var_ctrl);
        erro_semantico(linha_ctrl, msg);
    }

    match(sFROM);
    if (token_atual.categoria == sIDENTIF) {
        char id_ini[256];
        strcpy(id_ini, token_atual.lexema);
        int l = token_atual.linha;
        match(sIDENTIF);
        TSymbol *sym_ini = ts_lookup(id_ini);
        if (sym_ini == NULL || sym_ini->tipo != sINT) {
            erro_semantico(l, "Limite inicial do comando 'for' deve ser inteiro declarado.");
        }
        emitir_load_escalar(sym_ini);
    } else {
        int sinal = 1;
        if (token_atual.categoria == sSUBRAT) {
            sinal = -1;
            match(sSUBRAT);
        }
        int val_ini = sinal * atoi(token_atual.lexema);
        match(sCTEINT);
        gera_instr_mepa_int(NULL, "CRCT", 1, val_ini, 0);
    }
    emitir_store_escalar(sym_ctrl);

    match(sTO);

    char rot_inicio[32], rot_fim[32];
    novo_rotulo(rot_inicio, sizeof(rot_inicio));
    novo_rotulo(rot_fim, sizeof(rot_fim));

    gera_instr_mepa(rot_inicio, "NADA", NULL, NULL);
    emitir_load_escalar(sym_ctrl);

    if (token_atual.categoria == sIDENTIF) {
        char id_fim[256];
        strcpy(id_fim, token_atual.lexema);
        int l = token_atual.linha;
        match(sIDENTIF);
        TSymbol *sym_fim = ts_lookup(id_fim);
        if (sym_fim == NULL || sym_fim->tipo != sINT) {
            erro_semantico(l, "Limite final do comando 'for' deve ser inteiro declarado.");
        }
        emitir_load_escalar(sym_fim);
    } else {
        int sinal = 1;
        if (token_atual.categoria == sSUBRAT) {
            sinal = -1;
            match(sSUBRAT);
        }
        int val_fim = sinal * atoi(token_atual.lexema);
        match(sCTEINT);
        gera_instr_mepa_int(NULL, "CRCT", 1, val_fim, 0);
    }

    int passo = 1;
    if (token_atual.categoria == sBY) {
        match(sBY);
        int sinal = 1;
        if (token_atual.categoria == sSUBRAT) {
            sinal = -1;
            match(sSUBRAT);
        }
        passo = sinal * atoi(token_atual.lexema);
        if (passo == 0) {
            erro_semantico(token_atual.linha, "Passo 'by' do comando 'for' nao pode ser zero.");
        }
        match(sCTEINT);
    }

    if (passo > 0) {
        gera_instr_mepa(NULL, "CMEG", NULL, NULL);
    } else {
        gera_instr_mepa(NULL, "CMAG", NULL, NULL);
    }
    gera_instr_mepa(NULL, "DSVF", rot_fim, NULL);

    match(sDO);
    parse_loop_body();

    // Incremento da variável de controle
    emitir_load_escalar(sym_ctrl);
    gera_instr_mepa_int(NULL, "CRCT", 1, passo, 0);
    gera_instr_mepa(NULL, "SOMA", NULL, NULL);
    emitir_store_escalar(sym_ctrl);

    gera_instr_mepa(NULL, "DSVS", rot_inicio, NULL);
    gera_instr_mepa(rot_fim, "NADA", NULL, NULL);

    diag_info("Saindo de <for>", token_atual.linha);
}

// Regra: <whle> ::= "sWHILE" "(" <expr> ")" "sDO" <corpo>
static void parse_while(void) {
    diag_info("Entrando em <whle>", token_atual.linha);
    match(sWHILE);
    match(sABREPAR);

    char rot_inicio[32], rot_fim[32];
    novo_rotulo(rot_inicio, sizeof(rot_inicio));
    novo_rotulo(rot_fim, sizeof(rot_fim));

    gera_instr_mepa(rot_inicio, "NADA", NULL, NULL);

    int linha_cond = token_atual.linha;
    TExprInfo cond = parse_expr();
    if (cond.tipo != sLOGIC) {
        erro_semantico(linha_cond, "Condicao do laco 'while' deve ser do tipo logic.");
    }

    match(sFECHAPAR);
    gera_instr_mepa(NULL, "DSVF", rot_fim, NULL);

    match(sDO);
    parse_loop_body();

    gera_instr_mepa(NULL, "DSVS", rot_inicio, NULL);
    gera_instr_mepa(rot_fim, "NADA", NULL, NULL);

    diag_info("Saindo de <whle>", token_atual.linha);
}

// Regra: <rept> ::= "sREPEAT" {<cmd> ";"} "sUNTIL" "(" <expr> ")"
static void parse_repeat(void) {
    diag_info("Entrando em <rept>", token_atual.linha);
    match(sREPEAT);

    char rot_inicio[32];
    novo_rotulo(rot_inicio, sizeof(rot_inicio));
    gera_instr_mepa(rot_inicio, "NADA", NULL, NULL);

    while (token_atual.categoria != sUNTIL && token_atual.categoria != sEOF) {
        parse_cmd();
        match(sPONTOVIRG);
    }

    match(sUNTIL);
    match(sABREPAR);

    int linha_cond = token_atual.linha;
    TExprInfo cond = parse_expr();
    if (cond.tipo != sLOGIC) {
        erro_semantico(linha_cond, "Condicao de 'until' deve ser do tipo logic.");
    }

    match(sFECHAPAR);
    gera_instr_mepa(NULL, "DSVF", rot_inicio, NULL);

    diag_info("Saindo de <rept>", token_atual.linha);
}

// Regra: <ret> ::= "sRETURN" [<expr>]
static void parse_return(void) {
    diag_info("Entrando em <ret>", token_atual.linha);
    int linha_ret = token_atual.linha;
    match(sRETURN);

    if (subrotina_atual == NULL) {
        // Retorno dentro de main
        if (token_atual.categoria != sPONTOVIRG && token_atual.categoria != sEND) {
            erro_semantico(linha_ret, "Procedimento 'main' nao pode retornar valor.");
        }
        int loc_main = symtab_get_local_words();
        int glob = symtab_get_global_words();
        if (loc_main > 0) gera_instr_mepa_int(NULL, "DMEM", 1, loc_main, 0);
        if (glob > 0) gera_instr_mepa_int(NULL, "DMEM", 1, glob, 0);
        gera_instr_mepa(NULL, "PARA", NULL, NULL);
        diag_info("Saindo de <ret>", token_atual.linha);
        return;
    }

    if (subrotina_atual->classe == CLASS_PROC) {
        if (token_atual.categoria != sPONTOVIRG && token_atual.categoria != sEND) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Procedimento '%s' nao pode retornar valor.", subrotina_atual->nome);
            erro_semantico(linha_ret, msg);
        }
        int total_locais = symtab_get_local_words();
        if (total_locais > 0) {
            gera_instr_mepa_int(NULL, "DMEM", 1, total_locais, 0);
        }
        gera_instr_mepa_int(NULL, "RTPR", 1, subrotina_atual->extra, 0);
    } else {
        if (token_atual.categoria == sPONTOVIRG || token_atual.categoria == sEND) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Funcao '%s' exige expressao de retorno.", subrotina_atual->nome);
            erro_semantico(linha_ret, msg);
        }
        TExprInfo expr_ret = parse_expr();
        if (!tipos_compativeis(subrotina_atual->tipo, expr_ret)) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Tipo de retorno incompativel na funcao '%s': esperado %s, encontrado %s.",
                     subrotina_atual->nome, nome_tipo(subrotina_atual->tipo), nome_tipo(expr_ret.tipo));
            erro_semantico(linha_ret, msg);
        }

        encontrou_return_na_func = 1;
        int ret_offset = -(subrotina_atual->extra + 5);
        gera_instr_mepa_int(NULL, "ARMZ", 2, 1, ret_offset);

        int total_locais = symtab_get_local_words();
        if (total_locais > 0) {
            gera_instr_mepa_int(NULL, "DMEM", 1, total_locais, 0);
        }
        gera_instr_mepa_int(NULL, "RTPR", 1, subrotina_atual->extra, 0);
    }

    diag_info("Saindo de <ret>", token_atual.linha);
}

// Regra: <expr> ::= <elogc> {"sOR" <elogc>}
static TExprInfo parse_expr(void) {
    diag_info("Entrando em <expr>", token_atual.linha);
    TExprInfo esq = parse_elogc();
    while (token_atual.categoria == sOR) {
        int linha_op = token_atual.linha;
        match(sOR);
        TExprInfo dir = parse_elogc();
        if (esq.tipo != sLOGIC || dir.tipo != sLOGIC) {
            erro_semantico(linha_op, "Operador logico '|' exige operandos do tipo logic.");
        }
        gera_instr_mepa(NULL, "DISJ", NULL, NULL);
        esq.tipo = sLOGIC;
        esq.is_zero_or_one = 0;
        esq.is_string_var = 0;
    }
    diag_info("Saindo de <expr>", token_atual.linha);
    return esq;
}

// Regra: <elogc> ::= <erlac> {"sAND" <erlac>}
static TExprInfo parse_elogc(void) {
    diag_info("Entrando em <elogc>", token_atual.linha);
    TExprInfo esq = parse_erlac();
    while (token_atual.categoria == sAND) {
        int linha_op = token_atual.linha;
        match(sAND);
        TExprInfo dir = parse_erlac();
        if (esq.tipo != sLOGIC || dir.tipo != sLOGIC) {
            erro_semantico(linha_op, "Operador logico '&' exige operandos do tipo logic.");
        }
        gera_instr_mepa(NULL, "CONJ", NULL, NULL);
        esq.tipo = sLOGIC;
        esq.is_zero_or_one = 0;
        esq.is_string_var = 0;
    }
    diag_info("Saindo de <elogc>", token_atual.linha);
    return esq;
}

// Regra: <erlac> ::= <earit> {<oprel> <earit>}
static TExprInfo parse_erlac(void) {
    diag_info("Entrando em <erlac>", token_atual.linha);
    TExprInfo esq = parse_earit();
    while (token_atual.categoria == sMAIOR || token_atual.categoria == sMAIORIGUAL ||
           token_atual.categoria == sIGUAL || token_atual.categoria == sMENOR ||
           token_atual.categoria == sMENORIGUAL || token_atual.categoria == sDIFERENTE) {
        TCatToken op = token_atual.categoria;
        int linha_op = token_atual.linha;
        match(op);
        TExprInfo dir = parse_earit();

        if (esq.tipo != dir.tipo || esq.tipo == sSTRING || esq.is_string_var || dir.is_string_var) {
            erro_semantico(linha_op, "Operador relacional exige operandos escalares do mesmo tipo.");
        }
        if ((op == sMAIOR || op == sMAIORIGUAL || op == sMENOR || op == sMENORIGUAL) && esq.tipo == sLOGIC) {
            erro_semantico(linha_op, "Operadores de ordem (<, <=, >, >=) nao se aplicam ao tipo logic.");
        }

        switch (op) {
            case sMAIOR:      gera_instr_mepa(NULL, "CMMA", NULL, NULL); break;
            case sMAIORIGUAL: gera_instr_mepa(NULL, "CMAG", NULL, NULL); break;
            case sIGUAL:      gera_instr_mepa(NULL, "CMIG", NULL, NULL); break;
            case sMENOR:      gera_instr_mepa(NULL, "CMME", NULL, NULL); break;
            case sMENORIGUAL: gera_instr_mepa(NULL, "CMEG", NULL, NULL); break;
            case sDIFERENTE:  gera_instr_mepa(NULL, "CMDG", NULL, NULL); break;
            default: break;
        }

        esq.tipo = sLOGIC;
        esq.is_zero_or_one = 0;
        esq.is_string_var = 0;
    }
    diag_info("Saindo de <erlac>", token_atual.linha);
    return esq;
}

// Regra: <earit> ::= <earip> {<opari> <earip>}
static TExprInfo parse_earit(void) {
    diag_info("Entrando em <earit>", token_atual.linha);
    TExprInfo esq = parse_earip();
    while (token_atual.categoria == sSOMA || token_atual.categoria == sSUBRAT) {
        TCatToken op = token_atual.categoria;
        int linha_op = token_atual.linha;
        match(op);
        TExprInfo dir = parse_earip();

        if (esq.tipo != sINT || dir.tipo != sINT) {
            erro_semantico(linha_op, "Operadores '+' e '-' exigem operandos do tipo int.");
        }

        gera_instr_mepa(NULL, (op == sSOMA) ? "SOMA" : "SUBT", NULL, NULL);
        esq.tipo = sINT;
        esq.is_zero_or_one = 0;
        esq.is_string_var = 0;
    }
    diag_info("Saindo de <earit>", token_atual.linha);
    return esq;
}

// Regra: <earip> ::= <fact> {<oparp> <fact>}
static TExprInfo parse_earip(void) {
    diag_info("Entrando em <earip>", token_atual.linha);
    TExprInfo esq = parse_fact();
    while (token_atual.categoria == sMULT || token_atual.categoria == sDIV) {
        TCatToken op = token_atual.categoria;
        int linha_op = token_atual.linha;
        match(op);
        TExprInfo dir = parse_fact();

        if (esq.tipo != sINT || dir.tipo != sINT) {
            erro_semantico(linha_op, "Operadores '*' e '//' exigem operandos do tipo int.");
        }

        gera_instr_mepa(NULL, (op == sMULT) ? "MULT" : "DIVI", NULL, NULL);
        esq.tipo = sINT;
        esq.is_zero_or_one = 0;
        esq.is_string_var = 0;
    }
    diag_info("Saindo de <earip>", token_atual.linha);
    return esq;
}

// Regra: <fact> ::= <elem> | "sNEG" <fact> | "sSUBRAT" <fact> | "(" <expr> ")"
static TExprInfo parse_fact(void) {
    diag_info("Entrando em <fact>", token_atual.linha);
    TExprInfo info = {TOKEN_ERRO, 0, 0, 0};

    if (token_atual.categoria == sNEG) {
        int linha_op = token_atual.linha;
        match(sNEG);
        info = parse_fact();
        if (info.tipo != sLOGIC) {
            erro_semantico(linha_op, "Operador '~' exige operando do tipo logic.");
        }
        gera_instr_mepa(NULL, "NEGA", NULL, NULL);
        info.tipo = sLOGIC;
        info.is_zero_or_one = 0;
    } else if (token_atual.categoria == sSUBRAT) {
        int linha_op = token_atual.linha;
        match(sSUBRAT);
        info = parse_fact();
        if (info.tipo != sINT) {
            erro_semantico(linha_op, "Menos unario '-' exige operando do tipo int.");
        }
        gera_instr_mepa(NULL, "INVR", NULL, NULL);
        info.tipo = sINT;
        info.is_zero_or_one = 0;
    } else if (token_atual.categoria == sABREPAR) {
        match(sABREPAR);
        info = parse_expr();
        match(sFECHAPAR);
    } else {
        info = parse_elem();
    }

    diag_info("Saindo de <fact>", token_atual.linha);
    return info;
}

// Regra: <call> ::= <id> "(" [<expr> {"," <expr>}] ")"
static void parse_call(TSymbol *sub_sym, int linha_chamada) {
    diag_info("Entrando em <call>", token_atual.linha);

    if (sub_sym->classe == CLASS_FUNC) {
        // Reserva 1 palavra para o valor de retorno antes de empilhar os argumentos
        gera_instr_mepa_int(NULL, "AMEM", 1, 1, 0);
    }

    match(sABREPAR);
    int arg_idx = 0;

    if (token_atual.categoria != sFECHAPAR) {
        while (1) {
            int linha_arg = token_atual.linha;
            if (arg_idx >= sub_sym->extra) {
                char msg[1024];
                snprintf(msg, sizeof(msg), "Excesso de argumentos na chamada de '%s' (esperado %d).",
                         sub_sym->nome, sub_sym->extra);
                erro_semantico(linha_arg, msg);
            }

            if (sub_sym->params_ref[arg_idx]) {
                // Parâmetro por referência (ref) ou vetor: exige identificador lvalue
                if (token_atual.categoria != sIDENTIF) {
                    char msg[1024];
                    snprintf(msg, sizeof(msg), "Argumento %d de '%s' exige variavel ou vetor (passagem por referencia).",
                             arg_idx + 1, sub_sym->nome);
                    erro_semantico(linha_arg, msg);
                }

                char nome_arg[256];
                strcpy(nome_arg, token_atual.lexema);
                match(sIDENTIF);

                TSymbol *arg_sym = ts_lookup(nome_arg);
                if (arg_sym == NULL) {
                    char msg[1024];
                    snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", nome_arg);
                    erro_semantico(linha_arg, msg);
                }

                int expected_vet_size = sub_sym->params_vet_size[arg_idx];
                int arg_is_vet = (arg_sym->classe == CLASS_VET) ||
                                 (arg_sym->classe == CLASS_PARAM && arg_sym->extra > 0);

                if (expected_vet_size > 0) {
                    if (!arg_is_vet || arg_sym->tipo != sub_sym->params[arg_idx] || arg_sym->extra != expected_vet_size) {
                        char msg[1024];
                        snprintf(msg, sizeof(msg), "Argumento %d de '%s' deve ser vetor %s[%d].",
                                 arg_idx + 1, sub_sym->nome, nome_tipo(sub_sym->params[arg_idx]), expected_vet_size);
                        erro_semantico(linha_arg, msg);
                    }
                    emitir_base_vetor(arg_sym);
                } else {
                    if (arg_is_vet || (arg_sym->classe != CLASS_VAR && arg_sym->classe != CLASS_PARAM) ||
                        arg_sym->tipo != sub_sym->params[arg_idx]) {
                        char msg[1024];
                        snprintf(msg, sizeof(msg), "Argumento %d de '%s' incompativel com parametro ref %s.",
                                 arg_idx + 1, sub_sym->nome, nome_tipo(sub_sym->params[arg_idx]));
                        erro_semantico(linha_arg, msg);
                    }
                    emitir_endereco_ref(arg_sym);
                }
            } else {
                // Parâmetro passado por valor
                TExprInfo arg_info = parse_expr();
                if (!tipos_compativeis(sub_sym->params[arg_idx], arg_info)) {
                    char msg[1024];
                    snprintf(msg, sizeof(msg), "Tipo incompativel no argumento %d de '%s': esperado %s, encontrado %s.",
                             arg_idx + 1, sub_sym->nome, nome_tipo(sub_sym->params[arg_idx]), nome_tipo(arg_info.tipo));
                    erro_semantico(linha_arg, msg);
                }
            }

            arg_idx++;
            if (token_atual.categoria == sVIRGULA) {
                match(sVIRGULA);
            } else {
                break;
            }
        }
    }

    match(sFECHAPAR);

    if (arg_idx != sub_sym->extra) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Numero incorreto de argumentos na chamada de '%s': esperado %d, fornecido %d.",
                 sub_sym->nome, sub_sym->extra, arg_idx);
        erro_semantico(linha_chamada, msg);
    }

    gera_instr_mepa(NULL, "CHPR", sub_sym->sub_label, "1");
    diag_info("Saindo de <call>", token_atual.linha);
}

// Regra: <atr> ::= (<id> | <vetr>) "sATRIB" <elem>
static void parse_atr(TSymbol *sym, int is_vet_elem, int linha_atr) {
    diag_info("Entrando em <atr>", token_atual.linha);
    match(sATRIB);

    int eh_vetor_completo = !is_vet_elem &&
        (sym->classe == CLASS_VET || (sym->classe == CLASS_PARAM && sym->extra > 0));

    if (eh_vetor_completo) {
        // Única atribuição válida a vetor inteiro: vetor chr[N] << "literal"
        if (sym->tipo != sCHR || token_atual.categoria != sSTRING) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Vetor '%s' exige indice na atribuicao.", sym->nome);
            erro_semantico(linha_atr, msg);
        }

        int len_str = calcular_tamanho_string_literal(token_atual.lexema);
        if (len_str > sym->extra) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "String com %d caracteres excede capacidade de '%s' (%d).",
                     len_str, sym->nome, sym->extra);
            erro_semantico(token_atual.linha, msg);
        }

        emitir_base_vetor(sym);
        gera_instr_mepa(NULL, "CRST", token_atual.lexema, NULL);
        gera_instr_mepa_int(NULL, "ARVM", 1, len_str + 1, 0);
        match(sSTRING);
        diag_info("Saindo de <atr>", token_atual.linha);
        return;
    }

    TExprInfo rhs = parse_expr();
    if (!tipos_compativeis(sym->tipo, rhs)) {
        char msg[1024];
        snprintf(msg, sizeof(msg), "Incompatibilidade de tipos na atribuicao para '%s': esperado %s, encontrado %s.",
                 sym->nome, nome_tipo(sym->tipo), nome_tipo(rhs.tipo));
        erro_semantico(linha_atr, msg);
    }

    if (is_vet_elem) {
        // Endereço indexado já está abaixo do valor avaliado na pilha
        gera_instr_mepa_int(NULL, "ARVM", 1, 1, 0);
    } else {
        emitir_store_escalar(sym);
    }

    diag_info("Saindo de <atr>", token_atual.linha);
}

// Regra: <elem> ::= <litl> | <id> | <vetr> | <call> | <expr>
static TExprInfo parse_elem(void) {
    diag_info("Entrando em <elem>", token_atual.linha);
    TExprInfo info = {TOKEN_ERRO, 0, 0, 0};

    if (token_atual.categoria == sCTEINT) {
        int val = atoi(token_atual.lexema);
        gera_instr_mepa_int(NULL, "CRCT", 1, val, 0);
        info.tipo = sINT;
        info.is_zero_or_one = (val == 0 || val == 1) ? 1 : 0;
        match(sCTEINT);
    }
    else if (token_atual.categoria == sCTECHAR) {
        int ascii = extrair_ascii_char(token_atual.lexema);
        gera_instr_mepa_int(NULL, "CRCT", 1, ascii, 0);
        info.tipo = sCHR;
        match(sCTECHAR);
    }
    else if (token_atual.categoria == sSTRING) {
        int len = calcular_tamanho_string_literal(token_atual.lexema);
        gera_instr_mepa(NULL, "CRST", token_atual.lexema, NULL);
        info.tipo = sSTRING;
        info.vet_size = len;
        match(sSTRING);
    }
    else if (token_atual.categoria == sNEG || token_atual.categoria == sSUBRAT || token_atual.categoria == sABREPAR) {
        info = parse_fact();
    }
    else if (token_atual.categoria == sIDENTIF) {
        char nome_id[256];
        strcpy(nome_id, token_atual.lexema);
        int linha_uso = token_atual.linha;
        match(sIDENTIF);

        TSymbol *sym = ts_lookup(nome_id);
        if (sym == NULL) {
            char msg[1024];
            snprintf(msg, sizeof(msg), "Identificador '%s' nao declarado.", nome_id);
            erro_semantico(linha_uso, msg);
        }

        if (token_atual.categoria == sABRECOL) {
            emitir_base_vetor(sym);
            parse_vetr_index(sym, linha_uso);
            gera_instr_mepa_int(NULL, "CRVM", 1, 1, 0);
            info.tipo = sym->tipo;
        } else if (token_atual.categoria == sABREPAR) {
            if (sym->classe != CLASS_FUNC) {
                char msg[1024];
                snprintf(msg, sizeof(msg), "'%s' nao e uma funcao valida em expressao.", nome_id);
                erro_semantico(linha_uso, msg);
            }
            parse_call(sym, linha_uso);
            info.tipo = sym->tipo;
        } else {
            if (sym->classe == CLASS_PROC || sym->classe == CLASS_FUNC) {
                char msg[1024];
                snprintf(msg, sizeof(msg), "Sub-rotina '%s' usada sem parenteses na expressao.", nome_id);
                erro_semantico(linha_uso, msg);
            }
            int eh_vetor = (sym->classe == CLASS_VET) ||
                           (sym->classe == CLASS_PARAM && sym->extra > 0);
            if (eh_vetor) {
                if (sym->tipo != sCHR) {
                    char msg[1024];
                    snprintf(msg, sizeof(msg), "Vetor '%s' usado sem indice na expressao.", nome_id);
                    erro_semantico(linha_uso, msg);
                }
                // Vetor chr[N] pode ser usado como string em echo()
                emitir_base_vetor(sym);
                info.tipo = sSTRING;
                info.is_string_var = 1;
                info.vet_size = sym->extra;
            } else {
                emitir_load_escalar(sym);
                info.tipo = sym->tipo;
            }
        }
    }
    else {
        diag_error(token_atual.linha, "literal, identificador ou expressao", token_atual.lexema);
    }

    diag_info("Saindo de <elem>", token_atual.linha);
    return info;
}