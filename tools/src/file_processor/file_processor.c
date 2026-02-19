#include "file_processor.h"
#include "log_record.h"
#include "json_writer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* ─── Taille totale de tous les fichiers sources ────────────────────────── */
uint64_t compute_total_size(int argc, char *argv[])
{
    uint64_t total = 0;
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "r");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        total += (uint64_t)ftell(f);
        fclose(f);
    }
    return total;
}

/* ─── Traitement d'un fichier ────────────────────────────────────────────── */
void process_file(const char *path, ProcessorConfig *cfg, FileResult *result)
{
    result->ok      = 0;
    result->entries = 0;

    /* --- ouvrir le fichier source --- */
    FILE *in = fopen(path, "r");
    if (!in) {
        fprintf(stderr, "Skip (open failed): %s — %s\n", path, strerror(errno));
        return;
    }

    /* --- basename portable --- */
    const char *base = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') base = p + 1;

    /* --- construire les chemins de sortie --- */
    snprintf(result->source, sizeof(result->source), "%s", base);
    snprintf(result->json,   sizeof(result->json),   "%s/%s.json", cfg->outdir, base);
    snprintf(result->idx,    sizeof(result->idx),    "%s/%s.idx",  cfg->outdir, base);

    FILE *bin = fopen(result->json, "wb");
    FILE *idx = fopen(result->idx,  "wb");
    if (!bin || !idx) {
        perror("fopen output");
        if (bin) fclose(bin);
        if (idx) fclose(idx);
        fclose(in);
        return;
    }
    printf("\nFichier: %s -> %s / %s\n", path, result->json, result->idx);

    /* --- allouer les buffers --- */
    char *read_buf = malloc(cfg->block_size);
    char *out_buf  = malloc(cfg->out_buf_size);
    if (!read_buf || !out_buf) {
        perror("malloc (process_file)");
        free(read_buf); free(out_buf);
        fclose(bin); fclose(idx); fclose(in);
        return;
    }

    /* --- initialiser le writer --- */
    JsonWriter writer;
    json_writer_init(&writer, bin, idx, out_buf, cfg->out_buf_size);

    /* --- boucle de lecture par blocs --- */
    size_t   bytes_read;
    uint64_t progress_counter = 0;

    while ((bytes_read = fread(read_buf, 1, cfg->block_size, in)) > 0) {

        size_t pos = 0;

        for (size_t i = 0; i < bytes_read; i++) {

            if (read_buf[i] != '\n' && i != bytes_read - 1)
                continue;

            size_t linelen = i - pos + 1;
            if (linelen > 65536) linelen = 65536;

            char line[65536];
            memcpy(line, &read_buf[pos], linelen);
            line[linelen - 1] = '\0';
            pos = i + 1;

            LogRecord        raw;
            LogRecordEscaped esc;

            log_record_parse (cfg->helpers, line, &raw);
            log_record_escape(cfg->helpers, &raw,  &esc);
            json_writer_append(&writer, &esc);
        }

        progress_counter      += bytes_read;
        *cfg->total_processed += bytes_read;

        if (progress_counter >= 10ULL * 1024 * 1024) {
            cfg->helpers->print_progress(
                *cfg->total_processed,
                cfg->total_size,
                cfg->start_clock
            );
            fflush(bin);
            fflush(idx);
            progress_counter = 0;
        }
    }

    json_writer_flush(&writer);
    fflush(bin); fflush(idx);
    fclose(bin); fclose(idx);
    fclose(in);

    free(read_buf);
    free(out_buf);

    result->entries = writer.entries;
    result->ok      = 1;
}