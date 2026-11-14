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
    const char *slash = strrchr(filename_base, '/');
    const char *bslash = strrchr(filename_base, '\\');
    const char *last_sep = (slash > bslash) ? slash : bslash;
    const char *dot = strrchr(filename_base, '.');

    if (dot != NULL && (last_sep == NULL || dot > last_sep)) {
        size_t len = (size_t)(dot - filename_base);
        if (len >= sizeof(base_name)) len = sizeof(base_name) - 1;
        strncpy(base_name, filename_base, len);
        base_name[len] = '\0';
    } else {
        strncpy(base_name, filename_base, sizeof(base_name) - 1);
        base_name[sizeof(base_name) - 1] = '\0';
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
    if (active_symtab) {
        char filename[1024];
        snprintf(filename, sizeof(filename), "%s.ts", base_name);
        FILE *file_ts = fopen(filename, "w");
        if (file_ts) {
            symtab_dump_to_file(file_ts);
            fclose(file_ts);
        } else {
            fprintf(stderr, "Erro ao criar arquivo da tabela de simbolos: %s\n", filename);
        }
        active_symtab = 0;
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