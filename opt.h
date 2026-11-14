#ifndef OPT_H
#define OPT_H


typedef struct {
    char *filename;
    int flag_tokens;
    int flag_symtab;
    int flag_trace;
} TOptions; //struct de flags

void opts_parse(int argc, char *argv[]);
TOptions* opts_get(void);

#endif