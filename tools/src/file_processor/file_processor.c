#include "file_processor.h"
#include "line_parser.h"
#include "json_writer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define MAX_LINE 65536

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

void process_file(const char *path, ProcessorConfig *cfg, FileResult *result)
{
    result->ok      = 0;
    result->entries = 0;

    FILE *in = fopen(path, "r");
    if (!in) {
        fprintf(stderr, "Skip: %s — %s\n", path, strerror(errno));
        return;
    }

    fseek(in, 0, SEEK_END);
    uint64_t file_total = (uint64_t)ftell(in);
    fseek(in, 0, SEEK_SET);

    /* basename + parent pour éviter les collisions */
    const char *base         = path;
    const char *parent_start = NULL;
    const char *parent_end   = NULL;
    for (const char *p = path; *p; p++) {
        if (*p == '/' || *p == '\\') {
            parent_start = parent_end ? parent_end + 1 : NULL;
            parent_end   = p;
            base         = p + 1;
        }
    }

    char unique_name[512];
    if (parent_start && parent_end) {
        size_t plen = (size_t)(parent_end - parent_start);
        snprintf(unique_name, sizeof(unique_name), "%.*s_%s", (int)plen, parent_start, base);
    } else {
        snprintf(unique_name, sizeof(unique_name), "%s", base);
    }

    snprintf(result->source, sizeof(result->source), "%s", unique_name);
    snprintf(result->json,   sizeof(result->json),   "%s/%s.json", cfg->outdir, unique_name);
    snprintf(result->idx,    sizeof(result->idx),    "%s/%s.idx",  cfg->outdir, unique_name);

    FILE *bin = fopen(result->json, "wb");
    FILE *idx = fopen(result->idx,  "wb");
    if (!bin || !idx) {
        perror("fopen output");
        if (bin) fclose(bin);
        if (idx) fclose(idx);
        fclose(in);
        return;
    }

    char *read_buf = malloc(cfg->block_size);
    char *out_buf  = malloc(cfg->out_buf_size);
    char *leftover = malloc(MAX_LINE);
    char *json_tmp = malloc(MAX_LINE * 2); /* buffer JSON par ligne */
    if (!read_buf || !out_buf || !leftover || !json_tmp) {
        perror("malloc");
        free(read_buf); free(out_buf); free(leftover); free(json_tmp);
        fclose(bin); fclose(idx); fclose(in);
        return;
    }
    size_t leftover_len = 0;

    JsonWriter writer;
    json_writer_init(&writer, bin, idx, out_buf, cfg->out_buf_size);

    size_t   bytes_read;
    uint64_t progress_counter = 0;
    uint64_t file_processed   = 0;

    while ((bytes_read = fread(read_buf, 1, cfg->block_size, in)) > 0) {

        size_t pos = 0;

        for (size_t i = 0; i < bytes_read; i++) {
            if (read_buf[i] != '\n') continue;

            size_t frag_len  = i - pos;
            size_t total_len = leftover_len + frag_len;
            if (total_len >= MAX_LINE) total_len = MAX_LINE - 1;

            char line[MAX_LINE];
            if (leftover_len > 0)
                memcpy(line, leftover, leftover_len);
            memcpy(line + leftover_len, &read_buf[pos], total_len - leftover_len);
            line[total_len] = '\0';
            leftover_len = 0;

            if (total_len > 0) {
                ParsedLine pl;
                line_parse(line, &pl);
                if (pl.count > 0) {
                    int n = line_to_json(&pl, cfg->helpers, json_tmp, MAX_LINE * 2);
                    if (n > 0)
                        json_writer_raw(&writer, json_tmp, (size_t)n);
                }
            }
            pos = i + 1;
        }

        /* résidu fin de bloc */
        if (pos < bytes_read) {
            size_t rem = bytes_read - pos;
            if (leftover_len + rem < MAX_LINE) {
                memcpy(leftover + leftover_len, &read_buf[pos], rem);
                leftover_len += rem;
            }
        }

        file_processed        += bytes_read;
        progress_counter      += bytes_read;
        *cfg->total_processed += bytes_read;

        if (progress_counter >= 10ULL * 1024 * 1024) {
            cfg->helpers->print_progress(
                *cfg->total_processed, cfg->total_size,
                cfg->start_clock, base,
                file_processed, file_total
            );
            fflush(bin); fflush(idx);
            progress_counter = 0;
        }
    }

    /* dernier résidu */
    if (leftover_len > 0) {
        leftover[leftover_len] = '\0';
        ParsedLine pl;
        line_parse(leftover, &pl);
        if (pl.count > 0) {
            int n = line_to_json(&pl, cfg->helpers, json_tmp, MAX_LINE * 2);
            if (n > 0)
                json_writer_raw(&writer, json_tmp, (size_t)n);
        }
    }

    cfg->helpers->print_progress(
        *cfg->total_processed, cfg->total_size,
        cfg->start_clock, base, file_total, file_total
    );

    json_writer_flush(&writer);
    fflush(bin); fflush(idx);
    fclose(bin); fclose(idx);
    fclose(in);
    free(read_buf); free(out_buf); free(leftover); free(json_tmp);

    result->entries = writer.entries;
    result->ok      = 1;
}