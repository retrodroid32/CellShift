#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *modes[] = {"SCANNER","USB","EMBEDDED","HOTSPOT"};
static unsigned mode = 0;
static void command(const char *s) {
    if (!strcmp(s,"AT")) puts("OK");
    else if (!strcmp(s,"ATI")) puts("CellShift 0.1.0-dev FNK0104B");
    else if (!strcmp(s,"AT+RFSTATUS?")) puts("RF_BACKEND=ABSENT;TX=NOT_IMPLEMENTED");
    else if (!strcmp(s,"AT+MODE?")) puts(modes[mode]);
    else if (!strncmp(s,"AT+MODE=",8) && strlen(s)==9 && s[8]>='0' && s[8]<='3') {
        mode=(unsigned)(s[8]-'0'); puts("OK: CONTROL MODE ONLY");
    } else if (!strcmp(s,"AT+SCAN") || !strcmp(s,"AT+CSQ") || !strcmp(s,"AT+CELLS?")) puts("ERROR: RF BACKEND NOT INTEGRATED");
    else puts("ERROR: UNSUPPORTED");
}
void app_main(void) {
    char line[128]; size_t n=0; int overflow=0;
    puts("CellShift LAB: RF backend absent");
    for (;;) {
        int c=getchar();
        if(c==EOF) { clearerr(stdin); vTaskDelay(pdMS_TO_TICKS(20)); continue; }
        if(c=='\r' || c=='\n') {
            if(overflow) puts("ERROR: LINE TOO LONG");
            else if(n) { line[n]=0; command(line); }
            n=0; overflow=0;
        } else if(!overflow) {
            if(n<sizeof(line)-1) line[n++]=(char)c;
            else overflow=1;
        }
    }
}
