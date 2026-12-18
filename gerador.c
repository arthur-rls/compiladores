#include "gerador.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char mepa_filename[1024] = "";
static int contador_rotulos = 0;

static char **linhas_mepa = NULL;
static size_t num_linhas = 0;
static size_t cap_linhas = 0;

static void limpar_buffer_mepa(void) {
    for (size_t i = 0; i < num_linhas; i++) {
        free(linhas_mepa[i]);
    }
    free(linhas_mepa);
    linhas_mepa = NULL;
    num_linhas = 0;
    cap_linhas = 0;
}

static void adicionar_linha_mepa(const char *texto) {
    if (num_linhas >= cap_linhas) {
        size_t nova_cap = (cap_linhas == 0) ? 64 : cap_linhas * 2;
        char **novo_buf = (char **)realloc(linhas_mepa, nova_cap * sizeof(char *));
        if (novo_buf == NULL) return;
        linhas_mepa = novo_buf;
        cap_linhas = nova_cap;
    }

    size_t len = strlen(texto);
    char *copia = (char *)malloc(len + 1);
    if (copia == NULL) return;
    memcpy(copia, texto, len + 1);

    linhas_mepa[num_linhas++] = copia;
}

int gerador_init(const char *filename_base) {
    limpar_buffer_mepa();

    char base_name[512] = "";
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

    snprintf(mepa_filename, sizeof(mepa_filename), "%s.mepa", base_name);
    contador_rotulos = 0;
    return 1;
}

void novo_rotulo(char *destino, int tamanho) {
    contador_rotulos++;
    snprintf(destino, (size_t)tamanho, "L%d", contador_rotulos);
}

void gera_instr_mepa(const char *rotulo, const char *mnemonico, const char *parametro1, const char *parametro2) {
    char linha[512];
    int pos = 0;

    if (rotulo != NULL && rotulo[0] != '\0') {
        pos += snprintf(linha + pos, sizeof(linha) - (size_t)pos, "%s: ", rotulo);
    } else {
        pos += snprintf(linha + pos, sizeof(linha) - (size_t)pos, "    ");
    }

    pos += snprintf(linha + pos, sizeof(linha) - (size_t)pos, "%s", mnemonico);

    if (parametro1 != NULL && parametro1[0] != '\0') {
        pos += snprintf(linha + pos, sizeof(linha) - (size_t)pos, " %s", parametro1);
        if (parametro2 != NULL && parametro2[0] != '\0') {
            pos += snprintf(linha + pos, sizeof(linha) - (size_t)pos, ",%s", parametro2);
        }
    }

    snprintf(linha + pos, sizeof(linha) - (size_t)pos, "\n");
    adicionar_linha_mepa(linha);
}

void gera_instr_mepa_int(const char *rotulo, const char *mnemonico, int num_params, int p1, int p2) {
    char buf1[32] = "";
    char buf2[32] = "";

    if (num_params >= 1) {
        snprintf(buf1, sizeof(buf1), "%d", p1);
    }
    if (num_params >= 2) {
        snprintf(buf2, sizeof(buf2), "%d", p2);
    }

    gera_instr_mepa(rotulo, mnemonico, (num_params >= 1) ? buf1 : NULL, (num_params >= 2) ? buf2 : NULL);
}

void gerador_close(int houve_erro) {
    if (!houve_erro && mepa_filename[0] != '\0') {
        FILE *file_mepa = fopen(mepa_filename, "w");
        if (file_mepa != NULL) {
            for (size_t i = 0; i < num_linhas; i++) {
                fputs(linhas_mepa[i], file_mepa);
            }
            fclose(file_mepa);
        } else {
            fprintf(stderr, "Erro ao gravar arquivo MEPA: %s\n", mepa_filename);
        }
    }

    limpar_buffer_mepa();
}