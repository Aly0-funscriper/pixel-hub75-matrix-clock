#include "ui.h"
#include "logic.h"
#include "font.h"
#include <stdio.h>
#include <math.h>

const char* uiPairingLabel(bool enabled){return enabled?"配网 开":"配网 关";}

static inline uint16_t rgb565(uint8_t r,uint8_t g,uint8_t b){
 return (uint16_t)(((r&0xf8)<<8)|((g&0xfc)<<3)|(b>>3));
}
static inline uint16_t mix565(uint16_t a,uint16_t b,float t){
 if(t<=0.f)return a;
 if(t>=1.f)return b;
 int ar=((a>>11)&31)*255/31,ag=((a>>5)&63)*255/63,ab=(a&31)*255/31;
 int br=((b>>11)&31)*255/31,bg=((b>>5)&63)*255/63,bb=(b&31)*255/31;
 return rgb565((uint8_t)(ar+(br-ar)*t),(uint8_t)(ag+(bg-ag)*t),(uint8_t)(ab+(bb-ab)*t));
}
static inline void hline(GFXcanvas16& c,int x,int y,int w,uint16_t col){c.fillRect(x,y,w,1,col);}
static inline void vline(GFXcanvas16& c,int x,int y,int h,uint16_t col){c.fillRect(x,y,1,h,col);}
static void roundRectFill(GFXcanvas16& c,int x,int y,int w,int h,uint16_t col){
 if(w<=2||h<=2){c.fillRect(x,y,w,h,col);return;}
 c.fillRect(x+1,y,w-2,h,col);
 c.fillRect(x,y+1,w,h-2,col);
}

static uint32_t codepoint(const char*&p){
 uint8_t a=*p++;if(a<128)return a;int n=a>=240?3:a>=224?2:1;uint32_t c=a&((1<<(6-n))-1);
 while(n--&&*p){uint8_t b=*p;if((b&192)!=128)break;c=(c<<6)|(b&63);p++;}return c;
}
void uiText(GFXcanvas16&c,const char*s,int x,int y,uint16_t color){
 while(*s){uint32_t cp=codepoint(s);const PixelGlyph*g=nullptr;
  for(const auto&v:PIXEL_FONT)if(v.cp==cp){g=&v;break;}
  if(!g){c.drawRect(x,y+1,5,6,color);x+=6;continue;}
  for(int r=0;r<8;r++)for(int k=0;k<8;k++)if(g->rows[r]&(1<<k))c.drawPixel(x+k,y+r,color);
  x+=g->advance;
 }
}

static void drawMenuIcon(GFXcanvas16& c,int item,int x,int y,bool active,uint32_t ms){
 int frame=(ms/260)%4;
 if(item==0){
  // Face: cute colorful smiley watchface
  uint16_t rim=active?rgb565(255,212,72):rgb565(175,145,58);
  uint16_t face=active?rgb565(255,250,235):rgb565(190,195,210);
  uint16_t eye=rgb565(35,38,58);
  uint16_t blush=active?rgb565(255,130,150):rgb565(175,95,110);
  roundRectFill(c,x,y,8,8,rim);
  c.fillRect(x+1,y+1,6,6,face);
  bool blink=active&&((ms/220)%9==0);
  if(blink){
   hline(c,x+2,y+3,2,eye);hline(c,x+5,y+3,2,eye);
  }else{
   c.drawPixel(x+2,y+2,eye);c.drawPixel(x+5,y+2,eye);
   c.drawPixel(x+2,y+3,eye);c.drawPixel(x+5,y+3,eye);
  }
  c.drawPixel(x+1,y+4,blush);c.drawPixel(x+6,y+4,blush);
  hline(c,x+3,y+5,2,eye);
 }else if(item==1){
  // Calendar: red-top tear-off desk calendar with silver rings
  int peel=(active&&frame>=2)?1:0;
  c.fillRect(x+1,y+1,6,2,active?rgb565(255,88,118):rgb565(175,65,88));
  c.drawPixel(x+2,y,rgb565(225,235,250));
  c.drawPixel(x+5,y,rgb565(225,235,250));
  c.fillRect(x+1,y+3,6,5,active?rgb565(252,248,242):rgb565(180,185,200));
  c.drawPixel(x+2,y+4,rgb565(75,85,110));
  c.drawPixel(x+4,y+4,rgb565(255,90,115));
  c.drawPixel(x+5,y+4,rgb565(75,85,110));
  c.drawPixel(x+2,y+6,rgb565(75,85,110));
  c.drawPixel(x+4,y+6,rgb565(75,85,110));
  if(peel){
   c.drawPixel(x+6,y+7,rgb565(25,28,50));
   c.drawPixel(x+5,y+6,rgb565(220,205,190));
  }
 }else if(item==2){
  // Weather: sun peeking behind fluffy drifting pixel cloud
  int drift=(active&&(frame==1||frame==2))?1:0;
  uint16_t sun=active?rgb565(255,216,64):rgb565(185,152,55);
  uint16_t cld=active?rgb565(238,248,255):rgb565(175,190,210);
  uint16_t shd=active?rgb565(155,200,235):rgb565(115,135,160);
  c.fillRect(x+4,y+1,3,3,sun);
  if(active&&(frame%2==0)){c.drawPixel(x+5,y,sun);c.drawPixel(x+7,y+2,sun);}
  c.fillRect(x+1+drift,y+4,5,3,cld);
  hline(c,x+2+drift,y+3,3,cld);
  c.drawPixel(x+drift,y+5,cld);c.drawPixel(x+6+drift,y+5,cld);
  hline(c,x+1+drift,y+6,5,shd);
 }else if(item==3){
  // Alarm: cute twin-bell retro alarm clock that jiggles when active
  int dx=(active&&((ms/110)%6<3))?(((ms/110)%2)?1:-1):0;
  uint16_t bell=active?rgb565(255,180,55):rgb565(175,125,52);
  uint16_t rim=active?rgb565(255,130,60):rgb565(165,92,55);
  uint16_t face=active?rgb565(255,250,235):rgb565(185,190,205);
  c.fillRect(x+dx,y,2,2,bell);c.fillRect(x+6+dx,y,2,2,bell);
  c.fillRect(x+2,y+1,4,6,rim);c.fillRect(x+1,y+2,6,4,rim);
  c.fillRect(x+2,y+2,4,4,face);
  c.drawPixel(x+3,y+3,rgb565(40,42,60));
  c.drawPixel(x+3,y+2,rgb565(220,65,65));
  c.drawPixel(x+4,y+3,rgb565(40,42,60));
  c.drawPixel(x+1,y+7,bell);c.drawPixel(x+6,y+7,bell);
 }else if(item==4){
  // Network: animated glowing Wi-Fi waves
  uint16_t hi=rgb565(80,240,255),mid=rgb565(55,175,215),lo=rgb565(48,88,120);
  uint16_t c3=(!active)?mid:(frame==2||frame==3)?hi:lo;
  uint16_t c2=(!active)?mid:(frame>=1)?hi:lo;
  hline(c,x+1,y+1,6,c3);c.drawPixel(x,y+2,c3);c.drawPixel(x+7,y+2,c3);
  hline(c,x+2,y+3,4,c2);c.drawPixel(x+1,y+4,c2);c.drawPixel(x+6,y+4,c2);
  c.fillRect(x+3,y+5,2,2,hi);
 }else{
  // Settings: cute sparkling pixel gear
  uint16_t body=active?rgb565(200,150,255):rgb565(135,115,175);
  uint16_t shine=active?rgb565(250,235,255):rgb565(175,160,205);
  uint16_t core=rgb565(24,20,46);
  c.fillRect(x+2,y+2,4,4,body);
  hline(c,x+3,y+1,2,body);hline(c,x+3,y+6,2,body);
  vline(c,x+1,y+3,2,body);vline(c,x+6,y+3,2,body);
  c.drawPixel(x+1,y+1,body);c.drawPixel(x+6,y+1,body);
  c.drawPixel(x+1,y+6,body);c.drawPixel(x+6,y+6,body);
  c.fillRect(x+3,y+3,2,2,core);
  if(active){
   const int sx[4]={2,5,5,2},sy[4]={2,2,5,5};
   c.drawPixel(x+sx[frame],y+sy[frame],shine);
  }
 }
}

void uiMenu(GFXcanvas16&c,int selected,uint32_t ms){
 // Deep midnight indigo-violet gradient background
 for(int y=0;y<64;y++){
  float t=y/63.f;
  hline(c,0,y,64,rgb565((uint8_t)(10+t*12),(uint8_t)(12+t*8),(uint8_t)(30+t*18)));
 }
 static const uint8_t stars[8][2]={{58,14},{4,24},{60,34},{3,46},{59,49},{46,18},{52,41},{42,52}};
 for(int i=0;i<8;i++){
  float tw=0.5f+0.5f*sinf(ms*0.004f+i*1.7f);
  if(tw>0.55f){
   uint8_t v=(uint8_t)(70+tw*110);
   c.drawPixel(stars[i][0],stars[i][1],rgb565(v,v,(uint8_t)(v+35)));
  }
 }

 const uint16_t accent[6]={
  rgb565(255,212,72),  // 表盘 - warm gold
  rgb565(255,107,139), // 日历 - sakura coral
  rgb565(92,218,255),  // 天气 - sky blue
  rgb565(255,165,64),  // 闹钟 - amber orange
  rgb565(75,232,190),  // 联网 - mint cyan
  rgb565(196,140,255)  // 设置 - lavender
 };
 const uint16_t cardBg[6]={
  rgb565(46,38,24),
  rgb565(50,24,38),
  rgb565(20,40,56),
  rgb565(48,32,22),
  rgb565(20,44,44),
  rgb565(38,26,56)
 };
 const char* labels[6]={"表盘","日历","天气","闹钟","联网","设置"};
 if(selected<0)selected=0;
 if(selected>=6)selected=5;

 // Header bar (y=0..10) with cute blinking pixel cat mascot + 6 indicator dots
 c.fillRect(0,0,64,10,rgb565(20,24,52));
 hline(c,0,10,64,mix565(rgb565(40,55,105),accent[selected],0.55f));
 uint16_t catFur=rgb565(255,186,96),catEar=rgb565(255,128,140),catEye=rgb565(28,24,42);
 c.drawPixel(3,1,catFur);c.drawPixel(7,1,catFur);
 c.fillRect(2,2,7,5,catFur);
 c.drawPixel(3,2,catEar);c.drawPixel(7,2,catEar);
 c.fillRect(3,7,5,1,catFur);
 bool catBlink=((ms/180)%18==0);
 if(catBlink){
  hline(c,3,4,2,catEye);hline(c,6,4,2,catEye);
 }else{
  c.drawPixel(4,4,catEye);c.drawPixel(6,4,catEye);
 }
 c.drawPixel(5,5,rgb565(255,118,136));
 uiText(c,"菜单",12,1,rgb565(255,244,225));
 for(int i=0;i<6;i++){
  int dx=38+i*4;
  if(i==selected)c.fillRect(dx,3,3,3,accent[i]);
  else c.drawPixel(dx+1,4,rgb565(75,85,125));
 }

 // Visible 4 menu items (y=13..52, step=10)
 int start=selected>=3?selected-2:0;
 if(start>2)start=2;
 int arrowBounce=((ms/220)%4==1)?1:(((ms/220)%4==3)?-1:0);
 for(int row=0;row<4&&start+row<6;row++){
  int item=start+row;
  int y=13+row*10;
  bool active=(item==selected);
  if(active){
   roundRectFill(c,2,y-1,60,10,cardBg[item]);
   hline(c,4,y-1,56,mix565(cardBg[item],accent[item],0.35f));
   vline(c,2,y,8,accent[item]);
   vline(c,3,y,8,mix565(cardBg[item],accent[item],0.65f));
  }
  drawMenuIcon(c,item,6,y,active,ms);
  uiText(c,labels[item],18,y,active?rgb565(255,255,255):rgb565(155,168,200));
  if(active){
   int ax=55+arrowBounce;
   c.drawPixel(ax,y+2,accent[item]);
   c.drawPixel(ax+1,y+3,accent[item]);
   c.drawPixel(ax,y+4,accent[item]);
   c.drawPixel(ax,y+3,rgb565(255,255,255));
  }
 }

 // Bottom console-style keycap footer (y=55..63)
 c.fillRect(0,55,64,9,rgb565(12,14,30));
 hline(c,0,54,64,rgb565(32,38,68));
 roundRectFill(c,2,56,7,7,rgb565(245,190,55));
 vline(c,4,57,5,rgb565(20,18,30));vline(c,6,57,5,rgb565(20,18,30));
 c.drawPixel(5,57,rgb565(20,18,30));c.drawPixel(5,59,rgb565(20,18,30));
 uiText(c,"确认",11,56,rgb565(225,220,200));
 roundRectFill(c,34,56,7,7,rgb565(65,205,235));
 vline(c,36,57,5,rgb565(16,24,36));
 c.drawPixel(37,57,rgb565(16,24,36));c.drawPixel(38,58,rgb565(16,24,36));
 c.drawPixel(37,59,rgb565(16,24,36));c.drawPixel(38,60,rgb565(16,24,36));
 c.drawPixel(37,61,rgb565(16,24,36));
 uiText(c,"返回",43,56,rgb565(180,215,235));
}

void uiPanelTest(GFXcanvas16&c,unsigned page,uint32_t ms){
 c.fillScreen(0);
 if(page%3==0){
  const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff};
  const char* labels[]={"R","G","B","W"};
  for(int i=0;i<4;i++){c.fillRect(0,i*16,64,16,colors[i]);uiText(c,labels[i],28,i*16+4,0);}
 }else if(page%3==1){
  for(int y=0;y<64;y+=8)for(int x=0;x<64;x+=8)c.fillRect(x,y,8,8,((x+y)/8)%2?0x39e7:0);
  c.drawRect(0,0,64,64,0xffff);c.drawRect(16,16,32,32,0x07ff);c.drawRect(24,24,16,16,0xf800);
  uiText(c,"64x64",19,4,0xffe0);uiText(c,"8px",24,53,0xffe0);
 }else{
  c.drawRect(0,0,64,64,0xffff);
  unsigned row=(ms/180)%64;c.fillRect(0,row,64,1,0x07e0);c.fillRect(row,0,1,64,0xf800);
  uiText(c,"SCAN",21,27,0xffff);
 }
}

static const uint16_t NUM[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
static void digit(GFXcanvas16&c,int n,int x,int y,uint16_t color){
 for(int r=0;r<5;r++)for(int k=0;k<3;k++)if(NUM[n]&(1<<(14-r*3-k)))c.drawPixel(x+k,y+r,color);
}
static void drawSmallNumber(GFXcanvas16& c,int val,int x,int y,uint16_t col){
 if(val<0){hline(c,x,y+2,3,col);x+=4;val=-val;}
 if(val>=100){digit(c,(val/100)%10,x,y,col);x+=4;}
 if(val>=10){digit(c,(val/10)%10,x,y,col);x+=4;}
 digit(c,val%10,x,y,col);
}
static void drawBigNumber(GFXcanvas16& c,int val,int x,int y,uint16_t col,uint16_t shd){
 auto drawBigDigit=[&](int d,int px,int py,uint16_t cl){
  for(int r=0;r<5;r++)for(int k=0;k<3;k++)if(NUM[d]&(1<<(14-r*3-k)))c.fillRect(px+k*2,py+r*2,2,2,cl);
 };
 int cx=x;
 if(val<0){
  c.fillRect(cx+1,y+5,5,2,shd);c.fillRect(cx,y+4,5,2,col);
  cx+=7;val=-val;
 }
 if(val>=10){
  drawBigDigit((val/10)%10,cx+1,y+1,shd);drawBigDigit((val/10)%10,cx,y,col);
  cx+=8;
 }
 drawBigDigit(val%10,cx+1,y+1,shd);drawBigDigit(val%10,cx,y,col);
 cx+=7;
 // Degree symbol
 c.drawRect(cx+1,y+1,3,3,shd);
 c.drawRect(cx,y,3,3,col);
}

static bool isHoliday(int month,int day){
 return (month==1&&day==1)||(month==2&&day==14)||(month==5&&day==1)||
        (month==6&&day==1)||(month==10&&day==1)||(month==12&&day==25);
}
static void drawSeasonBadge(GFXcanvas16& c,int season,int x,int y,uint32_t ms){
 bool pulse=((ms/450)%2)==0;
 if(season==0){
  uint16_t p1=rgb565(255,188,215),p2=rgb565(255,225,238),mid=rgb565(255,235,110);
  c.drawPixel(x+2,y,pulse?p2:p1);
  c.drawPixel(x,y+1,p1);c.drawPixel(x+4,y+1,p1);
  c.drawPixel(x+1,y+1,p2);c.drawPixel(x+3,y+1,p2);
  c.drawPixel(x+1,y+2,p1);c.drawPixel(x+2,y+2,mid);c.drawPixel(x+3,y+2,p1);
  c.drawPixel(x+1,y+3,p2);c.drawPixel(x+3,y+3,p2);
  c.drawPixel(x+1,y+4,p1);c.drawPixel(x+3,y+4,p1);
 }else if(season==1){
  uint16_t sun=rgb565(255,225,72),ray=pulse?rgb565(255,245,170):rgb565(255,175,65);
  c.fillRect(x+1,y+1,3,3,sun);
  c.drawPixel(x+2,y+2,rgb565(255,250,210));
  if(pulse){
   c.drawPixel(x+2,y,ray);c.drawPixel(x+2,y+4,ray);
   c.drawPixel(x,y+2,ray);c.drawPixel(x+4,y+2,ray);
  }else{
   c.drawPixel(x,y,ray);c.drawPixel(x+4,y,ray);
   c.drawPixel(x,y+4,ray);c.drawPixel(x+4,y+4,ray);
  }
 }else if(season==2){
  uint16_t leaf=rgb565(255,115,48),tip=rgb565(255,205,72);
  c.drawPixel(x+2,y,tip);
  c.drawPixel(x,y+1,tip);c.drawPixel(x+2,y+1,leaf);c.drawPixel(x+4,y+1,tip);
  c.fillRect(x+1,y+2,3,2,leaf);
  c.drawPixel(x+2,y+4,rgb565(175,90,40));
 }else{
  uint16_t ice=rgb565(215,245,255),core=pulse?rgb565(255,255,255):rgb565(135,210,255);
  vline(c,x+2,y,5,ice);hline(c,x,y+2,5,ice);
  c.drawPixel(x+1,y+1,core);c.drawPixel(x+3,y+1,core);
  c.drawPixel(x+1,y+3,core);c.drawPixel(x+3,y+3,core);
  c.drawPixel(x+2,y+2,rgb565(255,255,255));
 }
}

void uiCalendar(GFXcanvas16&c,int year,int month,const tm&t,bool valid,uint32_t ms){
 int season=(month>=3&&month<=5)?0:(month>=6&&month<=8)?1:(month>=9&&month<=11)?2:3;
 const uint16_t hdrTop[4]={rgb565(218,78,125),rgb565(32,124,218),rgb565(215,102,38),rgb565(42,92,175)};
 const uint16_t hdrBot[4]={rgb565(168,48,92),rgb565(22,84,165),rgb565(162,64,22),rgb565(26,56,122)};
 const uint16_t accent[4]={rgb565(255,165,200),rgb565(105,220,255),rgb565(255,195,88),rgb565(165,228,255)};

 c.fillScreen(rgb565(14,17,28));
 c.fillRect(46,20,9,44,rgb565(16,24,38));
 c.fillRect(55,20,9,44,rgb565(28,18,28));

 for(int y=1;y<=10;y++){
  hline(c,0,y,64,mix565(hdrTop[season],hdrBot[season],(y-1)/9.f));
 }
 hline(c,0,0,64,rgb565(10,12,22));
 for(int r=0;r<4;r++){
  int rx=11+r*14;
  hline(c,rx,0,2,rgb565(235,242,255));
  hline(c,rx,1,2,rgb565(190,205,228));
  c.drawPixel(rx,2,rgb565(35,30,45));c.drawPixel(rx+1,2,rgb565(35,30,45));
 }

 uint16_t navCol=((ms/550)%2)?rgb565(255,248,225):accent[season];
 c.drawPixel(3,6,navCol);c.drawPixel(4,5,navCol);c.drawPixel(4,7,navCol);
 int yDigits[4]={(year/1000)%10,(year/100)%10,(year/10)%10,year%10};
 for(int i=0;i<4;i++)digit(c,yDigits[i],8+i*4,4,rgb565(255,252,244));
 c.drawPixel(25,8,accent[season]);
 digit(c,(month/10)%10,28,4,rgb565(255,242,175));
 digit(c,month%10,32,4,rgb565(255,242,175));
 c.drawPixel(38,6,navCol);c.drawPixel(37,5,navCol);c.drawPixel(37,7,navCol);
 drawSeasonBadge(c,season,55,4,ms);

 c.fillRect(0,11,64,9,rgb565(22,26,42));
 hline(c,0,20,64,rgb565(36,44,68));
 const char* days[]={"一","二","三","四","五","六","日"};
 for(int d=0;d<7;d++){
  uint16_t col=(d==5)?rgb565(98,205,255):(d==6)?rgb565(255,118,132):rgb565(198,208,228);
  uiText(c,days[d],d*9+1,12,col);
 }

 int start=clockcore::mondayWeekday(year,month,1);
 int count=clockcore::monthDays(year,month);
 float breathe=0.5f+0.5f*sinf(ms*0.005f);
 for(int day=1;day<=count;day++){
  int cell=start+day-1;
  int colIdx=cell%7,rowIdx=cell/7;
  int x=colIdx*9+1,y=22+rowIdx*6;
  bool today=valid&&year==t.tm_year+1900&&month==t.tm_mon+1&&day==t.tm_mday;
  if(today){
   uint16_t todayFill=mix565(rgb565(255,180,35),rgb565(255,222,90),breathe);
   roundRectFill(c,x-1,y-1,9,7,todayFill);
  }
  uint16_t numCol=today?rgb565(20,16,28)
                 :(colIdx==5)?rgb565(118,215,255)
                 :(colIdx==6)?rgb565(255,132,144)
                 :rgb565(228,234,245);
  if(day>=10){
   digit(c,day/10,x,y,numCol);
   digit(c,day%10,x+4,y,numCol);
  }else{
   digit(c,day,x+2,y,numCol);
  }
  if(isHoliday(month,day)&&!today){
   uint16_t starCol=((ms/320+day)%2)?rgb565(255,220,75):rgb565(255,95,120);
   c.drawPixel(x+7,y-1,starCol);
  }
 }

 if(start+count<=35){
  c.fillRect(0,55,64,9,rgb565(12,16,28));
  hline(c,0,55,64,rgb565(30,38,60));
  uint16_t ground=(season==0)?rgb565(58,125,78):(season==1)?rgb565(38,118,165):(season==2)?rgb565(138,88,42):rgb565(155,195,225);
  hline(c,0,63,64,ground);
  for(int i=0;i<4;i++){
   int px=(int)((ms/90+i*17)%64);
   int py=56+((i*3+(ms/260))%6);
   c.drawPixel(px,py,accent[season]);
  }
  int cycle=(int)((ms/120)%96);
  bool goRight=(cycle<48);
  int cx=goRight?(6+cycle):(6+95-cycle);
  bool step=((ms/220)%2)==0;
  uint16_t fur=rgb565(255,176,78),stripe=rgb565(210,112,38),eye=rgb565(25,20,32);
  c.fillRect(cx+1,59,5,3,fur);
  c.drawPixel(cx+2,59,stripe);c.drawPixel(cx+4,59,stripe);
  if(goRight){
   c.fillRect(cx+5,57,3,3,fur);
   c.drawPixel(cx+5,56,fur);c.drawPixel(cx+7,56,fur);
   c.drawPixel(cx+7,58,eye);
   c.drawPixel(cx,step?58:59,fur);
  }else{
   c.fillRect(cx,57,3,3,fur);
   c.drawPixel(cx,56,fur);c.drawPixel(cx+2,56,fur);
   c.drawPixel(cx,58,eye);
   c.drawPixel(cx+6,step?58:59,fur);
  }
  c.drawPixel(cx+(step?2:1),62,fur);
  c.drawPixel(cx+(step?5:4),62,fur);
 }
}

static void blendPix(GFXcanvas16& c,int x,int y,uint16_t col,float a){
 if(x<0||x>=64||y<0||y>=64||a<=0.f)return;
 uint16_t* b=c.getBuffer();
 b[y*64+x]=mix565(b[y*64+x],col,a);
}
static void drawCloudSoft(GFXcanvas16& c,int x,int y,int w,uint16_t topCol,uint16_t botCol){
 if(w<6)w=6;
 int h=4+(w>=14?1:0);
 roundRectFill(c,x,y+2,w,h-1,topCol);
 roundRectFill(c,x+2,y,w-5,h-1,topCol);
 if(w>=12)roundRectFill(c,x+w/2-2,y-1,w/2-1,3,topCol);
 hline(c,x+1,y+h,w-2,botCol);
}
static void drawWeatherMiniIcon(GFXcanvas16& c,uint8_t cat,int x,int y,bool isDay,uint32_t ms){
 bool alt=((ms/400)%2)==0;
 uint16_t sun=rgb565(255,218,62),sunHi=rgb565(255,248,180),moon=rgb565(245,235,175);
 uint16_t cld=rgb565(242,248,255),shd=rgb565(158,190,222);
 if(cat==0){
  if(isDay){
   roundRectFill(c,x+2,y+2,4,4,sun);
   c.drawPixel(x+3,y+3,sunHi);
   if(alt){c.drawPixel(x+3,y,sun);c.drawPixel(x+4,y+7,sun);c.drawPixel(x,y+4,sun);c.drawPixel(x+7,y+3,sun);}
   else{c.drawPixel(x+1,y+1,sun);c.drawPixel(x+6,y+1,sun);c.drawPixel(x+1,y+6,sun);c.drawPixel(x+6,y+6,sun);}
  }else{
   roundRectFill(c,x+1,y+1,5,5,moon);
   roundRectFill(c,x+3,y+1,4,4,rgb565(20,28,58));
  }
 }else if(cat==1){
  c.fillRect(x+4,y+1,3,3,isDay?sun:moon);
  c.fillRect(x+1,y+4,5,3,cld);hline(c,x+2,y+3,3,cld);hline(c,x+1,y+6,5,shd);
 }else if(cat==2||cat==3){
  c.fillRect(x+1,y+3,6,3,cld);hline(c,x+2,y+2,4,cld);hline(c,x+1,y+5,6,shd);
  if(cat==3)hline(c,x+1,y+7,6,rgb565(165,185,210));
 }else if(cat==4||cat==6){
  c.fillRect(x+1,y+1,6,3,shd);hline(c,x+2,y,4,cld);
  uint16_t drop=rgb565(92,212,255);
  int dy=alt?1:0;
  c.drawPixel(x+2,y+5+dy,drop);c.drawPixel(x+5,y+6-dy,drop);
  if(cat==6&&alt){c.drawPixel(x+4,y+4,sun);c.drawPixel(x+3,y+5,sun);c.drawPixel(x+4,y+6,sun);}
 }else{
  c.fillRect(x+1,y+1,6,3,cld);hline(c,x+2,y,4,rgb565(255,255,255));
  int dy=alt?1:0;
  c.drawPixel(x+2,y+5+dy,rgb565(225,248,255));c.drawPixel(x+5,y+6-dy,rgb565(225,248,255));
 }
}

static void drawSunHero(GFXcanvas16& c,int cx,int cy,uint32_t ms){
 float pulse=0.5f+0.5f*sinf(ms*0.004f);
 // Soft multi-ring warm glow
 for(int y=cy-11;y<=cy+11;y++){
  for(int x=cx-11;x<=cx+11;x++){
   float dx=x-cx,dy=y-cy,d=sqrtf(dx*dx+dy*dy);
   if(d<11.5f&&d>5.2f){
    float a=(1.f-(d-5.2f)/6.3f)*(0.28f+0.12f*pulse);
    blendPix(c,x,y,rgb565(255,220,95),a);
   }
  }
 }
 // Rotating rays
 bool alt=((ms/500)%2)==0;
 uint16_t rayCol=rgb565(255,235,130);
 if(alt){
  vline(c,cx,cy-8,2,rayCol);vline(c,cx,cy+7,2,rayCol);
  hline(c,cx-8,cy,2,rayCol);hline(c,cx+7,cy,2,rayCol);
 }else{
  c.drawPixel(cx-6,cy-6,rayCol);c.drawPixel(cx+6,cy-6,rayCol);
  c.drawPixel(cx-6,cy+6,rayCol);c.drawPixel(cx+6,cy+6,rayCol);
 }
 // Core golden disc with bright highlight
 roundRectFill(c,cx-5,cy-5,11,11,rgb565(255,192,42));
 roundRectFill(c,cx-4,cy-4,9,9,rgb565(255,222,78));
 roundRectFill(c,cx-3,cy-3,5,5,rgb565(255,248,188));
}

static void drawMoonHero(GFXcanvas16& c,int cx,int cy,uint32_t ms){
 float pulse=0.5f+0.5f*sinf(ms*0.003f);
 for(int y=cy-9;y<=cy+9;y++){
  for(int x=cx-9;x<=cx+9;x++){
   float dx=x-cx,dy=y-cy,d=sqrtf(dx*dx+dy*dy);
   if(d<9.5f&&d>4.5f){
    blendPix(c,x,y,rgb565(215,210,160),(1.f-(d-4.5f)/5.f)*(0.22f+0.08f*pulse));
   }
  }
 }
 // Crescent moon
 for(int y=cy-5;y<=cy+5;y++){
  for(int x=cx-5;x<=cx+5;x++){
   float d1=sqrtf((x-cx)*(x-cx)+(y-cy)*(y-cy));
   float d2=sqrtf((x-(cx+2.6f))*(x-(cx+2.6f))+(y-(cy-1.4f))*(y-(cy-1.4f)));
   if(d1<=4.8f&&d2>4.1f){
    c.drawPixel(x,y,d1<3.2f?rgb565(255,248,205):rgb565(242,226,148));
   }
  }
 }
}

static void drawWeatherSceneBg(GFXcanvas16& c,uint8_t cat,bool isDay,uint32_t ms){
 // 1. Rich atmospheric sky gradient
 uint16_t topC,midC,botC;
 if(cat==4||cat==6){
  topC=rgb565(18,28,58);midC=rgb565(32,48,84);botC=rgb565(46,66,98);
 }else if(cat==5){
  topC=rgb565(36,64,116);midC=rgb565(74,114,162);botC=rgb565(132,168,205);
 }else if(cat==3){
  topC=rgb565(64,82,110);midC=rgb565(104,122,146);botC=rgb565(142,158,176);
 }else if(!isDay){
  topC=rgb565(10,16,44);midC=rgb565(22,30,74);botC=rgb565(42,46,96);
 }else if(cat==0){
  topC=rgb565(26,112,224);midC=rgb565(68,164,242);botC=rgb565(148,214,252);
 }else if(cat==1){
  topC=rgb565(36,104,198);midC=rgb565(84,152,224);botC=rgb565(146,196,236);
 }else{
  topC=rgb565(56,78,116);midC=rgb565(88,112,148);botC=rgb565(124,144,174);
 }
 // Lightning flash tint on thunder
 bool flash=(cat==6&&((ms/180)%19==0));
 for(int y=0;y<52;y++){
  float t=y/51.f;
  uint16_t col=(t<0.55f)?mix565(topC,midC,t/0.55f):mix565(midC,botC,(t-0.55f)/0.45f);
  if(flash)col=mix565(col,rgb565(225,235,255),0.35f);
  hline(c,0,y,64,col);
 }

 // 2. Celestial body / Stars / Clouds
 if(!isDay&&(cat==0||cat==1)){
  static const uint8_t st[14][2]={{6,6},{18,4},{30,9},{42,5},{12,16},{26,14},{38,18},{56,22},{8,27},{34,26},{20,32},{48,30},{58,12},{4,36}};
  for(int i=0;i<14;i++){
   float tw=0.5f+0.5f*sinf(ms*0.004f+i*1.3f);
   blendPix(c,st[i][0],st[i][1],rgb565(255,250,220),0.25f+0.75f*tw);
  }
  drawMoonHero(c,51,12,ms);
 }else if(cat==0||cat==1){
  drawSunHero(c,51,12,ms);
 }

 if(cat==0&&isDay){
  // Gentle drifting tiny fair-weather clouds
  int cx1=(int)((ms/160)%84)-18;
  drawCloudSoft(c,cx1,26,14,rgb565(245,252,255),rgb565(188,224,248));
 }else if(cat==1||cat==2){
  int cx1=(int)((ms/120)%86)-20;
  int cx2=(int)((ms/180+35)%86)-20;
  uint16_t ct=isDay?rgb565(245,250,255):rgb565(130,148,186);
  uint16_t cb=isDay?rgb565(175,204,232):rgb565(82,98,136);
  drawCloudSoft(c,cx2,18,16,ct,cb);
  drawCloudSoft(c,cx1,28,18,ct,cb);
 }else if(cat==3){
  // Layered drifting mist bands
  for(int i=0;i<3;i++){
   int fx=(int)((ms/110+i*22)%76)-16;
   for(int x=0;x<28;x++)blendPix(c,fx+x,18+i*9,rgb565(220,230,242),0.38f);
  }
 }else if(cat==4||cat==6){
  // Storm cloud canopy + slanted rain streaks
  drawCloudSoft(c,34,6,22,rgb565(115,134,166),rgb565(68,84,116));
  drawCloudSoft(c,44,10,18,rgb565(92,110,142),rgb565(54,68,98));
  if(flash){
   uint16_t bolt=rgb565(255,242,135);
   c.drawPixel(50,15,bolt);c.drawPixel(49,16,bolt);c.drawPixel(48,17,bolt);
   c.drawPixel(49,18,bolt);c.drawPixel(50,18,bolt);c.drawPixel(49,19,bolt);
   c.drawPixel(48,20,bolt);c.drawPixel(47,21,bolt);
  }
  for(int i=0;i<16;i++){
   int ry=(int)((ms/28+i*11)%42)+10;
   int rx=(i*9+52-(ry/3))%64;
   blendPix(c,rx,ry,rgb565(145,218,255),0.75f);
   blendPix(c,rx+1,ry-1,rgb565(115,188,235),0.45f);
  }
 }else if(cat==5){
  // Soft falling snowflakes with horizontal sway
  drawCloudSoft(c,36,6,20,rgb565(225,240,255),rgb565(165,192,224));
  for(int i=0;i<18;i++){
   int sy=(int)((ms/75+i*9)%46)+6;
   int sx=(int)(i*11+5+sinf(ms*0.003f+i)*2.5f+64)%64;
   c.drawPixel(sx,sy,(i%3==0)?rgb565(255,255,255):rgb565(205,235,255));
  }
 }

 // 3. Scenic pixel horizon & hills (y=46..63)
 uint16_t hillFar,hillNear,groundTop,groundBot;
 if(cat==5){
  hillFar=rgb565(145,178,215);hillNear=rgb565(212,232,248);groundTop=rgb565(235,246,255);groundBot=rgb565(175,205,232);
 }else if(cat==4||cat==6){
  hillFar=rgb565(26,42,68);hillNear=rgb565(20,34,58);groundTop=rgb565(22,42,72);groundBot=rgb565(14,24,44);
 }else if(!isDay){
  hillFar=rgb565(24,30,62);hillNear=rgb565(16,22,46);groundTop=rgb565(14,24,42);groundBot=rgb565(10,14,28);
 }else{
  hillFar=rgb565(78,148,158);hillNear=rgb565(64,152,102);groundTop=rgb565(78,168,94);groundBot=rgb565(42,108,68);
 }
 for(int x=0;x<64;x++){
  int yFar=47+(int)(sinf(x*0.11f)*2.4f+cosf(x*0.05f)*1.4f);
  int yNear=51+(int)(sinf(x*0.09f+2.1f)*2.2f);
  for(int y=yFar;y<64;y++)c.drawPixel(x,y,hillFar);
  for(int y=yNear;y<64;y++){
   float gt=(y-50)/14.f;if(gt<0.f)gt=0.f;if(gt>1.f)gt=1.f;
   c.drawPixel(x,y,(y==yNear)?hillNear:mix565(groundTop,groundBot,gt));
  }
 }
 // Little scenic details on horizon
 if(cat==5){
  // Two tiny snowy pine trees
  const int tx[2]={48,57};
  for(int i=0;i<2;i++){
   int x=tx[i],y=46+i;
   c.drawPixel(x,y,rgb565(245,252,255));
   hline(c,x-1,y+1,3,rgb565(46,94,88));c.drawPixel(x,y+1,rgb565(235,248,255));
   hline(c,x-2,y+2,5,rgb565(36,78,74));c.drawPixel(x-1,y+2,rgb565(235,248,255));
   vline(c,x,y+3,2,rgb565(92,64,46));
  }
 }else if(cat==4||cat==6){
  // Animated raindrop ripples on puddle surface
  for(int i=0;i<3;i++){
   int rp=(int)((ms/180+i*3)%7);
   int rx=14+i*18,ry=55+(i%2)*4;
   if(rp<4){
    blendPix(c,rx-rp,ry,rgb565(175,232,255),0.7f-rp*0.15f);
    blendPix(c,rx+rp,ry,rgb565(175,232,255),0.7f-rp*0.15f);
   }
  }
 }else if(!isDay){
  // Tiny warm glowing cottage windows on dark hill
  c.fillRect(49,49,5,4,rgb565(12,14,28));
  c.drawPixel(51,48,rgb565(12,14,28));
  uint16_t win=((ms/700)%2)?rgb565(255,212,96):rgb565(255,188,72);
  c.drawPixel(50,50,win);c.drawPixel(52,50,win);
 }else if(cat==0||cat==1){
  // Tiny swaying wildflowers on green hill
  const uint16_t fl[3]={rgb565(255,235,105),rgb565(255,158,185),rgb565(255,252,240)};
  int sway=((ms/600)%2);
  c.drawPixel(46+sway,52,fl[0]);c.drawPixel(53,54,fl[1]);c.drawPixel(59-sway,52,fl[2]);
 }
}

void uiWeather(GFXcanvas16& c,const WeatherData& w,int page,uint32_t ms){
 uint8_t cat=w.valid?weatherCategory(w.code):1;

 if(page%2==1){
  // Page 1: Apple-Weather-inspired 3-day pixel forecast with color temperature bars
  for(int y=0;y<64;y++)hline(c,0,y,64,mix565(rgb565(16,24,52),rgb565(26,22,52),y/63.f));
  c.fillRect(0,0,64,10,rgb565(20,30,62));
  hline(c,0,10,64,rgb565(82,198,255));
  drawWeatherMiniIcon(c,cat,2,1,w.isDay,ms);
  uiText(c,"3天预报",12,1,rgb565(255,242,195));
  c.drawPixel(55,4,rgb565(85,105,145));c.fillRect(58,3,3,3,rgb565(82,218,255));

  if(!w.valid){
   uiText(c,w.loading?"获取中":"等待联网",14,28,rgb565(255,224,125));
   return;
  }
  // Global min/max across 3 days for temperature range bars
  int gMin=w.days[0].minT,gMax=w.days[0].maxT;
  for(int i=1;i<3;i++){
   if(w.days[i].minT<gMin)gMin=w.days[i].minT;
   if(w.days[i].maxT>gMax)gMax=w.days[i].maxT;
  }
  if(gMax<=gMin)gMax=gMin+1;
  const char* dnames[3]={"今天","明天","后天"};
  for(int i=0;i<3;i++){
   int y=13+i*16;
   roundRectFill(c,2,y,60,14,rgb565(22,32,60));
   hline(c,4,y,56,rgb565(46,74,122));
   uiText(c,dnames[i],5,y+3,i==0?rgb565(255,226,118):rgb565(218,232,250));
   drawWeatherMiniIcon(c,weatherCategory(w.days[i].code),23,y+3,true,ms+i*350);
   // Low temp, gradient bar, high temp
   drawSmallNumber(c,w.days[i].minT,33,y+5,rgb565(115,218,255));
   int bx=43,bw=10;
   hline(c,bx,y+7,bw,rgb565(34,46,78));
   int p0=(w.days[i].minT-gMin)*bw/(gMax-gMin);
   int p1=(w.days[i].maxT-gMin)*bw/(gMax-gMin);
   if(p1<=p0)p1=p0+2;
   if(p1>bw)p1=bw;
   for(int k=p0;k<p1;k++){
    float ft=k/(float)(bw-1);
    uint16_t bc=mix565(rgb565(75,205,255),rgb565(255,155,65),ft);
    c.fillRect(bx+k,y+6,1,2,bc);
   }
   drawSmallNumber(c,w.days[i].maxT,54,y+5,rgb565(255,182,88));
  }
  return;
 }

 // Page 0: Immersive Pixel Weather Diorama
 drawWeatherSceneBg(c,cat,w.isDay,ms);

 if(!w.valid){
  for(int y=22;y<46;y++)for(int x=6;x<58;x++)blendPix(c,x,y,rgb565(12,18,38),0.65f);
  uiText(c,w.loading?"获取天气":"等待联网",14,27,rgb565(255,235,145));
  uiText(c,"A刷新",18,36,rgb565(165,222,255));
  return;
 }

 // Crisp floating big temperature at top-left
 drawBigNumber(c,w.temp,4,5,rgb565(255,255,255),rgb565(18,28,54));

 // Weather description with subtle drop shadow right below temperature
 const char* desc=weatherDesc(w.code);
 uiText(c,desc,5,19,rgb565(18,28,54));
 uiText(c,desc,4,18,rgb565(255,248,220));

 // Compact floating glass pill for today's low~high temp (y=30..38)
 for(int y=29;y<=37;y++)for(int x=3;x<=33;x++)blendPix(c,x,y,rgb565(12,20,42),0.58f);
 drawSmallNumber(c,w.days[0].minT,5,31,rgb565(125,222,255));
 hline(c,15,33,3,rgb565(190,208,232));
 drawSmallNumber(c,w.days[0].maxT,19,31,rgb565(255,186,92));
 // Tiny degree dot
 c.drawPixel(29,31,rgb565(255,186,92));c.drawPixel(30,31,rgb565(255,186,92));
 c.drawPixel(29,32,rgb565(255,186,92));c.drawPixel(30,32,rgb565(255,186,92));

 // Bottom translucent glass bar over horizon: humidity + wind + page dots (y=54..62)
 for(int y=54;y<=62;y++)for(int x=2;x<=61;x++)blendPix(c,x,y,rgb565(10,16,34),0.62f);
 // Water drop icon + humidity %
 c.drawPixel(5,56,rgb565(95,224,255));
 c.fillRect(4,57,3,3,rgb565(95,224,255));
 c.drawPixel(5,60,rgb565(95,224,255));
 drawSmallNumber(c,w.humidity,9,56,rgb565(235,248,255));
 c.drawPixel(19,56,rgb565(175,215,240));c.drawPixel(21,56,rgb565(175,215,240));
 c.drawPixel(20,58,rgb565(175,215,240));
 c.drawPixel(19,60,rgb565(175,215,240));c.drawPixel(21,60,rgb565(175,215,240));

 // Tiny wind wave icon + speed
 hline(c,28,57,5,rgb565(145,228,245));c.drawPixel(33,56,rgb565(145,228,245));
 hline(c,27,59,6,rgb565(115,205,235));c.drawPixel(33,60,rgb565(115,205,235));
 drawSmallNumber(c,w.wind,36,56,rgb565(230,244,255));

 // Two clean page indicator dots on right
 c.fillRect(53,57,3,3,rgb565(255,228,118));
 c.drawPixel(58,58,rgb565(135,155,190));
}
