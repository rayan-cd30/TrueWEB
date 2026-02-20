#include "log_helper.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

/* ─── Codes ANSI ─────────────────────────────────────────────────────────── */
#define ANSI_RESET   "\x1b[0m"
#define ANSI_BOLD    "\x1b[1m"
#define ANSI_GREEN   "\x1b[32m"
#define ANSI_CYAN    "\x1b[36m"
#define ANSI_BLUE    "\x1b[34m"
#define ANSI_YELLOW  "\x1b[33m"
#define ANSI_GRAY    "\x1b[90m"

#define BAR_WIDTH    30

/* ─── Barre de progression style pip ────────────────────────────────────── */
static void render_bar(char *out, size_t out_size, double pct)
{
    int filled = (int)(pct / 100.0 * BAR_WIDTH);
    if (filled > BAR_WIDTH) filled = BAR_WIDTH;

    size_t pos = 0;

    /* partie remplie en bleu ━ */
    pos += snprintf(out + pos, out_size - pos, ANSI_BLUE);
    for (int i = 0; i < filled; i++)
        pos += snprintf(out + pos, out_size - pos, "━");

    /* partie vide : barre grise (plus de points) */
    pos += snprintf(out + pos, out_size - pos, ANSI_GRAY);
    for (int i = filled; i < BAR_WIDTH; i++)
        pos += snprintf(out + pos, out_size - pos, "━");

    pos += snprintf(out + pos, out_size - pos, ANSI_RESET);
}

/* ─── Formatage de l'ETA ─────────────────────────────────────────────────── */
static void format_eta(char *out, size_t out_size, double elapsed, double pct)
{
    if (pct <= 0.5) {
        snprintf(out, out_size, "eta --:--");
        return;
    }
    double total_est = elapsed / (pct / 100.0);
    double remaining = total_est - elapsed;
    if (remaining < 0) remaining = 0;

    int mins = (int)(remaining / 60);
    int secs = (int)remaining % 60;

    if (mins > 0)
        snprintf(out, out_size, "eta %dm%02ds", mins, secs);
    else
        snprintf(out, out_size, "eta %ds", secs);
}

/* ─── print_progress ─────────────────────────────────────────────────────── */
static void lh_print_progress(uint64_t processed, uint64_t total,
                               double start_time,
                               const char *current_file,
                               uint64_t file_processed, uint64_t file_total)
{
    double elapsed = (double)(clock() - start_time) / CLOCKS_PER_SEC;
    if (elapsed <= 0.0) elapsed = 1e-6;

    double speed      = processed / 1024.0 / 1024.0 / elapsed;
    double pct_total  = total      ? (double)processed      / total      * 100.0 : 0.0;
    double pct_file   = file_total ? (double)file_processed / file_total * 100.0 : 0.0;

    char bar_file[256], bar_total[256];
    render_bar(bar_file,  sizeof(bar_file),  pct_file);
    render_bar(bar_total, sizeof(bar_total), pct_total);

    char eta[32];
    format_eta(eta, sizeof(eta), elapsed, pct_total);

    /* nom de fichier tronqué à 20 chars */
    char fname[21] = {0};
    if (current_file) {
        snprintf(fname, sizeof(fname), "%-20.20s", current_file);
    }

    /* 2 lignes : fichier courant + total — on remonte le curseur avec \x1b[2A */
    printf("\r\x1b[2A"                                      /* remonter 2 lignes */
           "  " ANSI_BOLD "%s" ANSI_RESET "  %s  "
           ANSI_CYAN "%5.1f%%" ANSI_RESET "  "
           ANSI_CYAN "%.1f MB/s" ANSI_RESET
           "                    \n"
           "  " ANSI_BOLD "%-20s" ANSI_RESET "  %s  "
           ANSI_CYAN "%5.1f%%" ANSI_RESET "  "
           ANSI_YELLOW "%s" ANSI_RESET
           "                    \n",
           fname,    bar_file,  pct_file,  speed,
           "Total",  bar_total, pct_total, eta);

    fflush(stdout);
}

/* ─── Header affiché au démarrage ───────────────────────────────────────── */
static void lh_print_header(int nb_files, uint64_t total_size)
{
    double size_gb = total_size / 1024.0 / 1024.0 / 1024.0;
    printf("\n" ANSI_BOLD "Parsing logs" ANSI_RESET
           " (%d file%s, %.1f GB)\n\n\n",   /* 2 \n pour les 2 lignes de progress */
           nb_files, nb_files > 1 ? "s" : "", size_gb);
}

/* ─── escape_json ────────────────────────────────────────────────────────── */
static void lh_escape_json(char *dest, const char *src, size_t max_len)
{
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 6 < max_len; i++) {
        unsigned char c = (unsigned char)src[i];
        if      (c == '"' ) { dest[j++]='\\'; dest[j++]='"';  }
        else if (c == '\\'){ dest[j++]='\\'; dest[j++]='\\'; }
        else if (c == '\b'){ dest[j++]='\\'; dest[j++]='b';  }
        else if (c == '\f'){ dest[j++]='\\'; dest[j++]='f';  }
        else if (c == '\n'){ dest[j++]='\\'; dest[j++]='n';  }
        else if (c == '\r'){ dest[j++]='\\'; dest[j++]='r';  }
        else if (c == '\t'){ dest[j++]='\\'; dest[j++]='t';  }
        else if (c < 0x20) {
            static const char hex[] = "0123456789abcdef";
            dest[j++]='\\'; dest[j++]='u'; dest[j++]='0'; dest[j++]='0';
            dest[j++]=hex[(c>>4)&0xF]; dest[j++]=hex[c&0xF];
        } else {
            dest[j++] = (char)c;
        }
    }
    dest[j] = '\0';
}

/* ─── get_field ──────────────────────────────────────────────────────────── */
static void lh_get_field(const char *line, const char *key, char *out, size_t max_len)
{
    /* on cherche "key=" pour éviter les faux positifs (ex: time= vs timestamp=) */
    char search[128];
    snprintf(search, sizeof(search), "%s=", key);

    const char *p = line;
    while ((p = strstr(p, search)) != NULL) {
        /* vérifier que c'est un vrai début de champ :
           soit début de ligne, soit précédé d'un espace */
        if (p == line || *(p - 1) == ' ') break;
        p++; /* faux positif, continuer */
    }
    if (!p) { out[0] = '\0'; return; }
    p += strlen(key);
    if (*p == '=') p++;
    if (*p == '"') {
        p++;
        size_t i = 0;
        while (p[i] && p[i] != '"' && i < max_len - 1) { out[i] = p[i]; i++; }
        out[i] = '\0';
    } else {
        size_t i = 0;
        while (p[i] && p[i] != ' ' && i < max_len - 1) { out[i] = p[i]; i++; }
        out[i] = '\0';
    }
}

/* ─── Singleton ──────────────────────────────────────────────────────────── */
static LogHelper lh = {
    .print_progress = lh_print_progress,
    .print_header   = lh_print_header,
    .escape_json    = lh_escape_json,
    .get_field      = lh_get_field,
};

LogHelper *log_helper_get(void) { return &lh; }