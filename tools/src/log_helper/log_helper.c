#include "log_helper.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static void lh_print_progress(uint64_t processed, uint64_t total, double start_time){
    double elapsed = (double)(clock() - start_time)/CLOCKS_PER_SEC;
    if(elapsed <= 0.0) elapsed = 1e-6;
    double speed   = processed / 1024.0 / 1024.0 / elapsed;
    double percent = total ? (double)processed / total * 100.0 : 0.0;
    printf("\rProgress: %.2f%% %.2f MB/s", percent, speed);
    fflush(stdout);
}

static void lh_escape_json(char *dest, const char *src, size_t max_len){
    size_t j = 0;
    for(size_t i = 0; src[i] != '\0' && j + 6 < max_len; i++){
        unsigned char c = (unsigned char)src[i];
        if     (c == '"' ){ dest[j++]='\\'; dest[j++]='"';  }
        else if(c == '\\'){ dest[j++]='\\'; dest[j++]='\\'; }
        else if(c == '\b'){ dest[j++]='\\'; dest[j++]='b';  }
        else if(c == '\f'){ dest[j++]='\\'; dest[j++]='f';  }
        else if(c == '\n'){ dest[j++]='\\'; dest[j++]='n';  }
        else if(c == '\r'){ dest[j++]='\\'; dest[j++]='r';  }
        else if(c == '\t'){ dest[j++]='\\'; dest[j++]='t';  }
        else if(c < 0x20){
            static const char hex[] = "0123456789abcdef";
            dest[j++]='\\'; dest[j++]='u'; dest[j++]='0'; dest[j++]='0';
            dest[j++]=hex[(c>>4)&0xF]; dest[j++]=hex[c&0xF];
        } else {
            dest[j++]=(char)c;
        }
    }
    dest[j]='\0';
}

static void lh_get_field(const char *line, const char *key, char *out, size_t max_len){
    const char *p = strstr(line, key);
    if(!p){ out[0]='\0'; return; }
    p += strlen(key);
    if(*p=='=') p++;
    if(*p=='"'){
        p++;
        size_t i=0;
        while(p[i] && p[i]!='"' && i<max_len-1){ out[i]=p[i]; i++; }
        out[i]='\0';
    } else {
        size_t i=0;
        while(p[i] && p[i]!=' ' && i<max_len-1){ out[i]=p[i]; i++; }
        out[i]='\0';
    }
}

static LogHelper lh = {
    .print_progress = lh_print_progress,
    .escape_json   = lh_escape_json,
    .get_field     = lh_get_field
};

LogHelper* log_helper_get(void){ return &lh; }
