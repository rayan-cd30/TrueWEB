#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BLOCK_SIZE      8*1024*1024
#define OUT_BUFFER_SIZE 8*1024*1024
#define MAX_LINE        65536

typedef struct {
    uint64_t offset;
    uint32_t len;
} LogIndexEntry;

void print_progress(uint64_t processed, uint64_t total, double start_time){
    double elapsed = (double)(clock() - start_time)/CLOCKS_PER_SEC;
    double speed   = processed / 1024.0 / 1024.0 / elapsed;
    double percent = (double)processed / total * 100.0;
    printf("\rProgress: %.2f%% %.2f MB/s", percent, speed);
    fflush(stdout);
}

void escape_json(char *dest, const char *src, size_t max_len){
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

void get_field(const char *line, const char *key, char *out, size_t max_len){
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

int main(int argc, char *argv[]){
    if(argc < 2){ printf("Usage: %s <logfile>\n", argv[0]); return 1; }

    const char* infile = argv[1];
    const char* outbin = "logs.json";
    const char* outidx = "logs.idx";

    FILE *in  = fopen(infile, "r");
    FILE *bin = fopen(outbin, "wb");
    FILE *idx = fopen(outidx, "wb");
    if(!in || !bin || !idx){ perror("fopen"); return 1; }

    fseek(in, 0, SEEK_END);
    uint64_t file_size = ftell(in);
    fseek(in, 0, SEEK_SET);

    char *buffer = malloc(BLOCK_SIZE);
    char *outbuf = malloc(OUT_BUFFER_SIZE);
    if(!buffer || !outbuf){ perror("malloc"); return 1; }

    uint64_t offset    = 0;
    uint64_t processed = 0;
    clock_t  start     = clock();
    size_t   out_pos   = 0;

    size_t bytes_read;
    while((bytes_read = fread(buffer, 1, BLOCK_SIZE, in)) > 0){
        size_t pos = 0;
        for(size_t i = 0; i < bytes_read; i++){
            if(buffer[i] == '\n' || i == bytes_read-1){
                size_t linelen = i - pos + 1;
                if(linelen > MAX_LINE) linelen = MAX_LINE;

                char line[MAX_LINE];
                memcpy(line, &buffer[pos], linelen);
                line[linelen-1] = 0;

                // Champs bruts (sans doublon)
                char date[32],         time_[32],        eventtime[32],     tz[16];
                char logid[32],        type_[32],        subtype[64],       level[32];
                char devname[128],     devid[128],       vd[64];
                char srcip[64],        srcname[128],     srcport[16],       srcintf[64];
                char srcmac[32],       srccountry[64],   srchwvendor[64];
                char devtype[64],      osname[64],       srcswversion[16];
                char dstip[64],        dstport[16],      dstintf[64];
                char dstcountry[64],   dstinetsvc[128];
                char proto[16],        sessionid[32];
                char action[64],       service[128];
                char policyid[32],     policyname[128];
                char user[128],        authserver[64];
                char app[128],         appid[16],        appcat[64],        apprisk[32];
                char hostname[128],    msg[256];
                char duration[16],     sentbyte[16],     rcvdbyte[16];
                char sentpkt[16],      rcvdpkt[16];

                get_field(line,"date",         date,         sizeof(date));
                get_field(line,"time",         time_,        sizeof(time_));
                get_field(line,"eventtime",    eventtime,    sizeof(eventtime));
                get_field(line,"tz",           tz,           sizeof(tz));
                get_field(line,"logid",        logid,        sizeof(logid));
                get_field(line,"type",         type_,        sizeof(type_));
                get_field(line,"subtype",      subtype,      sizeof(subtype));
                get_field(line,"level",        level,        sizeof(level));
                get_field(line,"devname",      devname,      sizeof(devname));
                get_field(line,"devid",        devid,        sizeof(devid));
                get_field(line,"vd",           vd,           sizeof(vd));
                get_field(line,"srcip",        srcip,        sizeof(srcip));
                get_field(line,"srcname",      srcname,      sizeof(srcname));
                get_field(line,"srcport",      srcport,      sizeof(srcport));
                get_field(line,"srcintf",      srcintf,      sizeof(srcintf));
                get_field(line,"srcmac",       srcmac,       sizeof(srcmac));
                get_field(line,"srccountry",   srccountry,   sizeof(srccountry));
                get_field(line,"srchwvendor",  srchwvendor,  sizeof(srchwvendor));
                get_field(line,"devtype",      devtype,      sizeof(devtype));
                get_field(line,"osname",       osname,       sizeof(osname));
                get_field(line,"srcswversion", srcswversion, sizeof(srcswversion));
                get_field(line,"dstip",        dstip,        sizeof(dstip));
                get_field(line,"dstport",      dstport,      sizeof(dstport));
                get_field(line,"dstintf",      dstintf,      sizeof(dstintf));
                get_field(line,"dstcountry",   dstcountry,   sizeof(dstcountry));
                get_field(line,"dstinetsvc",   dstinetsvc,   sizeof(dstinetsvc));
                get_field(line,"proto",        proto,        sizeof(proto));
                get_field(line,"sessionid",    sessionid,    sizeof(sessionid));
                get_field(line,"action",       action,       sizeof(action));
                get_field(line,"service",      service,      sizeof(service));
                get_field(line,"policyid",     policyid,     sizeof(policyid));
                get_field(line,"policyname",   policyname,   sizeof(policyname));
                get_field(line,"user",         user,         sizeof(user));
                get_field(line,"authserver",   authserver,   sizeof(authserver));
                get_field(line,"app",          app,          sizeof(app));
                get_field(line,"appid",        appid,        sizeof(appid));
                get_field(line,"appcat",       appcat,       sizeof(appcat));
                get_field(line,"apprisk",      apprisk,      sizeof(apprisk));
                get_field(line,"hostname",     hostname,     sizeof(hostname));
                get_field(line,"msg",          msg,          sizeof(msg));
                get_field(line,"duration",     duration,     sizeof(duration));
                get_field(line,"sentbyte",     sentbyte,     sizeof(sentbyte));
                get_field(line,"rcvdbyte",     rcvdbyte,     sizeof(rcvdbyte));
                get_field(line,"sentpkt",      sentpkt,      sizeof(sentpkt));
                get_field(line,"rcvdpkt",      rcvdpkt,      sizeof(rcvdpkt));

                // Échappement JSON pour tous les champs
                char esc_date[64],        esc_time[64],        esc_eventtime[64],   esc_tz[32];
                char esc_logid[64],       esc_type[64],        esc_subtype[128],    esc_level[64];
                char esc_devname[256],    esc_devid[256],      esc_vd[128];
                char esc_srcip[128],      esc_srcname[256],    esc_srcport[32],     esc_srcintf[128];
                char esc_srcmac[64],      esc_srccountry[128], esc_srchwvendor[128];
                char esc_devtype[128],    esc_osname[128],     esc_srcswversion[32];
                char esc_dstip[128],      esc_dstport[32],     esc_dstintf[128];
                char esc_dstcountry[128], esc_dstinetsvc[256];
                char esc_proto[32],       esc_sessionid[64];
                char esc_action[128],     esc_svc[256];
                char esc_policyid[64],    esc_policyname[256];
                char esc_user[256],       esc_authserver[128];
                char esc_app[256],        esc_appid[32],       esc_appcat[128],     esc_apprisk[64];
                char esc_hostname[256],   esc_msg[512];

                escape_json(esc_date,         date,         sizeof(esc_date));
                escape_json(esc_time,         time_,        sizeof(esc_time));
                escape_json(esc_eventtime,    eventtime,    sizeof(esc_eventtime));
                escape_json(esc_tz,           tz,           sizeof(esc_tz));
                escape_json(esc_logid,        logid,        sizeof(esc_logid));
                escape_json(esc_type,         type_,        sizeof(esc_type));
                escape_json(esc_subtype,      subtype,      sizeof(esc_subtype));
                escape_json(esc_level,        level,        sizeof(esc_level));
                escape_json(esc_devname,      devname,      sizeof(esc_devname));
                escape_json(esc_devid,        devid,        sizeof(esc_devid));
                escape_json(esc_vd,           vd,           sizeof(esc_vd));
                escape_json(esc_srcip,        srcip,        sizeof(esc_srcip));
                escape_json(esc_srcname,      srcname,      sizeof(esc_srcname));
                escape_json(esc_srcport,      srcport,      sizeof(esc_srcport));
                escape_json(esc_srcintf,      srcintf,      sizeof(esc_srcintf));
                escape_json(esc_srcmac,       srcmac,       sizeof(esc_srcmac));
                escape_json(esc_srccountry,   srccountry,   sizeof(esc_srccountry));
                escape_json(esc_srchwvendor,  srchwvendor,  sizeof(esc_srchwvendor));
                escape_json(esc_devtype,      devtype,      sizeof(esc_devtype));
                escape_json(esc_osname,       osname,       sizeof(esc_osname));
                escape_json(esc_srcswversion, srcswversion, sizeof(esc_srcswversion));
                escape_json(esc_dstip,        dstip,        sizeof(esc_dstip));
                escape_json(esc_dstport,      dstport,      sizeof(esc_dstport));
                escape_json(esc_dstintf,      dstintf,      sizeof(esc_dstintf));
                escape_json(esc_dstcountry,   dstcountry,   sizeof(esc_dstcountry));
                escape_json(esc_dstinetsvc,   dstinetsvc,   sizeof(esc_dstinetsvc));
                escape_json(esc_proto,        proto,        sizeof(esc_proto));
                escape_json(esc_sessionid,    sessionid,    sizeof(esc_sessionid));
                escape_json(esc_action,       action,       sizeof(esc_action));
                escape_json(esc_svc,          service,      sizeof(esc_svc));
                escape_json(esc_policyid,     policyid,     sizeof(esc_policyid));
                escape_json(esc_policyname,   policyname,   sizeof(esc_policyname));
                escape_json(esc_user,         user,         sizeof(esc_user));
                escape_json(esc_authserver,   authserver,   sizeof(esc_authserver));
                escape_json(esc_app,          app,          sizeof(esc_app));
                escape_json(esc_appid,        appid,        sizeof(esc_appid));
                escape_json(esc_appcat,       appcat,       sizeof(esc_appcat));
                escape_json(esc_apprisk,      apprisk,      sizeof(esc_apprisk));
                escape_json(esc_hostname,     hostname,     sizeof(esc_hostname));
                escape_json(esc_msg,          msg,          sizeof(esc_msg));

                // Valeurs numériques sûres
                char num_srcport[32],  num_dstport[32],  num_proto[32],    num_appid[32];
                char num_duration[16], num_sentbyte[32], num_rcvdbyte[32];
                char num_sentpkt[16],  num_rcvdpkt[16];
                snprintf(num_srcport,  sizeof(num_srcport),  "%s", esc_srcport[0]  ? esc_srcport  : "0");
                snprintf(num_dstport,  sizeof(num_dstport),  "%s", esc_dstport[0]  ? esc_dstport  : "0");
                snprintf(num_proto,    sizeof(num_proto),    "%s", esc_proto[0]    ? esc_proto    : "0");
                snprintf(num_appid,    sizeof(num_appid),    "%s", esc_appid[0]    ? esc_appid    : "0");
                snprintf(num_duration, sizeof(num_duration), "%s", duration[0]     ? duration     : "0");
                snprintf(num_sentbyte, sizeof(num_sentbyte), "%s", sentbyte[0]     ? sentbyte     : "0");
                snprintf(num_rcvdbyte, sizeof(num_rcvdbyte), "%s", rcvdbyte[0]     ? rcvdbyte     : "0");
                snprintf(num_sentpkt,  sizeof(num_sentpkt),  "%s", sentpkt[0]      ? sentpkt      : "0");
                snprintf(num_rcvdpkt,  sizeof(num_rcvdpkt),  "%s", rcvdpkt[0]      ? rcvdpkt      : "0");

                char json_line[8192];
                int n = snprintf(json_line, sizeof(json_line),
                    "{"
                    "\"date\":\"%s\",\"time\":\"%s\",\"eventtime\":\"%s\",\"tz\":\"%s\","
                    "\"logid\":\"%s\",\"type\":\"%s\",\"subtype\":\"%s\",\"level\":\"%s\","
                    "\"devname\":\"%s\",\"devid\":\"%s\",\"vd\":\"%s\","
                    "\"srcip\":\"%s\",\"srcname\":\"%s\",\"srcport\":%s,\"srcintf\":\"%s\","
                    "\"srcmac\":\"%s\",\"srccountry\":\"%s\","
                    "\"srchwvendor\":\"%s\",\"devtype\":\"%s\",\"osname\":\"%s\",\"srcswversion\":\"%s\","
                    "\"dstip\":\"%s\",\"dstport\":%s,\"dstintf\":\"%s\","
                    "\"dstcountry\":\"%s\",\"dstinetsvc\":\"%s\","
                    "\"proto\":%s,\"sessionid\":\"%s\","
                    "\"action\":\"%s\",\"service\":\"%s\","
                    "\"policyid\":\"%s\",\"policyname\":\"%s\","
                    "\"user\":\"%s\",\"authserver\":\"%s\","
                    "\"app\":\"%s\",\"appid\":%s,\"appcat\":\"%s\",\"apprisk\":\"%s\","
                    "\"hostname\":\"%s\",\"msg\":\"%s\","
                    "\"duration\":%s,\"sentbyte\":%s,\"rcvdbyte\":%s,"
                    "\"sentpkt\":%s,\"rcvdpkt\":%s"
                    "}\n",
                    esc_date,        esc_time,       esc_eventtime,  esc_tz,
                    esc_logid,       esc_type,       esc_subtype,    esc_level,
                    esc_devname,     esc_devid,      esc_vd,
                    esc_srcip,       esc_srcname,    num_srcport,    esc_srcintf,
                    esc_srcmac,      esc_srccountry,
                    esc_srchwvendor, esc_devtype,    esc_osname,     esc_srcswversion,
                    esc_dstip,       num_dstport,    esc_dstintf,
                    esc_dstcountry,  esc_dstinetsvc,
                    num_proto,       esc_sessionid,
                    esc_action,      esc_svc,
                    esc_policyid,    esc_policyname,
                    esc_user,        esc_authserver,
                    esc_app,         num_appid,      esc_appcat,     esc_apprisk,
                    esc_hostname,    esc_msg,
                    num_duration,    num_sentbyte,   num_rcvdbyte,
                    num_sentpkt,     num_rcvdpkt
                );

                if(out_pos + n >= OUT_BUFFER_SIZE){
                    fwrite(outbuf, 1, out_pos, bin);
                    out_pos = 0;
                }
                memcpy(outbuf + out_pos, json_line, n);
                out_pos += n;

                uint64_t off_le = offset;
                uint32_t len32  = (uint32_t)n;
                fwrite(&off_le, sizeof(off_le), 1, idx);
                fwrite(&len32,  sizeof(len32),  1, idx);
                offset += n;

                pos = i + 1;
            }
        }

        processed += bytes_read;
        static uint64_t counter = 0;
        counter += bytes_read;
        if(counter >= 10*1024*1024){
            print_progress(processed, file_size, (double)start);
            fflush(bin);
            fflush(idx);
            counter = 0;
        }
    }

    if(out_pos > 0) fwrite(outbuf, 1, out_pos, bin);

    print_progress(processed, file_size, (double)start);
    printf("\nConversion JSON terminée !\n");

    free(buffer);
    free(outbuf);
    fclose(in);
    fclose(bin);
    fclose(idx);

    return 0;
}