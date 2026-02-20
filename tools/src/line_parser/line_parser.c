#include "line_parser.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>

/* Vérifie si une valeur est purement numérique ET sans zéro en tête
   (ex: "0000000020" doit rester une string) */
static int is_numeric(const char *s)
{
    if (!s || !*s) return 0;
    const char *p = s;
    if (*p == '-') p++;
    if (!*p) return 0;
    /* zéro en tête + plusieurs chiffres = string (ex: logid, policyid) */
    if (*p == '0' && *(p+1) != '\0') return 0;
    while (*p) {
        if (!isdigit((unsigned char)*p)) return 0;
        p++;
    }
    return 1;
}

/* ─── Parse toutes les paires key=value d'une ligne FortiGate ────────────── */
void line_parse(const char *line, ParsedLine *out)
{
    out->count = 0;
    const char *p = line;

    /* ── extraire le préfixe syslog si présent ──
       Format : "2026-02-16T06:00:00.240602+00:00 hostname key=val ..."
       On détecte le préfixe si le premier mot contient un 'T' (timestamp ISO) */
    const char *word1_start = p;
    while (*p && *p != ' ') p++;
    size_t word1_len = (size_t)(p - word1_start);

    int has_T = 0;
    for (size_t i = 0; i < word1_len; i++)
        if (word1_start[i] == 'T') { has_T = 1; break; }

    if (has_T && word1_len > 0 && word1_len < MAX_VAL_LEN) {
        /* stocker syslog_time */
        Field *ft = &out->fields[out->count++];
        snprintf(ft->key, sizeof(ft->key), "syslog_time");
        memcpy(ft->val, word1_start, word1_len);
        ft->val[word1_len] = '\0';
        ft->is_numeric = 0;

        while (*p == ' ') p++;

        /* deuxième mot = hostname syslog (si pas une clé) */
        const char *host_start = p;
        while (*p && *p != ' ') p++;
        size_t host_len = (size_t)(p - host_start);

        int is_key = 0;
        for (size_t i = 0; i < host_len; i++)
            if (host_start[i] == '=') { is_key = 1; break; }

        if (!is_key && host_len > 0 && host_len < MAX_VAL_LEN) {
            Field *fh = &out->fields[out->count++];
            snprintf(fh->key, sizeof(fh->key), "syslog_host");
            memcpy(fh->val, host_start, host_len);
            fh->val[host_len] = '\0';
            fh->is_numeric = 0;
        } else {
            p = host_start;
        }

        while (*p == ' ') p++;
    } else {
        p = line;
    }

    /* ── parser toutes les paires key=value ── */
    while (*p && out->count < MAX_FIELDS) {

        /* lire la clé */
        const char *key_start = p;
        while (*p && *p != '=' && *p != ' ' && *p != '\n') p++;
        if (*p != '=') {
            while (*p && *p != ' ') p++;
            while (*p == ' ') p++;
            continue;
        }
        size_t key_len = (size_t)(p - key_start);
        if (key_len == 0 || key_len >= MAX_KEY_LEN) { p++; continue; }

        Field *f = &out->fields[out->count];
        memcpy(f->key, key_start, key_len);
        f->key[key_len] = '\0';
        p++; /* sauter '=' */

        /* lire la valeur */
        int quoted = (*p == '"');
        if (quoted) {
            p++;
            size_t vi = 0;
            while (*p && *p != '"' && vi < MAX_VAL_LEN - 1)
                f->val[vi++] = *p++;
            f->val[vi] = '\0';
            if (*p == '"') p++;
            /* valeur entre guillemets = toujours string */
            f->is_numeric = 0;
        } else {
            size_t vi = 0;
            while (*p && *p != ' ' && *p != '\n' && vi < MAX_VAL_LEN - 1)
                f->val[vi++] = *p++;
            f->val[vi] = '\0';
            f->is_numeric = is_numeric(f->val);
        }

        out->count++;
        while (*p == ' ') p++;
    }
}

/* ─── Convertit un ParsedLine en JSON ───────────────────────────────────── */
int line_to_json(const ParsedLine *pl, LogHelper *h, char *dst, size_t dst_size)
{
    size_t pos = 0;
    char esc[MAX_VAL_LEN * 2];

    if (pos < dst_size) dst[pos++] = '{';

    for (int i = 0; i < pl->count; i++) {
        const Field *f = &pl->fields[i];

        if (i > 0 && pos < dst_size) dst[pos++] = ',';

        int n = snprintf(dst + pos, dst_size - pos, "\"%s\":", f->key);
        if (n < 0) break;
        pos += (size_t)n;

        if (f->is_numeric) {
            n = snprintf(dst + pos, dst_size - pos, "%s", f->val);
        } else {
            h->escape_json(esc, f->val, sizeof(esc));
            n = snprintf(dst + pos, dst_size - pos, "\"%s\"", esc);
        }
        if (n < 0) break;
        pos += (size_t)n;

        if (pos >= dst_size - 4) break;
    }

    if (pos < dst_size - 2) {
        dst[pos++] = '}';
        dst[pos++] = '\n';
        dst[pos]   = '\0';
    }

    return (int)pos;
}