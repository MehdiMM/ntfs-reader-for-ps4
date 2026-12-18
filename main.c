#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb/stb_truetype.h>
typedef uint32_t U;
typedef long long L;
typedef struct {char name[1024];int kind;L size;uint64_t ref;} Entry;
static Entry files[4096];
static L page[4096];static int pg,more;
static int local;static char detail[1100];
static int count,sel,mode,only,depth,progress;
static char path[64][1024],msg[160],preview[18][96],device[48]="USB 1";
static U frame[1080][1920];
static stbtt_fontinfo font;
static unsigned char ttf[2000000];
#define mint 0x62f5c5
#define ink 0x071723
#define white 0xf3f8ff
#define soft 0xb6cadd
static U mix(U a,U b,int t){
 return 0xff000000|((((a&0xff00ff)*(256-t)+(b&0xff00ff)*t)>>8)&0xff00ff)|((((a&0xff00)*(256-t)+(b&0xff00)*t)>>8)&0xff00);
}
void box(int x,int y,int w,int h,int r,U c){
 for(int i=0;i<h;i++){int v=i<r?r-i:i>=h-r?i-h+r+1:0;int d=v?r-(int)sqrt(r*r-v*v):0;
 for(int j=d;j<w-d;j++)frame[y+i][x+j]=c|0xff000000;}
}
void label(int x,int y,int sz,U color,const char *s,int end){
 float scale=stbtt_ScaleForPixelHeight(&font,sz*1.17f);
 while(*s){
 unsigned ch=(unsigned char)*s++;
 if(ch>=192){int n=ch<224?1:ch<240?2:3;ch&=127>>(n+1);while(n--&&(*s&192)==128)ch=(ch<<6)|(*s++&63);}
 int w,h,l,t,a;stbtt_GetCodepointHMetrics(&font,ch,&a,NULL);
 if(x+a*scale>end)break;
 unsigned char *b=stbtt_GetCodepointBitmap(&font,scale,scale,ch,&w,&h,&l,&t);
 for(int i=0;i<h;i++)for(int j=0;j<w;j++){
 int xx=x+l+j,yy=y+t+i;if((unsigned)xx<1920&&(unsigned)yy<1080)frame[yy][xx]=mix(frame[yy][xx],color,b[i*w+j]);}
 stbtt_FreeBitmap(b,NULL);x+=(int)(scale*a+.5);
 }}

static U sky[1080][1920];
static void aurora(void){
 static int ready;
 if(!ready){
  for(int x=0;x<1920;x++){
   double u=x/1920.,crest=145+96*cos(8*u+.3)+32*sin(15*u);
   double ray=.93+.035*cos(x*.21)+.024*sin(x*.67)+.04*cos(x*.055);
   for(int y=0;y<1080;y++){
    double d=(y-crest)/(y>crest?53.:150.);
    double e=(y-crest-76-88*sin(u*6))/(y>crest+76+88*sin(u*6)?72.:174.);
    double a=(y-1060+110*sin(u*6.2)) / 130.;
    U c=mix(0x081223,0x102642,(1080-y)/5);
    c=mix(c,0x8679ed,(int)(57*ray/(1+e*e)));
    c=mix(c,0x54f5d0,(int)((39-29*cos(7*u))*ray/(1+d*d)));
    sky[y][x]=mix(c,0x459fae,(int)(32/(1+a*a)));
   }
  }ready=1;
 }
 memcpy(frame,sky,sizeof sky);
}
static void mark(int x,int y,int scale){
 for(int i=0;i<3;i++){
  int h=(22+10*i)*scale,w=12*scale;
  for(int j=0;j<h;j++){
   double t=j+.5-h*.5;
   double d=fabs(t)-(h-w)*.5;
   int edge=d>0?(int)(w*.5-sqrt(w*w*.25-d*d)+.5):0;
   box(x+i*17*scale+(h-j)/5+edge,y+42*scale-h+j,w-2*edge,1,0,
       mix(0x94ffe0,0x559cff,(j*165/h+75-36*i)));
  }
 }
}
static void drive(int x,int y){
 for(int i=0;i<26;i++)box(x+8,y+24+i,280,156,38,mix(0x0c1a2c,0x172b42,i*9));
 box(x,y+24,296,156,34,0x7293b6);
 box(x+2,y+24,292,154,33,0x09172a);
 box(x,y,296,150,34,0xb3d6e8);
 for(int j=0;j<146;j++){
  int d=j<32?32-j:j>113?j-113:0;
  int off=32-(int)sqrt(1024-d*d);
  box(x+2+off,y+2+j,292-2*off,1,0,mix(0x425f82,0x1a324e,j*255/146));
 }
 mark(x+95,y+31,2);
 box(x+34,y+161,34,6,3,mint);box(x+205,y+156,52,16,8,0x436485);
 box(x+208,y+159,46,10,5,0x030a15);
}
void icon(int x,int y,int k,U c,U bg){
 if(!k){box(x,y+6,21,14,4,c);box(x,y+12,44,28,5,c);}
 else{box(x+4,y,35,44,5,c);box(x+10,y+7,23,4,1,bg);
 if(k==1){box(x+20,y+16,4,20,1,bg);box(x+12,y+24,20,4,1,bg);}
 else for(int i=0;i<3;i++)box(x+10,y+16+i*8,18,3,1,bg);}
}

// Distances use the same half-pixel origin for both the ring and its glyph.
static void key(int cx,int cy,char k){
 U color=k=='X'?0x91c3ff:k=='O'?0xff99a5:k=='S'?0xffa6de:mint;
 for(int y=-26;y<26;y++)for(int x=-26;x<26;x++){
  double u=x+.5,v=y+.5,a=fabs(u),b=fabs(v),r=sqrt(u*u+v*v);
  double dist;
  if(k=='X')dist=fmax(fabs(a-b)*.7071-1.95,(a+b)*.7071-13.6);
  else if(k=='S')dist=fabs(fmax(a,b)-10.0)-1.75;
  else if(k=='O')dist=fabs(r-11.0)-1.8;
  else dist=fabs(fmax(v-3.5,.8660254*a-.5*(v-3.5))-7.0)-1.65;
  U *p=&frame[cy+y][cx+x];
  if(r<25.5)*p=mix(*p,r<23.5?0x112036:0x435972,(int)(256*fmin(1,25.5-r)));
  if(dist<.5)*p=mix(*p,color,(int)(256*fmin(1,.5-dist)));
 }
}
void hint(int x,char *button,char *action){
 if(*button=='R'||*button=='L'){
  box(x-6,969,60,42,12,0x52667c);box(x-4,971,56,38,10,0x132339);
  label(x+10,998,22,white,*button=='R'?"R1":"L1",x+54);
 }else key(x+24,990,*button);
 label(x+66,999,24,white,action,1840);
}
char *sizeStr(L n){
 static char b[60];double f=n;int i=0;while(f>=1024&&i<4){i++;f/=1024;}
 snprintf(b,60,"%.2f %s",f,((char*[]){"B","KiB","MiB","GiB","TiB"})[i]);return b;
}
void render(){
 aurora();
 char b[120];Entry *e=files+sel;
 mark(99,71,1);
 label(163,110,40,white,"Port",350);box(273,79,2,30,0,0x57738b);label(301,104,23,soft,local?"PS4 browser":"NTFS browser",600);
 box(1616,65,204,60,30,0x133b42);box(1640,88,14,14,7,mint);label(1670,104,24,mint,"Read only",1810);
 box(100,157,1720,2,0,0x294155);
 label(100,250,51,white,depth?path[depth]:only?"Packages":local?"PS4  /":"All files",1000);
 snprintf(b,120,"%d / %d",count?sel+1:0,count);label(1060,248,26,soft,b,1220);
 int start=sel<6?0:sel-5;
 for(int i=start;i<count&&i<start+6;i++){
 Entry *f=files+i;int y=297+103*(i-start),active=i==sel;
 U bg=active?mint:0x14263d,fg=active?ink:white;
 box(100,y,1102,91,16,bg);icon(130,y+23,f->kind,active?ink:f->kind==1?mint:f->kind?soft:0x88baff,bg);
 label(204,y+56,30,fg,f->name,989);label(1020,y+54,22,active?ink:soft,f->kind==1?"Package":f->kind?"File":"Folder",1190);
 }
 if(!count){label(105,438,37,white,*device?"Nothing here":"Connect an NTFS drive",1170);
 label(105,500,26,soft,*device?"Go back or change the filter.":"Checking USB ports automatically…",1190);}
 box(1252,206,568,699,28,0x425b76);box(1254,208,564,695,26,0x142941);drive(1388,285);
 label(1300,560,39,white,*device?device:"No drive",1810);
 label(1300,616,25,mint,local?"Internal    /    Read only":*device?"NTFS    /    Read only":"Waiting for USB",1800);
 box(1300,661,468,2,0,0x35526a);
 label(1300,726,22,soft,count?"SELECTION":"STATUS",1800);
 label(1300,783,28,white,count?e->name:"No files selected",1770);
 label(1300,844,25,soft,!count?"":!e->kind?"Open folder":e->size>=0?sizeStr(e->size):"Size unavailable",1770);
 box(100,938,1720,2,0,0x294155);
 hint(100,"X",count&&e->kind==1?"Review install":count&&e->kind?"Preview":"Open");hint(430,"O",depth?"Back":"Exit");hint(680,"S",only?"Show all":"Packages only");hint(1030,"T",local?"Refresh":"Rescan");hint(1320,"L",local?"USB":"PS4 storage");if(!local)hint(1600,"R","Next USB");
 if(mode){
 for(int i=0;i<1080;i++)for(int j=0;j<1920;j++)frame[i][j]=mix(frame[i][j],0x030916,190);
 if(mode==4){box(220,93,1480,894,32,0x182f46);label(285,177,36,mint,e->name,1630);for(int i=0;i<18;i++)label(285,245+i*37,25,white,preview[i],1635);snprintf(b,120,"Page %d    /    %s%sO   Close",pg+1,pg?"Left   Previous     ":"",more?"Right   Next     ":"");label(285,940,23,soft,b,1570);return;}
 box(425,295,1070,490,30,0x1c354e);
 label(490,389,45,white,mode==1?"Install package?":mode==2?"Copying package":"Port",1440);
 label(490,473,31,mint,mode==3?msg:e->name,1430);
 if(mode==2){box(490,565,940,15,7,ink);box(490,565,progress*940/100,15,0,mint);snprintf(b,120,"%d%%    /    Keep the drive connected",progress);label(490,670,26,white,b,1440);}
 else if(mode==1){snprintf(b,120,local?"%s   /   Install directly from PS4 storage.":"%s  copy to console storage, plus installation space.",sizeStr(e->size));label(490,546,25,soft,b,1440);label(490,590,25,soft,local?"Only install packages you trust.":"Only install packages you trust. Your USB stays read only.",1440);
 box(490,648,326,78,15,mint);key(587,687,'X');label(632,698,28,ink,"Install",812);key(894,687,'O');label(940,698,27,white,"Cancel",1280);}
 else {label(490,552,24,soft,detail,1430);key(515,680,'O');label(560,689,29,white,"Close",1200);}
 }}
void initfont(char *f){FILE *fp=fopen(f,"rb");if(!fp)exit(1);fread(ttf,1,sizeof ttf,fp);fclose(fp);if(!stbtt_InitFont(&font,ttf,0))exit(2);}
#ifdef DEMO
int main(){
 initfont("font.ttf");
 aurora();mark(106,91,6);
 box(90,380,332,58,29,0xcfecff);box(103,392,306,34,17,0x0c1f37);
 box(130,404,58,10,5,mint);box(313,404,66,10,5,0x627fa1);
 FILE *ic=fopen("app.raw","wb");for(int y=0;y<512;y++)fwrite(frame[y],4,512,ic);fclose(ic);
 char *list[]={"Archive","Documents","Homebrew","Atlas Media.pkg","Orbit Notes.pkg","Readme.txt"};
 count=6;sel=3;
 for(int i=0;i<count;i++){strcpy(files[i].name,list[i]);files[i].kind=i<3?0:i<5?1:2;files[i].size=158859264;}
 for(int shot=0;shot<5;shot++){mode=shot%3;if(shot>=3){local=1;depth=1;strcpy(path[1],"data");strcpy(device,"PS4 storage");strcpy(files[3].name,"Port-00.pkg");}progress=63;render();char name[20];sprintf(name,"%d.raw",shot);FILE *out=fopen(name,"wb");fwrite(frame,1,sizeof frame,out);fclose(out);}
 return 0;}
#else
#include "console.h"
#endif


