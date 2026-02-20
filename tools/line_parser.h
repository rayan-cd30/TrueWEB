#ifndef LINE_PARSER_H
#define LINE_PARSER_H

#include <stddef.h>
#include "log_helper.h"

#define MAX_FIELDS   128
#define MAX_KEY_LEN  64
#define MAX_VAL_LEN  512

/* ─── Une paire clé/valeur ───────────────────────────────────────────────── */
typedef struct {
    char key[MAX_KEY_LEN];
    char val[MAX_VAL_LEN];
    int  is_numeric;   /* 1 si la valeur est un nombre pur */
} Field;

/* ─── Résultat du parsing d'une ligne ───────────────────────────────────── */
typedef struct {
    Field  fields[MAX_FIELDS];
    int    count;
} ParsedLine;

/* Parse toutes les paires key=value d'une ligne FortiGate */
void line_parse(const char *line, ParsedLine *out);

/* Convertit un ParsedLine en JSON, retourne la longueur écrite */
int  line_to_json(const ParsedLine *pl, LogHelper *h, char *dst, size_t dst_size);

#endif /* LINE_PARSER_H */