#include "main.h"
#include "macropad.h"
#include <stdio.h>
#include <string.h>
extern I2C_HandleTypeDef hi2c2;
extern UART_HandleTypeDef huart2;
/* 1 = SH1106, 0 = SSD1306 */
#define OLED_SH1106 1
static uint16_t addr;
static uint8_t fb[1024];
static GPIO_TypeDef *const ports[]={GPIOA,GPIOB,GPIOC,GPIOC};
static const uint16_t pins[]={GPIO_PIN_4,GPIO_PIN_0,GPIO_PIN_1,GPIO_PIN_0};
static const char *const names[]={"YOUTUBE","LINE","GOOGLE","EXPLORER"};
static uint8_t raw[4]={1,1,1,1}, stable[4]={1,1,1,1};
static uint32_t changed[4], deadline;
static int active=-1, state=0;
static char rx[32]; static unsigned len;
static void cmd(uint8_t c){uint8_t b[]={0,c}; if(addr) HAL_I2C_Master_Transmit(&hi2c2,addr,b,2,20);}
static void flush(void){if(!addr)return; for(int p=0;p<8;p++){cmd(0xB0+p);cmd(OLED_SH1106?2:0);cmd(0x10);uint8_t b[129];b[0]=0x40;memcpy(b+1,fb+p*128,128);HAL_I2C_Master_Transmit(&hi2c2,addr,b,129,40);}}
static void pixel(int x,int y){if(x>=0&&x<128&&y>=0&&y<64)fb[x+(y/8)*128]|=1u<<(y%8);}
static void line(int x,int y,int X,int Y){int dx=X>x?X-x:x-X,dy=Y>y?Y-y:y-Y,sx=x<X?1:-1,sy=y<Y?1:-1,e=dx-dy;for(;;){pixel(x,y);if(x==X&&y==Y)break;int a=2*e;if(a>-dy){e-=dy;x+=sx;}if(a<dx){e+=dx;y+=sy;}}}
static void rect(int x,int y,int w,int h){line(x,y,x+w,y);line(x,y+h,x+w,y+h);line(x,y,x,y+h);line(x+w,y,x+w,y+h);}
static const uint8_t font[26][5]={
{0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},{0x3e,0x41,0x41,0x41,0x22},{0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},{0x7f,9,9,9,1},{0x3e,0x41,0x49,0x49,0x7a},{0x7f,8,8,8,0x7f},{0,0x41,0x7f,0x41,0},{0x20,0x40,0x41,0x3f,1},{0x7f,8,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},{0x7f,2,0x0c,2,0x7f},{0x7f,4,8,0x10,0x7f},{0x3e,0x41,0x41,0x41,0x3e},{0x7f,9,9,9,6},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,9,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{1,1,0x7f,1,1},{0x3f,0x40,0x40,0x40,0x3f},{0x1f,0x20,0x40,0x20,0x1f},{0x7f,0x20,0x18,0x20,0x7f},{0x63,0x14,8,0x14,0x63},{3,4,0x78,4,3},{0x61,0x51,0x49,0x45,0x43}};
static void text(int x,int y,const char *s,int scale){for(;*s;s++,x+=6*scale){if(*s<'A'||*s>'Z')continue;for(int c=0;c<5;c++)for(int r=0;r<7;r++)if(font[*s-'A'][c]&(1<<r))for(int a=0;a<scale;a++)for(int b=0;b<scale;b++)pixel(x+c*scale+a,y+r*scale+b);}}
static void icon(int n){if(n==0){rect(3,19,32,22);for(int i=0;i<=10;i++)line(15+i,23+i/2,15+i,37-i/2);}else if(n==1){rect(3,17,32,24);line(10,41,10,48);line(10,48,19,41);text(8,25,"LINE",1);}else if(n==2){text(7,15,"G",4);}else{line(3,20,15,20);line(15,20,20,25);line(20,25,35,25);line(35,25,35,45);line(35,45,3,45);line(3,45,3,20);}}
static void show(int n,const char *status){memset(fb,0,sizeof fb);if(n<0){text(16,9,"MACROPAD",2);line(0,29,127,29);text(10,42,"PRESS A KEY",1);}else{icon(n);text(43,15,names[n],1);text(43,34,status,strlen(status)>6?1:2);}flush();}
void MacroPad_Init(void){HAL_Delay(100);if(HAL_I2C_IsDeviceReady(&hi2c2,0x3c<<1,2,30)==HAL_OK)addr=0x3c<<1;else if(HAL_I2C_IsDeviceReady(&hi2c2,0x3d<<1,2,30)==HAL_OK)addr=0x3d<<1;
if(addr){cmd(0xae);cmd(0xd5);cmd(0x80);cmd(0xa8);cmd(0x3f);cmd(0xd3);cmd(0);cmd(0x40);
#if OLED_SH1106
cmd(0xad);cmd(0x8b);
#else
cmd(0x8d);cmd(0x14);cmd(0x20);cmd(2);
#endif
cmd(0xa1);cmd(0xc8);cmd(0xda);cmd(0x12);cmd(0x81);cmd(0x7f);cmd(0xd9);cmd(0x22);cmd(0xdb);cmd(0x35);cmd(0xa4);cmd(0xa6);cmd(0xaf);}show(-1,"");}
void MacroPad_Task(void){uint8_t ch;while(HAL_UART_Receive(&huart2,&ch,1,1)==HAL_OK){if(ch=='\n'){rx[len]=0;int n; if(state==1){if(sscanf(rx,"OK %d",&n)==1&&n==active+1){state=2;show(active,"OK");deadline=HAL_GetTick()+2000;}else if(sscanf(rx,"ERR %d",&n)==1&&n==active+1){state=2;show(active,"ERROR");deadline=HAL_GetTick()+2000;}}len=0;}else if(ch!='\r'){if(len<sizeof(rx)-1)rx[len++]=ch;else len=0;}}
uint32_t now=HAL_GetTick();if(state&&((int32_t)(now-deadline)>=0)){if(state==1){state=2;show(active,"NO PC");deadline=HAL_GetTick()+2000;}else{state=0;active=-1;show(-1,"");}}
for(int i=0;i<4;i++){uint8_t v=HAL_GPIO_ReadPin(ports[i],pins[i]);if(v!=raw[i]){raw[i]=v;changed[i]=now;}if(v!=stable[i]&&now-changed[i]>=30){stable[i]=v;if(!v&&state!=1){char msg[16];int size=snprintf(msg,sizeof msg,"BTN %d\n",i+1);active=i;state=1;show(i,"SENDING");HAL_UART_Transmit(&huart2,(uint8_t*)msg,size,100);deadline=HAL_GetTick()+1500;}}}}
