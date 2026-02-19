#ifndef JSON_WRITER_H
#define JSON_WRITER_H

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "log_record.h"

/* ─── Contexte d'écriture (buffer + fichiers de sortie) ─────────────────── */
typedef struct {
    FILE    *bin;        /* fichier .json (NDJSON)              */
    FILE    *idx;        /* fichier .idx  (offset + longueur)   */
    char    *buf;        /* buffer de sortie alloué par l'appelant */
    size_t   buf_size;   /* taille totale du buffer             */
    size_t   pos;        /* position courante dans le buffer    */
    uint64_t offset;     /* offset courant dans le fichier .json */
    uint64_t entries;    /* compteur de lignes écrites          */
} JsonWriter;

/* ─── API ────────────────────────────────────────────────────────────────── */

/* Initialise le writer (ne fait pas malloc, buf doit être pré-alloué) */
void json_writer_init (JsonWriter *w, FILE *bin, FILE *idx,
                       char *buf, size_t buf_size);

/* Formate une entrée JSON et l'écrit (bufferisé) + met à jour l'index */
void json_writer_append(JsonWriter *w, const LogRecordEscaped *r);

/* Vide le buffer vers le fichier */
void json_writer_flush (JsonWriter *w);

/* Formate un LogRecordEscaped en JSON dans dst, retourne la longueur */
int  json_writer_format(const LogRecordEscaped *r, char *dst, size_t dst_size);

#endif /* JSON_WRITER_H */