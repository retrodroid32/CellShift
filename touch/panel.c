// SPDX-License-Identifier: AGPL-3.0-or-later
// FNK0104B only. Display owned by the scanner between captures.
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "scan.h"
#include "version.h"
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <complex.h>
#include <math.h>
#include "panel.h"

static spi_device_handle_t lcd;
static i2c_master_dev_handle_t ft;
static QueueHandle_t taps;
static atomic_bool touch_fault;
static atomic_uint pll_count;
static bool stopped, ready, paired;
static int active_band;
static int band_index, page, count, missed, correction;
static const int bands[]={2,66,7,1,3,25,30,70};
static const struct cell *results;
static int64_t started, last_update;
typedef struct {int x,y;} Tap;
enum {BG=0x08e4, CARD=0x11e8, MINT=0x47b8, WHITE=0xefff, AMBER=0xfd48, BLUE=0x2434};
static void wait_ms(int ms){vTaskDelay(pdMS_TO_TICKS(ms)+1);}
static void send_bytes(int dc,const void *data,int n){
    gpio_set_level(46,dc);
    spi_transaction_t t={.length=8*n,.tx_buffer=data};
    ESP_ERROR_CHECK(spi_device_polling_transmit(lcd,&t));
}
static void cmd(uint8_t c,const uint8_t *d,int n){
    send_bytes(0,&c,1);
    if(n) send_bytes(1,d,n);
}
#define REG(c,...) cmd(c,(const uint8_t[]){__VA_ARGS__},sizeof((uint8_t[]){__VA_ARGS__}))
static void window(int x,int y,int w,int h){
    int r=x+w-1,b=y+h-1;
    REG(0x2a,x>>8,x,r>>8,r);
    REG(0x2b,y>>8,y,b>>8,b);
    cmd(0x2c,NULL,0);
}
// Five columns per glyph, low bit first.
static const char keys[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-/+%:";
static const uint8_t font[][5]={
{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},
{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
{126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},
{97,81,73,69,67},{0,96,96,0,0},{8,8,8,8,8},{32,16,8,4,2},{8,8,62,8,8},{99,19,8,100,99},{0,54,54,0,0}};
static uint16_t row[240];
static void tile(int x,int y,int w,int h,int bg,int fg,const char *s){
    if(!lcd || w<=0 || h<=0) return;
    int len=strlen(s), z=len<=w/12?2:1;
    int left=(w-6*z*len)/2,top=(h-7*z)/2;
    window(x,y,w,h);
    for(int j=0;j<h;j++){
        if(j==0 || (j>=top && j<=top+7*z)){
            for(int i=0;i<w;i++) row[i]=__builtin_bswap16(bg);
            if(j>=top && j<top+7*z){
                for(int k=0;k<len;k++){
                    char c=s[k];
                    const char *p=strchr(keys,c>='a'&&c<='z'?c-32:c);
                    if(!p) continue;
                    for(int i=0;i<5*z;i++){
                        int col=left+k*6*z+i;
                        if(col>=0 && col<w && (font[p-keys][i/z]&(1<<((j-top)/z))))
                            row[col]=__builtin_bswap16(fg);
                    }
                }
            }
        }
        send_bytes(1,row,w*2);
    }
}
static void line(int y,int h,int fg,const char *s){tile(0,y,240,h,BG,fg,s);}
static void read_touch(void *arg){
    int quiet=3,errors=0;
    for(;;){
        uint8_t reg=2,d[5];
        if(i2c_master_transmit_receive(ft,&reg,1,d,5,40)!=ESP_OK){
            if(++errors>=5) touch_fault=true;
        }else{
            errors=0;
            touch_fault=false;
            if(!(d[0]&15)){
                if(quiet<3) quiet++;
            }else if((d[0]&15)==1 && (d[1]>>6)!=1){
                Tap t={((d[1]&15)<<8)|d[2],((d[3]&15)<<8)|d[4]};
                if(quiet>=3 && t.x<240 && t.y<320) xQueueSend(taps,&t,0);
                quiet=0;
            }
        }
        wait_ms(20);
    }
}
static bool touch_init(void){
    gpio_reset_pin(18);
    gpio_set_direction(18,GPIO_MODE_OUTPUT);
    gpio_set_level(18,0);
    wait_ms(20);
    gpio_set_level(18,1);
    wait_ms(200);
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t cfg={.i2c_port=0,.sda_io_num=16,.scl_io_num=15,
        .clk_source=I2C_CLK_SRC_DEFAULT,.glitch_ignore_cnt=7,.flags.enable_internal_pullup=1};
    i2c_device_config_t dev={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x38,.scl_speed_hz=100000};
    if(i2c_new_master_bus(&cfg,&bus)!=ESP_OK || i2c_master_bus_add_device(bus,&dev,&ft)!=ESP_OK) return false;
    taps=xQueueCreate(4,sizeof(Tap));
    return taps && xTaskCreatePinnedToCore(read_touch,"ft6336",3584,NULL,2,NULL,0)==pdPASS;
}
static void header(void){
    tile(0,0,240,30,CARD,MINT,"CELLSHIFT  /  RX");
    line(30,24,WHITE,"V" CS_VERSION);
}
void panel_start(int error,int ppb){
    correction=ppb;
    ready=!error;
    gpio_config_t pins={.mode=GPIO_MODE_OUTPUT,.pin_bit_mask=(1ULL<<45)|(1ULL<<46)};
    gpio_config(&pins);
    gpio_set_level(45,0);
    spi_bus_config_t bus={.mosi_io_num=11,.miso_io_num=13,.sclk_io_num=12,
        .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=480};
    spi_device_interface_config_t dev={.clock_speed_hz=40000000,.spics_io_num=10,.queue_size=1};
    if(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO)!=ESP_OK ||
       spi_bus_add_device(SPI2_HOST,&dev,&lcd)!=ESP_OK) return;
    cmd(1,NULL,0);
    wait_ms(150);
    REG(0xcf,0,0xc1,0x30);
    REG(0xed,0x64,3,0x12,0x81);
    REG(0xe8,0x85,0,0x78);
    REG(0xcb,0x39,0x2c,0,0x34,2);
    REG(0xf7,0x20);
    REG(0xea,0,0);
    REG(0xc0,0x23);
    REG(0xc1,0x10);
    REG(0xc5,0x3e,0x28);
    REG(0xc7,0x86);
    REG(0x36,0x40);
    REG(0x3a,0x55);
    REG(0xb1,0,0x18);
    REG(0xb6,8,0x82,0x27);
    REG(0x26,1);
    cmd(0x11,NULL,0);
    wait_ms(130);
    cmd(0x21,NULL,0);
    cmd(0x29,NULL,0);
    line(0,320,WHITE,"");
    header();
    gpio_set_level(45,1);
    if(!touch_init()) touch_fault=true;
    if(error){
        char msg[40];
        snprintf(msg,sizeof msg,"RX INIT ERROR %d",error);
        line(80,60,AMBER,msg);
    }
}

// Touch events run on the existing USB command task, never a second RF worker.
static void home(void){
    char buf[48];
    line(54,210,WHITE,"");
    if(paired) strcpy(buf,"B2 + B66");
    else snprintf(buf,sizeof buf,"BAND %d",bands[band_index]);
    tile(6,60,52,48,CARD,WHITE,"-");
    tile(60,60,120,48,CARD,MINT,buf);
    tile(182,60,52,48,CARD,WHITE,"+");
    if(count>0){
        const struct cell *c=&results[page];
        snprintf(buf,sizeof buf,"%d/%d   PCI %d",page+1,count,c->pci);
        line(112,24,MINT,buf);
        snprintf(buf,sizeof buf,"%.1f MHZ   B%d",c->khz/1000.,c->band);
        line(136,24,WHITE,buf);
        snprintf(buf,sizeof buf,"%.1f DB REL",c->signal_db);
        line(160,22,WHITE,buf);
        snprintf(buf,sizeof buf,"SNR %.1f DB",c->snr_db);
        line(182,22,WHITE,buf);
        const char *bw=c->nprb==50?"10":c->nprb==100?"20":c->nprb==75?"15":c->nprb==25?"5":c->nprb==15?"3":"1.4";
        snprintf(buf,sizeof buf,"%s MHZ / %d PORTS",bw,c->ports);
        line(204,22,WHITE,c->nprb?buf:"NO MIB");
        if(count>1) line(226,20,MINT,"TAP FOR NEXT CELL");
    }else if(count==0){
        line(115,35,MINT,"RECEIVER READY");
        snprintf(buf,sizeof buf,"XTAL %d PPB",correction);
        line(150,32,WHITE,buf);
        tile(6,194,228,54,CARD,MINT,"SCAN 2 + 66");
    }else if(count==-1){
        line(138,36,WHITE,stopped?"SCAN STOPPED":"NO CELLS FOUND");
    }
    if(count!=0 && stopped){
        line(244,22,AMBER,"STOPPED / PARTIAL");
    }else if(count!=0){
        snprintf(buf,sizeof buf,"PLL %u / SKIP %d",(unsigned)pll_count,missed);
        line(244,22,AMBER,buf);
    }
    tile(6,269,112,46,MINT,BG,"SCAN");
    tile(122,269,112,46,BLUE,WHITE,count>0?"DETAILS":"SELFTEST");
}
static bool info;
static int network;
static void details_view(void){
    const struct cell *c=&results[page];
    char b[48];
    info=true;
    line(54,266,WHITE,"");
    snprintf(b,sizeof b,"B%d / PCI %d",c->band,c->pci);
    line(55,30,MINT,b);
    snprintf(b,sizeof b,"%.1f MHZ / %d PORTS",c->khz/1000.,c->ports);
    line(86,26,WHITE,b);
    if(c->sib1 && c->si.nplmn>0){
        const struct sib1_info *s=&c->si;
        int m=network;
        snprintf(b,sizeof b,"PLMN %03d-%0*d",s->plmn[m].mcc,
                 s->plmn[m].mnc_digits==3?3:2,s->plmn[m].mnc);
        tile(6,115,228,40,CARD,MINT,b);
        snprintf(b,sizeof b,"TAC %u",s->tac);
        line(156,24,WHITE,b);
        snprintf(b,sizeof b,"CELL %u",s->cell_id);
        line(181,24,WHITE,b);
        line(206,24,s->barred?AMBER:MINT,s->barred?"CELL BARRED":"SIB1 DECODED");
        if(s->nplmn>1) line(233,26,MINT,"TAP PLMN TO CYCLE");
    }else{
        line(129,32,AMBER,"NO NETWORK ID");
        line(163,28,WHITE,!c->nprb?"NO MIB":c->nprb!=50?"NEEDS 10 MHZ":
             (c->ports!=2 && c->ports!=4)?"NEEDS 2 OR 4 PORTS":"NO VALID SIB1");
        line(202,28,MINT,"METER AVAILABLE");
    }
    tile(6,269,112,46,CARD,WHITE,"BACK");
    tile(122,269,112,46,MINT,BG,"METER");
}

void panel_meter_start(int khz,int pci){
    char b[40];
    if(taps) xQueueReset(taps);
    line(54,266,WHITE,"");
    line(55,30,MINT,"LIVE METER");
    snprintf(b,sizeof b,"%.1f MHZ  PCI %d",khz/1000.,pci);
    line(85,32,WHITE,b);
    line(130,36,WHITE,"SEARCHING");
    tile(6,269,228,46,AMBER,BG,"STOP");
}
void panel_meter_sample(const struct cell *c){
    char b[48];
    if(!c){
        line(120,140,AMBER,"SIGNAL LOST");
        return;
    }
    snprintf(b,sizeof b,"%.1f DB REL",c->signal_db);
    line(120,34,WHITE,b);
    snprintf(b,sizeof b,"SNR %.1f DB",c->snr_db);
    line(154,34,MINT,b);
    int width=c->snr_db>20?220:c->snr_db>0?(int)(11*c->snr_db):0;
    tile(10,195,width,12,MINT,MINT,"");
    tile(10+width,195,220-width,12,CARD,CARD,"");
    snprintf(b,sizeof b,"OFFSET %.0f HZ",c->cfo_hz);
    line(217,36,WHITE,b);
}
bool panel_meter_stop(void){
    Tap t;
    while(taps && xQueueReceive(taps,&t,0)==pdTRUE)
        if(t.y>=269) return true;
    return touch_fault;
}
void panel_meter_end(void){
    if(taps) xQueueReset(taps);
    info=false;
    home();
}

// Host-checked LTE reference signals, generated in memory only.
extern int srsran_zc_sequence_generate_lte(uint32_t,uint32_t,float,uint32_t,float _Complex *);
static int references(void){
    float _Complex base[24],z[24];
    int passed=0;
    for(int rb=1;rb<=2;rb++) for(int g=0;g<30;g++){
        if(srsran_zc_sequence_generate_lte(g,0,0,rb,base)) continue;
        for(int s=0;s<12;s++){
            float a=6.28318530718f*s/12;
            if(srsran_zc_sequence_generate_lte(g,0,a,rb,z)) continue;
            float _Complex dot=0;
            int k=0;
            for(;k<12*rb;k++){
                float _Complex want=base[k]*(cosf(a*k)+_Complex_I*sinf(a*k));
                if(!(fabsf(cabsf(z[k])-1)<0.0001f && cabsf(want-z[k])<0.0001f)) break;
                dot+=conjf(base[k])*z[k];
            }
            if(k==12*rb && (!s || cabsf(dot)<0.001f)) passed++;
        }
    }
    return passed;
}
static int test_n,test_bad,test_noise;
void panel_test_report(int n,int bad,int noise){
    test_n=n; test_bad=bad; test_noise=noise;
}
static void test_view(void){
    char buf[40];
    line(115,32,test_n && !test_bad && !test_noise?MINT:AMBER,
         !test_n?"TEST INCOMPLETE":test_bad||test_noise?"TEST FAILED":"TEST PASSED");
    snprintf(buf,sizeof buf,"%d/%d CORRECT",test_n-test_bad,test_n);
    line(150,30,WHITE,buf);
    snprintf(buf,sizeof buf,"%d FALSE / 10",test_noise);
    line(185,30,WHITE,buf);
    int good=references();
    snprintf(buf,sizeof buf,"UL MATH %d/720",good);
    line(215,28,good==720?MINT:AMBER,buf);
}
void panel_pll(void){atomic_fetch_add(&pll_count,1);}
bool panel_point(int khz,int done,int total,int n,int skipped){
    Tap t;
    while(taps && xQueueReceive(taps,&t,0)==pdTRUE){
        if(t.y>=269) stopped=true;
    }
    if(stopped) return false;
    int64_t now=esp_timer_get_time();
    int band=scan_band(khz);
    if(done==0 || active_band!=band || now-last_update>=350000){
        if(active_band!=band){
            char label[40];
            if(band) snprintf(label,sizeof label,"SCANNING BAND %d",band);
            else strcpy(label,"SCANNING LTE");
            line(62,38,MINT,label);
            active_band=band;
        }
        last_update=now;
        char buf[48];
        int pct=total>0?done*100/total:0;
        snprintf(buf,sizeof buf,"%.1f MHZ   %d%%",khz/1000.,pct);
        line(106,32,WHITE,buf);
        int w=220*pct/100;
        tile(10,144,w,9,MINT,MINT,"");
        tile(10+w,144,220-w,9,CARD,CARD,"");
        snprintf(buf,sizeof buf,"%d CELLS  %d S",n,(int)((now-started)/1000000));
        line(160,32,MINT,buf);
        snprintf(buf,sizeof buf,"PLL %u / SKIP %d",(unsigned)pll_count,skipped);
        line(200,32,AMBER,buf);
    }
    return true;
}
void panel_summary(int skips){missed=skips;}
void panel_begin(bool test, bool dual){
    info=false;
    active_band=-1;
    paired=dual;
    stopped=false; missed=0; pll_count=0; test_n=0;
    if(taps) xQueueReset(taps);
    line(54,266,WHITE,"");
    line(62,38,MINT,test?"TESTING DECODER":"SCANNING LTE");
    if(!test) tile(6,269,228,46,AMBER,BG,"STOP");
    started=esp_timer_get_time();
}
void panel_end(const struct cell *cells,int n,int ppb){
    correction=ppb;
    results=cells;
    count=n==0?-1:n;
    page=0;
    home();
    if(n==-2) test_view();

    if(taps) xQueueReset(taps);
}
int panel_poll(void){
    static int fault=-1;
    if(!ready || !lcd) return 0;
    if(fault!=(int)touch_fault){
        fault=touch_fault;
        if(fault) line(269,46,AMBER,"TOUCH OFFLINE");
        else {info=false; home();}
    }
    Tap t;
    if(!taps || xQueueReceive(taps,&t,0)!=pdTRUE) return 0;
    if(info){
        const struct cell *c=&results[page];
        if(t.y>=269 && t.y<315 && t.x<118){info=false; home();}
        else if(t.y>=269 && t.y<315 && t.x>=122){
            scan_lock(c->khz,c->pci,correction?3:CS_SHIFTS_WIDE);
        }else if(t.y>=115 && t.y<155 && c->sib1 && c->si.nplmn>1){
            network=(network+1)%c->si.nplmn;
            details_view();
        }
        return 0;
    }
    if(t.y>=60 && t.y<108 && (t.x<58 || t.x>=182)){
        if(paired) band_index=t.x<58?0:1;
        else band_index=(band_index+(t.x<58?7:1))%8;
        paired=false;
        count=0;
        home();
    }else if(count==0 && t.y>=194 && t.y<248 && t.x>=6 && t.x<234){
        return -2;
    }else if(t.y>=112 && t.y<246 && count>1){
        page=(page+1)%count;
        home();
    }else if(t.y>=269 && t.y<315){
        if(t.x>=6 && t.x<118) return paired?-2:bands[band_index];
        if(t.x>=122 && t.x<234){
            if(count<=0) return -1;
            network=0;
            details_view();
        }
    }
    return 0;
}
