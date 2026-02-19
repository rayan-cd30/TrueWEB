#ifndef LOG_HELPER_H
#define LOG_HELPER_H

#include <stdint.h>
#include <stddef.h>

typedef struct LogHelper {
    void (*print_progress)(uint64_t processed, uint64_t total, double start_time);
    void (*escape_json)(char *dest, const char *src, size_t max_len);
    void (*get_field)(const char *line, const char *key, char *out, size_t max_len);
} LogHelper;

LogHelper* log_helper_get(void);

#endif // LOG_HELPER_H
