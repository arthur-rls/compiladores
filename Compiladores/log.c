#include "log.h"
#include "symtab.h"
#include "lex.h"
#include <stdlib.h>
#include <string.h>

static FILE *file_tk = NULL;
static FILE *file_trc = NULL;
static char base_name[512] = "";
static int active_symtab = 0;

void log_init(const char *filename_base, int flag_tokens, int flag_symtab, int flag_trace) {
    // Remove a extensão do arquivo fonte (ex: "prog.slac" vira "prog")
    char *dot = strrchr(filename_base, '.');
    if (dot != NULL) {
        size_t len = dot - filename_base;
        strncpy(base_name, filename_base, len);
        base_name[len] = '\0';
    } else {
        strcpy(base_name, filename_base);
    }

    active_symtab = flag_symtab;

    char filename[1024];

    if (flag_tokens) {
        snprintf(filename, sizeof(filename), "%s.tk", base_name);
        file_tk = fopen(filename, "w");
        if (!file_tk) {
            fprintf(stderr, "Erro ao criar arquivo de log de tokens: %s\n", filename);
        }
    }

    if (flag_trace) {
        snprintf(filename, sizeof(filename), "%s.trc", base_name);
        file_trc = fopen(filename, "w");
        if (!file_trc) {
            fprintf(stderr, "Erro ao criar arquivo de rastreamento: %s\n", filename);
        }
    }
}

void log_write_token(TToken token) {
    if (file_tk != NULL) {
        // Formato exigido: <L>  <CAT>  "<LEX>"
        fprintf(file_tk, "%d\t%s\t\"%s\"\n", 
                token.linha, 
                lex_cat_to_string(token.categoria), 
                token.lexema);
    }
}

void log_write_trace(const char *mensagem, int linha) {
    if (file_trc != NULL) {
        fprintf(file_trc, "[TRACE Linha %d] %s\n", linha, mensagem);
    }
}

void log_close(void) {
    // Se a flag --symtab foi ativada, gera o arquivo .ts[cite: 1]
    if (active_symtab) {
        char filename[1024];
        snprintf(filename, sizeof(filename), "%s.ts", base_name);
        FILE *file_ts = fopen(filename, "w");
        if (file_ts) {
            // Função externa que percorre a tabela e formata a saída exigida
            symtab_dump_to_file(file_ts);
            fclose(file_ts);
        } else {
            fprintf(stderr, "Erro ao criar arquivo da tabela de simbolos: %s\n", filename);
        }
    }

    if (file_tk != NULL) {
        fclose(file_tk);
        file_tk = NULL;
    }

    if (file_trc != NULL) {
        fclose(file_trc);
        file_trc = NULL;
    }
}