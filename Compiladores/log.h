#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include "lex.h"

// Inicializa os arquivos de log com base nas flags ativadas via CLI
void log_init(const char *filename_base, int flag_tokens, int flag_symtab, int flag_trace);

// Registra um token no arquivo .tk (formato: linha  <CATEGORIA>  "<lexema>")
void log_write_token(TToken token);

// Registra uma mensagem de rastreamento no arquivo .trc
void log_write_trace(const char *mensagem, int linha);

// Salva a tabela de símbolos consolidada no arquivo .ts e fecha todos os logs abertos
void log_close(void);

#endif