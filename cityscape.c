/*
 * 自由造城 · 岚湾南岸  —  C 语言 / Win32 GDI 原生版
 * =====================================================================
 * 零第三方依赖，只用 Windows API（user32 / gdi32）。保留等距 2.5D 画面、
 * 铺路盖楼、自由沙盒、城市模拟、建筑档案与现代故事简报。
 *
 * 编译（Visual Studio 的 x64 命令行，先运行 vcvars64.bat）：
 *   cl /nologo /O2 /utf-8 cityscape.c ^
 *      /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib
 *
 * 编译（MinGW-w64）：
 *   gcc -O2 -std=c99 cityscape.c -o cityscape.exe -mwindows -lgdi32 -luser32
 *
 * 源文件必须保存为 UTF-8；MSVC 需要 /utf-8，GCC 默认即为 UTF-8。
 * 操作：左键建造/拖拽连铺 · 右键或中键拖动平移 · 滚轮缩放
 *      1-9 选工具 · R 马路 · X 拆除 · I 查询 · 空格 暂停 · N 昼夜 · F 全览
 */
#define _WIN32_WINNT 0x0600
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define GRID 48
#define N (GRID*GRID)
#define TW 64.0
#define TH 32.0
#define SAVE_NAME "cityscape.sav"
#define SEEN_NAME "cityscape.seen"

/* ============================ 枚举与数据 ============================ */
enum {
  ID_ROAD=0, ID_BULLDOZE, ID_INSPECT, ID_HOUSE, ID_APART, ID_RTOWER,
  ID_SHOP, ID_MALL, ID_FACTORY, ID_OFFICE, ID_HQ, ID_TOWER,
  ID_PARK, ID_SCHOOL, ID_HOSPITAL, ID_FIRE, ID_PLANT, DEF_COUNT
};
enum { TY_ROAD, TY_RES, TY_COM, TY_IND, TY_OFF, TY_PARK, TY_SERVICE, TY_POWER, TY_TOOL };
enum { CD_ROADS, CD_POP, CD_POWER, CD_BUILDINGS, CD_TALL, CD_MONTHS };

typedef struct {
  const char *name, *group, *lore;
  int cost, type, cap, power, gen, jobs, tax, radius, h;
  double upkeep, w, poll;
  COLORREF col;
} Def;

#define C(r,g,b) RGB(r,g,b)
static const Def DEFS[DEF_COUNT] = {
  {"马路","基础","市政批复里唯一写死的一句：先修路。2026 年 3 月铺下第一车沥青，最早的车辙是混凝土搅拌车留下的。",
    10,TY_ROAD,0,0,0,0,0,0,0, .12,1.0,0, C(93,104,120)},
  {"拆除","基础","拆迁办的陈姐说过：推倒之前，得先知道这地方原来站着什么。拆除返还三成成本。",
    0,TY_TOOL,0,0,0,0,0,0,0, 0,0,0, C(224,107,107)},
  {"查询","基础","档案室把每一栋楼的来历都记着。点一栋看看它的故事、状态，还能升级或拆除。",
    0,TY_TOOL,0,0,0,0,0,0,0, 0,0,0, C(127,184,255)},
  {"独栋住宅","住宅","给回迁户盖的两层小楼，带一方院子。第一户搬进来那天，把旧门牌钉在了新墙上。",
    120,TY_RES,14,2,0,0,0,0,24, 1,.70,0, C(231,181,137)},
  {"公寓楼","住宅","六层带电梯，一梯四户。租客多是刚在南岸上班的年轻人，夜里阳台的灯亮到很晚。",
    420,TY_RES,52,6,0,0,0,0,56, 3,.78,0, C(217,155,120)},
  {"住宅高塔","住宅","三十四层，落地窗正对旧港的起重机。售楼书写着「看得见江的人」，房价也因此贵了一截。",
    1100,TY_RES,140,16,0,0,0,0,116, 8,.74,0, C(216,162,160)},
  {"街边商铺","商业","一楼是便利店和咖啡，二楼住着店主。凌晨两点还亮着灯，成了夜班公交司机认路的坐标。",
    220,TY_COM,0,3,0,14,26,0,22, 1.5,.82,0, C(111,194,196)},
  {"购物中心","商业","由旧仓库的钢架改造而来，中庭留了一根没拆的行车梁。周末这里最挤，也最像一座城市。",
    850,TY_COM,0,12,0,60,105,0,42, 5,.90,0, C(79,169,191)},
  {"都市工厂","商业","无尘车间，做智能家电的组装。噪音不大，但街坊总嫌货车占道；它给南岸带来第一批稳定岗位。",
    600,TY_IND,0,14,0,45,80,0,30, 4,.88,1, C(164,152,134)},
  {"写字楼","办公","玻璃幕墙，八部电梯。入驻的第一家公司做的是港口调度软件，员工平均年龄二十九岁。",
    700,TY_OFF,0,9,0,36,95,0,70, 4,.76,0, C(109,156,216)},
  {"总部大楼","办公","某家新能源企业把总部搬来了南岸，楼顶 logo 夜里发光。规划局为此专门开了三次会。",
    2200,TY_OFF,0,24,0,110,280,0,140, 12,.78,0, C(91,131,201)},
  {"地标塔","办公","六十二层，观景层在 48 楼。争议很大：有人说它终于给了南岸一条天际线，有人说旧港不该被这么高的东西俯视。",
    6000,TY_OFF,0,40,0,200,600,0,208, 30,.80,0, C(75,111,192)},
  {"口袋公园","公共服务","半块街角地，几棵保留下来的银杏、一条环形步道和六张长椅。成本不高，却最常被写进居民意见里。",
    90,TY_PARK,0,0,0,0,0,3,0, 2,1.0,0, C(95,174,103)},
  {"社区学校","公共服务","九年一贯制，操场刷成蓝色。开学第一天堵了整条路，家长群里却都在笑。",
    550,TY_SERVICE,0,0,0,10,0,5,26, 12,.84,0, C(224,196,106)},
  {"区中心医院","公共服务","从老城区迁来的分院，急诊灯 24 小时不熄。医护人员最关心的是门口那条路够不够宽。",
    900,TY_SERVICE,0,0,0,24,0,6,36, 20,.86,0, C(227,232,236)},
  {"消防站","公共服务","三辆车库门朝主干道。队长要求路口不能种大树，说「出车那几秒比什么都贵」。",
    650,TY_SERVICE,0,0,0,8,0,6,22, 14,.84,0, C(217,107,92)},
  {"清洁能源站","公共服务","燃气调峰加屋顶光伏，取代了江边那座退休的小火电厂。烟囱只是装饰，冒的是水蒸气。",
    1600,TY_POWER,0,0,180,0,0,0,38, 18,.88,.5, C(142,155,176)}
};

typedef struct { const char *name; int ids[6]; int n; } Group;
static const Group GROUPS[5] = {
  {"基础",          {ID_ROAD,ID_BULLDOZE,ID_INSPECT},3},
  {"住宅",          {ID_HOUSE,ID_APART,ID_RTOWER},3},
  {"商业 · 产业",   {ID_SHOP,ID_MALL,ID_FACTORY},3},
  {"办公 · 天际线", {ID_OFFICE,ID_HQ,ID_TOWER},3},
  {"公共服务",      {ID_PARK,ID_SCHOOL,ID_HOSPITAL,ID_FIRE,ID_PLANT},5}
};

typedef struct { const char *t,*p; int cond; double val; } Chapter;
static const Chapter CHAPTERS[6] = {
  {"01 · 一片填海地", "2026 年 1 月。岚湾市南岸，十二年前围海造出的地一直空着，只有野草和几排旧仓库。市规划局把这片地交到你手上，批复只有一句话：先修路，剩下的你自己定。你手里有一笔启动资金，和一张空白的地形图。", CD_ROADS,1},
  {"02 · 路网成形", "第一条路接通了第二个路口。测绘队的林工发来消息：「路一画出来，地就开始有脾气了——哪儿该密、哪儿该留空，它自己会告诉你。」南岸开始有了街区的形状。", CD_ROADS,14},
  {"03 · 第一盏灯", "夜里从江对岸看过来，南岸终于不是黑的了。便利店老板把打烊时间从十点改到凌晨两点，说「有人走动，灯就值得开着」。", CD_POP,180},
  {"04 · 街区有了名字", "民政局来征求意见，问这片新街区叫什么。居民在群里吵了三天，最后定下「南岸里」——一个很普通的地名，但所有人都记得它原来什么都没有。", CD_BUILDINGS,22},
  {"05 · 天际线", "第一栋百米高楼封顶那天，本地摄影论坛炸了锅。有人拍到它与旧港起重机同框：一个正在退场，一个刚刚亮灯。你收到了一封措辞客气的信，提醒别忘了地面上的街道。", CD_TALL,1},
  {"06 · 南岸新城", "三年过去了……或者说，只是这座城在你手里长起来的那些月份。早高峰开始堵车，学校要扩班，江边步道有人跑步。批复上那句「剩下的你自己定」，现在听起来像一句很重的托付。", CD_POP,1400}
};

typedef struct { double money,mood,pop,extraGen; } Effect;
typedef struct { const char *label,*desc; Effect e; const char *reply; } Option;
typedef struct { const char *from,*title,*text; int cond; double val; Option opt[2]; } Event;
#define EF(a,b,c,d) {a,b,c,d}
static const Event EVENTS[9] = {
  {"施工队 · 老赵","第一车混凝土","夜里十点，搅拌车还停在路口。老赵问：要不要加个夜班，路能早两天通？\n「工人是肯干的，就是隔壁临时板房里已经有人睡了。」",CD_ROADS,4,
    {{"加夜班，赶工期","支出 ¥900，满意度 -5",EF(-900,-5,0,0),"路提前通了。第二天有人在意见箱里塞了张纸条：请让夜里安静一点。"},
     {"按点收工","满意度 +4",EF(0,4,0,0),"老赵把车灯关了，收工。工期没变，但板房那晚睡得很好。"}}},
  {"社区代表 · 陈姐","旧码头的银杏","规划路上有一棵老银杏，是旧码头工人 1998 年种的。陈姐带着二十几个签名来找你：\n「不是说不能动，就是想问一句，能不能绕一绕。」",CD_ROADS,8,
    {{"改道，围着树建个公园","支出 ¥500，满意度 +8",EF(-500,8,0,0),"路拐了个不太经济的小弯。秋天一到，那片黄叶成了南岸里最好看的地方。"},
     {"移栽到别处","获得 ¥400 补偿款",EF(400,-3,0,0),"树活了，也搬得挺远。陈姐没再说什么，只是后来很少提这棵树。"}}},
  {"市公交集团","17 路延长线","公交集团想把 17 路终点站延到南岸，但需要一块场站地和一笔配套。\n「你们那边现在晚上还有人走吗？」对方在电话里问。",CD_POP,120,
    {{"配套拨款，把线拉进来","支出 ¥1200，人口 +60",EF(-1200,6,60,0),"末班车 23:10。第一批坐到终点的是下晚班的便利店店员。"},
     {"再等等，先算了","无支出",EF(0,-2,0,0),"对方说「那明年再聊」。南岸的夜里，还是只有私家车的灯。"}}},
  {"清洁能源站 · 值班室","夏夜用电峰值","连续高温，空调负荷把供电曲线顶到红线。值班室问要不要外购一批临时电。",CD_POWER,40,
    {{"外购应急电，保供","支出 ¥1500，临时增供电",EF(-1500,3,0,120),"那晚全城的灯都没暗。账单很难看，但没人投诉。"},
     {"分区限电两小时","满意度 -8",EF(0,-8,0,0),"九点到十一点，几栋楼轮流暗下去。有人在阳台上点了蜡烛，拍了照。"}}},
  {"开发商 · 周总","一栋更高的楼","周总带着效果图来：想在江边再立一栋超高层，愿意出平整费和一笔赞助。\n「南岸缺个能上杂志封面的东西。」",CD_BUILDINGS,12,
    {{"接受，签了意向","资金 +¥2600，满意度 -5",EF(2600,-5,0,0),"效果图挂上了围挡。评论区有人问：江边的风，还能吹到后面的巷子吗？"},
     {"压一压高度，先缓缓","满意度 +5",EF(0,5,0,0),"周总收起图纸，说下次带个矮一点的方案。街道暂时还是原来的尺度。"}}},
  {"南岸里居民群","要不要一个菜市场","群里吵起来了：年轻人想要生鲜配送柜，老人想要有摊主能讲价的菜市场。\n「买菜这事，能不能别只讲效率。」",CD_POP,260,
    {{"划块地给菜市场","支出 ¥700，满意度 +9",EF(-700,9,0,0),"早市六点开，卖鱼的老周认得住每一户。后来配送柜也装上了，在门口。"},
     {"交给商业配套解决","收益 ¥900，满意度 -2",EF(900,-2,0,0),"生鲜店开了，明亮、整齐、扫码即走。老人还是多走两站去别处买。"}}},
  {"市政养护 · 工单 0431","一场夜雨之后","新铺的一段路出现了积水，养护队报了工单：地下管网是十二年前的标准，接口有点老。",CD_ROADS,20,
    {{"连夜抢修，顺带换管","支出 ¥1100，满意度 +5",EF(-1100,5,0,0),"天亮前铺完。工单结案备注里写着：这次把下一场雨也一起修了。"},
     {"先摆警示牌","满意度 -4",EF(0,-4,0,0),"积水两天后自己退了。警示牌在那儿又站了一个星期。"}}},
  {"本地晚报 · 城市版","一张被转疯的照片","记者拍到新楼与旧港吊机同框，标题叫《两个年代在同一个黄昏》。报社问能不能办一场周末市集，做一期专题。",CD_TALL,1,
    {{"办市集，让热闹进来","资金 +¥800，人口 +40",EF(800,0,40,0),"那个周末来了三千多人。旧吊机底下第一次排起了买咖啡的队。"},
     {"婉拒，保持安静","满意度 +3",EF(0,3,0,0),"照片还是登了，只是没有市集。居民说，这样也挺好。"}}},
  {"市政府办公厅","南岸年度简报","年终，办公厅要一行可以写进报告的总结。林工把表格推过来，问你想填什么。",CD_MONTHS,14,
    {{"「路与灯都通了」","满意度 +6",EF(0,6,0,0),"报告里那行字很朴素。林工说，比「实现跨越式发展」好。"},
     {"「招商与人口双增」","资金 +¥1800",EF(1800,-2,0,0),"数字很好看。陈姐在群里回了一个点头的表情。"}}}
};
#define EVENT_COUNT 9
#define CHAPTER_COUNT 6

/* ============================ 状态 ============================ */
typedef struct { int has,id,lvl,active,tree; unsigned seed; double born,eff; } Cell;
typedef struct { char d[16]; char t[256]; int tone; } LogItem;
typedef struct {
  double money,pop,mood,extraGen,z,ox,oy,anim,briefUntil,lastSim,lastCar;
  int months,speed,tool,chapters,night,autoNight,sandbox,grid;
  int hoverI,hoverJ,selI,selJ,selOn,modal,brief,briefIdx,modalScroll,toolScroll;
  int seen[EVENT_COUNT];
  LogItem logs[60]; int logN;
} Game;
typedef struct {
  double income,expense,net,happy,ratio,gen,use,rD,cD,oD;
  int roads,buildings,tall,jobsNum;
} Stats;
typedef struct { int i,j,dx,dy; double t,sp; COLORREF col; } Car;

static Cell cells[N];
static Game g;
static Stats st;
static Car cars[40]; static int carCount;
static int flatList[DEF_COUNT], flatRow[DEF_COUNT], flatCol[DEF_COUNT], flatN, totalRows;
static int W,H;
static HWND hwndMain;
static HDC memDC; static HBITMAP memBM;
static HFONT fntS,fntN,fntB,fntL,fntT;
static char toastMsg[256]; static double toastUntil;
static int panning,painting,lastX,lastY,lastPI,lastPJ,hasHover;
static wchar_t gameDir[MAX_PATH];

/* ============================ 小工具 ============================ */
static double clampd(double v,double a,double b){ return v<a?a:(v>b?b:v); }
static int ir(double v){ return (int)(v<0?v-0.5:v+0.5); }
static unsigned hsh(int i,int j,unsigned s){
  unsigned n=(unsigned)i*374761393u+(unsigned)j*668265263u+s*1442695041u;
  n=(n^(n>>13))*1274126177u; return n^(n>>16);
}
static double rnd(int i,int j,unsigned s){ return (double)(hsh(i,j,s)&0xffffff)/16777216.0; }
static double nowms(void){ return (double)GetTickCount64(); }
static wchar_t wbuf[12][1024]; static int wbi;
static const wchar_t *U8(const char *s){
  wchar_t *b=wbuf[wbi++%12];
  MultiByteToWideChar(CP_UTF8,0,s,-1,b,1024);
  return b;
}
/* 轮转字符缓冲：避免使用 C99 复合字面量，MSVC / GCC 都能编译 */
static char nbuf[16][192]; static int nbi;
static char *nb(void){ return nbuf[nbi++%16]; }
static char *cnum(double v,char *out){
  char raw[64]; long long n=(long long)(v<0?-v+0.5:v+0.5); int len,p=0,i;
  snprintf(raw,sizeof(raw),"%lld",n); len=(int)strlen(raw);
  for(i=0;i<len;i++){ if(i>0&&(len-i)%3==0)out[p++]=','; out[p++]=raw[i]; }
  out[p]=0; return out;
}
/* out 的容量必须由调用方传入：查询卡片里的缓冲区只有 64 字节 */
static char *money(double v,char *out,size_t cap){ char b[64]; cnum(v<0?-v:v,b); snprintf(out,cap,"%s¥%s",v<0?"-":"",b); return out; }
static COLORREF shade(COLORREF c,double k){
  int r=GetRValue(c),gg=GetGValue(c),b=GetBValue(c);
  if(k>=0){ r+=(int)((255-r)*k); gg+=(int)((255-gg)*k); b+=(int)((255-b)*k); }
  else { r=(int)(r*(1+k)); gg=(int)(gg*(1+k)); b=(int)(b*(1+k)); }
  return RGB((BYTE)clampd(r,0,255),(BYTE)clampd(gg,0,255),(BYTE)clampd(b,0,255));
}
static COLORREF env(COLORREF c){
  if(!g.night)return c;
  double d=0.46;
  return RGB((BYTE)(GetRValue(c)*d+8*(1-d)),(BYTE)(GetGValue(c)*d+16*(1-d)),(BYTE)(GetBValue(c)*d+40*(1-d)));
}
static void fillR(HDC dc,int l,int t,int r,int b,COLORREF c){
  RECT q; q.left=l;q.top=t;q.right=r;q.bottom=b;
  SetDCBrushColor(dc,c); FillRect(dc,&q,(HBRUSH)GetStockObject(DC_BRUSH));
}
static void frameR(HDC dc,int l,int t,int r,int b,COLORREF c,int round){
  SetDCPenColor(dc,c); SelectObject(dc,GetStockObject(DC_PEN));
  SelectObject(dc,GetStockObject(NULL_BRUSH));
  if(round)RoundRect(dc,l,t,r,b,round,round);
  else Rectangle(dc,l,t,r,b);
}
static void polygon(HDC dc,POINT *p,int n,COLORREF fill,COLORREF edge){
  if(fill){ SetDCBrushColor(dc,fill); SelectObject(dc,GetStockObject(DC_BRUSH)); }
  else SelectObject(dc,GetStockObject(NULL_BRUSH));
  if(edge){ SetDCPenColor(dc,edge); SelectObject(dc,GetStockObject(DC_PEN)); }
  else SelectObject(dc,GetStockObject(NULL_PEN));
  Polygon(dc,p,n);
}
static void seg(HDC dc,double x1,double y1,double x2,double y2,COLORREF c,int w){
  HPEN p=CreatePen(PS_SOLID,w,c); HGDIOBJ o=SelectObject(dc,p);
  MoveToEx(dc,ir(x1),ir(y1),NULL); LineTo(dc,ir(x2),ir(y2));
  SelectObject(dc,o); DeleteObject(p);
}
static void txt(HDC dc,int x,int y,const char *s,COLORREF c,HFONT f){
  const wchar_t *w=U8(s); HFONT o=(HFONT)SelectObject(dc,f);
  SetTextColor(dc,c); SetBkMode(dc,TRANSPARENT);
  TextOutW(dc,x,y,w,lstrlenW(w)); SelectObject(dc,o);
}
static int textW(HDC dc,const char *s,HFONT f){
  const wchar_t *w=U8(s); SIZE z; HFONT o=(HFONT)SelectObject(dc,f);
  GetTextExtentPoint32W(dc,w,lstrlenW(w),&z); SelectObject(dc,o); return z.cx;
}
static void para(HDC dc,RECT r,const char *s,COLORREF c,HFONT f){
  HFONT o=(HFONT)SelectObject(dc,f);
  SetTextColor(dc,c); SetBkMode(dc,TRANSPARENT);
  DrawTextW(dc,U8(s),-1,&r,DT_LEFT|DT_TOP|DT_WORDBREAK|DT_NOPREFIX);
  SelectObject(dc,o);
}
static void diamond(POINT *p,double cx,double cy,double ww,double hh){
  p[0].x=ir(cx); p[0].y=ir(cy-hh); p[1].x=ir(cx+ww); p[1].y=ir(cy);
  p[2].x=ir(cx); p[2].y=ir(cy+hh); p[3].x=ir(cx-ww); p[3].y=ir(cy);
}
static void gamePath(const char *name,wchar_t *out){
  swprintf(out,MAX_PATH,L"%s%s",gameDir,(const wchar_t*)U8(name));
}
static void getDir(void){
  GetModuleFileNameW(NULL,gameDir,MAX_PATH);
  wchar_t *p=wcsrchr(gameDir,L'\\'); if(p){*(p+1)=0;} else gameDir[0]=0;
}

/* ============================ 坐标 ============================ */
static void project(double x,double y,double *sx,double *sy){
  *sx=(x-y)*TW*.5*g.z+g.ox; *sy=(x+y)*TH*.5*g.z+g.oy;
}
static void unproject(double sx,double sy,double *x,double *y){
  double a=(sx-g.ox)/(TW*.5*g.z),b=(sy-g.oy)/(TH*.5*g.z);
  *x=(a+b)/2; *y=(b-a)/2;
}
static int pick(int sx,int sy,int *i,int *j){
  double a=(sx-g.ox)/(TW*.5*g.z),b=(sy-g.oy)/(TH*.5*g.z);
  int p=(int)floor(a+0.5),q=(int)floor(b+0.5);
  *i=(int)floor((p+q)/2.0); *j=(int)floor((q-p)/2.0);
  return (*i>=0&&*j>=0&&*i<GRID&&*j<GRID);
}
static void viewRange(int *i0,int *i1,int *j0,int *j1){
  double pad=280*g.z,pts[4][2]={{0,-pad},{W,-pad},{W,H+90*g.z},{0,H+90*g.z}};
  double x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;
  for(int k=0;k<4;k++){double x,y;unproject(pts[k][0],pts[k][1],&x,&y);
    if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y;}
  *i0=(int)clampd(floor(x0)-2,0,GRID-1);*i1=(int)clampd(ceil(x1)+2,0,GRID-1);
  *j0=(int)clampd(floor(y0)-2,0,GRID-1);*j1=(int)clampd(ceil(y1)+2,0,GRID-1);
}
static void resetView(int all){
  if(all){
    double aw=W-500,ah=H-190; if(aw<420)aw=420; if(ah<320)ah=320;
    g.z=clampd(fmin(aw/(GRID*TW),ah/(GRID*TH)),.22,1.1);
  }else g.z=.9;
  g.ox=W/2.0; g.oy=H/2.0-(GRID/2.0*TH*g.z);
}
static Cell *at(int i,int j){ return (i<0||j<0||i>=GRID||j>=GRID)?NULL:&cells[j*GRID+i]; }
static int hasRoad(int i,int j){
  static const int d[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
  for(int k=0;k<4;k++){Cell *c=at(i+d[k][0],j+d[k][1]);if(c&&c->has&&c->id==ID_ROAD)return 1;}
  return 0;
}
static double lvlScale(int l){ return 1+.55*(l-1); }

/* ============================ 建造与模拟 ============================ */
static void toast(const char *s){
  strncpy(toastMsg,s,sizeof(toastMsg)-1); toastMsg[sizeof(toastMsg)-1]=0;
  toastUntil=nowms()+2200;
}
static void addLog(const char *s,int tone){
  int y=2026+g.months/12,m=g.months%12+1;
  if(g.logN>=60){ for(int k=0;k<59;k++)g.logs[k]=g.logs[k+1]; g.logN=59; }
  LogItem *e=&g.logs[g.logN++];
  snprintf(e->d,sizeof(e->d),"%d.%02d",y,m);
  strncpy(e->t,s,sizeof(e->t)-1); e->t[sizeof(e->t)-1]=0; e->tone=tone;
  /* 日志数组按时间正序存放，绘制时倒序显示 */
}
static void setTool(int id){
  g.tool=id; g.selOn=0;   /* 底部提示条会实时显示该工具的档案故事 */
}
static void place(int i,int j){
  Cell *c=at(i,j); if(!c)return;
  int t=g.tool;
  if(t==ID_INSPECT){
    if(c->has){g.selI=i;g.selJ=j;g.selOn=1;}else g.selOn=0;
    return;
  }
  if(t==ID_BULLDOZE){
    if(c->has){
      double back=DEFS[c->id].cost*.3*lvlScale(c->lvl);
      c->has=0; if(!g.sandbox)g.money+=back;
      char b[128];snprintf(b,sizeof(b),"拆除完成，回收 %s",money(back,nb(),192));
      toast(b);
    }else if(c->tree)c->tree=0;
    return;
  }
  if(c->has)return;
  const Def *d=&DEFS[t];
  if(!g.sandbox&&g.money<d->cost){toast("资金不足，先攒一攒或打开无限资金");return;}
  if(!g.sandbox)g.money-=d->cost;
  c->tree=0;c->has=1;c->id=t;c->lvl=1;c->seed=(unsigned)(rand()*31+i*7919+j*104729);
  c->born=g.anim;c->active=0;c->eff=1;
  if(t!=ID_ROAD&&!hasRoad(i,j))toast("这栋楼还没接上马路");
}
static double upCost(Cell *c){ return DEFS[c->id].cost*.9*c->lvl*(1+.3*(c->lvl-1)); }
static void upgrade(int i,int j){
  Cell *c=at(i,j); if(!c||!c->has||c->id==ID_ROAD||c->lvl>=3)return;
  double cost=upCost(c);
  if(!g.sandbox&&g.money<cost){toast("升级资金不足");return;}
  if(!g.sandbox)g.money-=cost;
  c->lvl++;c->born=g.anim;
  char b[128];snprintf(b,sizeof(b),"%s 升级到 Lv.%d",DEFS[c->id].name,c->lvl);toast(b);
}
static void compute(int apply){
  static float coverP[N],coverS[N],poll[N];
  memset(coverP,0,sizeof(coverP));memset(coverS,0,sizeof(coverS));memset(poll,0,sizeof(poll));
  double gen=0,use=0,upkeep=0,taxBase=0,resCap=0,happySum=0;
  int roads=0,buildings=0,tall=0,resCount=0,jobsNum=0;
  for(int j=0;j<GRID;j++)for(int i=0;i<GRID;i++){
    Cell *c=&cells[j*GRID+i];if(!c->has)continue;
    const Def *d=&DEFS[c->id];double L=lvlScale(c->lvl);int k=j*GRID+i;
    c->active=(c->id==ID_ROAD)||hasRoad(i,j);
    if(c->id==ID_ROAD){roads++;upkeep+=d->upkeep;continue;}
    buildings++;upkeep+=d->upkeep*L;
    if(!c->active){c->eff=0;continue;}
    if(d->poll>0)for(int dy=-4;dy<=4;dy++)for(int dx=-4;dx<=4;dx++){
      int ii=i+dx,jj=j+dy;if(ii<0||jj<0||ii>=GRID||jj>=GRID)continue;
      int dist=abs(dx)+abs(dy);if(dist>5)continue;
      poll[jj*GRID+ii]+=(float)(d->poll*L*(1-dist/6.0));
    }
    if(d->radius){int r=d->radius;
      for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++){
        int ii=i+dx,jj=j+dy;if(ii<0||jj<0||ii>=GRID||jj>=GRID)continue;
        int dist=abs(dx)+abs(dy);if(dist>r)continue;
        double w=1-dist/(double)(r+1);
        if(d->type==TY_PARK)coverP[jj*GRID+ii]+=(float)(w*1.5);else coverS[jj*GRID+ii]+=(float)w;
      }
    }
    if(d->power)use+=d->power*L;
    if(d->gen)gen+=d->gen*L;
    if(d->h>=100)tall++;
  }
  gen+=g.extraGen;
  double ratio=use<=0?1:clampd(gen/use,0,1);
  for(int j=0;j<GRID;j++)for(int i=0;i<GRID;i++){
    Cell *c=&cells[j*GRID+i];if(!c->has||c->id==ID_ROAD)continue;
    const Def *d=&DEFS[c->id];double L=lvlScale(c->lvl);int k=j*GRID+i;
    if(!c->active){c->eff=0;continue;}
    c->eff=ratio;
    if(d->tax)taxBase+=d->tax*L*ratio;
    if(d->jobs)jobsNum+=(int)(d->jobs*L*ratio);
    if(d->type==TY_RES){
      resCap+=d->cap*L*ratio;resCount++;
      double h=62+fmin(22,coverP[k]*5)+fmin(20,coverS[k]*7)-fmin(22,poll[k]*5)-22*(1-ratio)-3*(c->lvl-1);
      happySum+=clampd(h+g.mood,5,100);
    }
  }
  double happy=resCount?happySum/resCount:clampd(70+g.mood-22*(1-ratio),5,100);
  if(apply){
    double target=resCap*(.55+happy/220);
    g.pop+=(target-g.pop)*.42; if(g.pop<0)g.pop=0;
    g.mood*=.9; if(fabs(g.mood)<.05)g.mood=0;
    g.extraGen*=.88; if(g.extraGen<1)g.extraGen=0;
  }
  double labor=g.pop*.52,fill=jobsNum>0?clampd(labor/jobsNum,0,1):.45;
  double income=taxBase*(.35+.65*fill)*(.55+happy/220)+g.pop*.42*(happy/100);
  double expense=upkeep+roads*.05,net=income-expense;
  if(apply)g.money+=net;
  st.income=income;st.expense=expense;st.net=net;st.happy=happy;st.ratio=ratio;
  st.gen=gen;st.use=use;st.roads=roads;st.buildings=buildings;st.tall=tall;st.jobsNum=jobsNum;
  st.rD=clampd((jobsNum*1.25-g.pop)/fmax(70,g.pop*.5+70),-1,1);
  st.cD=clampd((g.pop*.3-taxBase*.55)/fmax(55,g.pop*.25+45),-1,1);
  st.oD=clampd((g.pop*.2-taxBase*.3)/fmax(55,g.pop*.2+50),-1,1);
}
static int condReady(int cond,double val){
  switch(cond){
    case CD_ROADS:return st.roads>=val;
    case CD_POP:return g.pop>=val;
    case CD_POWER:return st.use>=val;
    case CD_BUILDINGS:return st.buildings>=val;
    case CD_TALL:return st.tall>=val;
    case CD_MONTHS:return g.months>=val;
  }
  return 0;
}
static void showBrief(int k){
  g.brief=1;g.briefIdx=k;g.briefUntil=nowms()+32000;
  char b[128];snprintf(b,sizeof(b),"收到一封城市简报：%s",EVENTS[k].title);toast(b);
}
static void chooseBrief(int k){
  if(!g.brief)return;
  const Event *e=&EVENTS[g.briefIdx];const Option *o=&e->opt[k?1:0];
  g.money+=o->e.money;g.mood+=o->e.mood;g.pop+=o->e.pop;g.extraGen+=o->e.extraGen;
  g.seen[g.briefIdx]=1;g.brief=0;
  char b[400];snprintf(b,sizeof(b),"%s · %s",e->title,o->label);addLog(b,2);
  addLog(o->reply,0);
  snprintf(b,sizeof(b),"%s：%s",e->title,o->label);toast(b);
}
static void simulate(void){
  g.months++;
  compute(1);
  if(g.autoNight&&g.months%4==0)g.night=!g.night;
  while(g.chapters<CHAPTER_COUNT&&condReady(CHAPTERS[g.chapters].cond,CHAPTERS[g.chapters].val)){
    char b[400];snprintf(b,sizeof(b),"【%s】%s",CHAPTERS[g.chapters].t,"新章节解锁，点顶栏「纪事」查看");
    addLog(b,2);g.chapters++;
    snprintf(b,sizeof(b),"新章节解锁 · %s",CHAPTERS[g.chapters-1].t);toast(b);
  }
  if(!g.brief&&((rand()%100)<24)){
    int pool[EVENT_COUNT],n=0;
    for(int k=0;k<EVENT_COUNT;k++)if(!g.seen[k]&&condReady(EVENTS[k].cond,EVENTS[k].val))pool[n++]=k;
    if(!n&&(rand()%100)<30)for(int k=0;k<EVENT_COUNT;k++)if(condReady(EVENTS[k].cond,EVENTS[k].val))pool[n++]=k;
    if(n)showBrief(pool[rand()%n]);
  }
  if(g.months%6==0){
    char b[256];
    if(st.ratio<.75)addLog("供电不足，部分楼宇降负荷运行",1);
    else if(st.happy<45)addLog("居民意见集中：满意度偏低",1);
    else{snprintf(b,sizeof(b),"本月财政结余 %s",money(st.net,nb(),192));addLog(b,0);}
  }
  if(g.money<0&&!g.sandbox&&g.months%6==0)addLog("财政出现赤字，请控制支出",1);
}

/* ============================ 车辆 ============================ */
static void spawnCar(void){
  static const int d[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
  static const COLORREF cols[6]={RGB(244,246,248),RGB(233,196,106),RGB(127,184,255),RGB(224,122,107),RGB(138,214,176),RGB(60,74,94)};
  if(carCount>=34)return;
  for(int t=0;t<24;t++){
    int i=rand()%GRID,j=rand()%GRID;Cell *c=at(i,j);
    if(c&&c->has&&c->id==ID_ROAD){
      int k=rand()%4;Car *q=&cars[carCount++];
      q->i=i;q->j=j;q->dx=d[k][0];q->dy=d[k][1];q->t=(rand()%60)/100.0;
      q->sp=.28+(rand()%32)/100.0;q->col=cols[rand()%6];return;
    }
  }
}
static void stepCars(double dt){
  static const int d[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
  for(int n=carCount-1;n>=0;n--){
    Car *c=&cars[n];c->t+=dt*c->sp;
    if(c->t>=1){
      int ni=c->i+c->dx,nj=c->j+c->dy;Cell *q=at(ni,nj);
      if(q&&q->has&&q->id==ID_ROAD){
        int alt[4][2],na=0;
        for(int k=0;k<4;k++){
          if(d[k][0]==-c->dx&&d[k][1]==-c->dy)continue;
          Cell *r=at(ni+d[k][0],nj+d[k][1]);
          if(r&&r->has&&r->id==ID_ROAD){alt[na][0]=d[k][0];alt[na][1]=d[k][1];na++;}
        }
        if(na&&(rand()%100)<38){int k=rand()%na;c->dx=alt[k][0];c->dy=alt[k][1];}
        c->i=ni;c->j=nj;c->t-=1;
      }else{c->t=0;c->dx=-c->dx;c->dy=-c->dy;}
    }
  }
}

/* ============================ 地图绘制 ============================ */
static void drawTree(HDC dc,double cx,double cy,double s,unsigned seed){
  double z=g.z,hs=13*z*s,r=7*z*s;
  COLORREF g1=env(shade(RGB(79,155,87),(seed%3)*.05));
  if(z<.4){
    HBRUSH b=CreateSolidBrush(g1);HGDIOBJ o=SelectObject(dc,b);
    Ellipse(dc,ir(cx-3),ir(cy-hs*.5-3),ir(cx+3),ir(cy-hs*.5+3));
    SelectObject(dc,o);DeleteObject(b);return;
  }
  POINT p[4];
  p[0].x=ir(cx-1.2*z*s);p[0].y=ir(cy);p[1].x=ir(cx+1.2*z*s);p[1].y=ir(cy);
  p[2].x=ir(cx+1.2*z*s);p[2].y=ir(cy-hs*.5);p[3].x=ir(cx-1.2*z*s);p[3].y=ir(cy-hs*.5);
  polygon(dc,p,4,env(RGB(122,91,61)),0);
  HBRUSH b=CreateSolidBrush(g1),b2=CreateSolidBrush(env(RGB(95,178,104)));
  HGDIOBJ o=SelectObject(dc,b);
  SelectObject(dc,GetStockObject(NULL_PEN));
  Ellipse(dc,ir(cx-r),ir(cy-hs-r),ir(cx+r),ir(cy-hs+r));
  SelectObject(dc,b2);
  Ellipse(dc,ir(cx-r*.35-r*.62),ir(cy-hs-r*.35-r*.62),ir(cx-r*.35+r*.62),ir(cy-hs-r*.35+r*.62));
  SelectObject(dc,o);DeleteObject(b);DeleteObject(b2);
}
static void drawGround(HDC dc,int i,int j){
  double cx,cy;project(i,j,&cx,&cy);double z=g.z,ww=TW*.5*z,hh=TH*.5*z;
  COLORREF base=(i+j)%2==0?RGB(142,198,124):RGB(136,192,118);
  POINT p[4];diamond(p,cx,cy,ww,hh);
  polygon(dc,p,4,env(shade(base,(rnd(i,j,3)-.5)*.055)),g.grid?RGB(120,158,108):0);
  if(z>.55&&rnd(i,j,11)>.86){
    for(int q=0;q<3;q++){
      double ox=(rnd(i,j,20+q)-.5)*ww*.9,oy=(rnd(i,j,30+q)-.5)*hh*.9;
      fillR(dc,ir(cx+ox),ir(cy+oy),ir(cx+ox+1.4*z),ir(cy+oy+1.4*z),env(RGB(168,214,143)));
    }
  }
}
static void drawRoad(HDC dc,int i,int j,double cx,double cy){
  double z=g.z,ww=TW*.5*z,hh=TH*.5*z,halfW=TW*z*.155;
  COLORREF surf=env(RGB(89,99,111)),edge=env(RGB(70,79,90)),line=env(RGB(230,238,246));
  POINT p[4];
  if(z<.4){diamond(p,cx,cy,ww,hh);polygon(dc,p,4,surf,0);return;}
  static const int d[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
  double mx[4]={cx+ww*.5,cx-ww*.5,cx-ww*.5,cx+ww*.5};
  double my[4]={cy+hh*.5,cy-hh*.5,cy+hh*.5,cy-hh*.5};
  int links=0;
  for(int k=0;k<4;k++){
    Cell *q=at(i+d[k][0],j+d[k][1]);
    if(!q||!q->has||q->id!=ID_ROAD)continue;
    links++;
    double vx=mx[k]-cx,vy=my[k]-cy,len=sqrt(vx*vx+vy*vy);
    double nx=-vy/len*halfW,ny=vx/len*halfW;
    p[0].x=ir(cx+nx);p[0].y=ir(cy+ny);p[1].x=ir(mx[k]+nx);p[1].y=ir(my[k]+ny);
    p[2].x=ir(mx[k]-nx);p[2].y=ir(my[k]-ny);p[3].x=ir(cx-nx);p[3].y=ir(cy-ny);
    polygon(dc,p,4,surf,0);
    seg(dc,cx+nx*.98,cy+ny*.98,mx[k]+nx*.98,my[k]+ny*.98,edge,1);
    seg(dc,cx-nx*.98,cy-ny*.98,mx[k]-nx*.98,my[k]-ny*.98,edge,1);
    double s[2][2]={{.30,.46},{.60,.78}};
    for(int q2=0;q2<2;q2++)seg(dc,cx+vx*s[q2][0],cy+vy*s[q2][0],cx+vx*s[q2][1],cy+vy*s[q2][1],line,1);
  }
  diamond(p,cx,cy,ww*.31,hh*.31);polygon(dc,p,4,surf,0);
  if(!links){diamond(p,cx,cy,ww*.5,hh*.5);polygon(dc,p,4,env(RGB(101,111,123)),0);
    diamond(p,cx,cy,ww*.31,hh*.31);polygon(dc,p,4,surf,0);}
  if(g.night){
    HBRUSH b=CreateSolidBrush(env(RGB(255,217,133)));HGDIOBJ o=SelectObject(dc,b);
    SelectObject(dc,GetStockObject(NULL_PEN));
    Ellipse(dc,ir(cx+ww*.2-1.5*z),ir(cy-hh*.2-1.5*z),ir(cx+ww*.2+1.5*z),ir(cy-hh*.2+1.5*z));
    SelectObject(dc,o);DeleteObject(b);
  }
}
static void drawWindows(HDC dc,double cx,double cy,double ww,double hh,double H,Cell *c,const Def *d){
  double z=g.z;if(z<.42)return;
  int rows=(int)clampd(floor(H/(11*z)),1,22),cols=(int)clampd(floor(ww/(7*z)),2,6);
  for(int f=0;f<2;f++){
    double ox=(f==0?cx+ww:cx-ww),ex=(f==0?-ww:ww),ey=hh,oy=cy-H;
    for(int r=0;r<rows;r++)for(int q=0;q<cols;q++){
      int lit=rnd((int)(c->seed&0xffff),r*31+q*7+f*101,7)>.42;
      COLORREF col;
      if(g.night)col=lit?RGB(255,212,120):RGB(43,61,85);
      else col=lit?RGB(190,224,240):RGB(74,110,134);
      double s0=.07+q*.86/cols,s1=s0+.86/cols*.62,t0=.05+r*.9/rows,t1=t0+.9/rows*.52;
      POINT p[4];
      p[0].x=ir(ox+ex*s0);p[0].y=ir(oy+ey*s0+H*t0);
      p[1].x=ir(ox+ex*s1);p[1].y=ir(oy+ey*s1+H*t0);
      p[2].x=ir(ox+ex*s1);p[2].y=ir(oy+ey*s1+H*t1);
      p[3].x=ir(ox+ex*s0);p[3].y=ir(oy+ey*s0+H*t1);
      polygon(dc,p,4,col,0);
    }
  }
}
static void drawBuilding(HDC dc,int i,int j,Cell *c){
  const Def *d=&DEFS[c->id];double cx,cy;project(i,j,&cx,&cy);double z=g.z;
  if(c->id==ID_ROAD){drawRoad(dc,i,j,cx,cy);return;}
  double ww=TW*.5*z*d->w,hh=TH*.5*z*d->w;POINT p[4];
  if(d->type==TY_PARK){
    diamond(p,cx,cy,ww*.98,hh*.98);polygon(dc,p,4,env(RGB(90,168,98)),0);
    diamond(p,cx,cy,ww*.6,hh*.6);polygon(dc,p,4,env(RGB(196,204,166)),0);
    drawTree(dc,cx-ww*.35,cy-hh*.1,z*.75,c->seed);
    drawTree(dc,cx+ww*.38,cy+hh*.25,z*.66,c->seed+3);
    drawTree(dc,cx+ww*.05,cy-hh*.5,z*.58,c->seed+7);
    if(c->lvl>1)drawTree(dc,cx-ww*.5,cy+hh*.35,z*.55,c->seed+11);
    return;
  }
  double anim=clampd((g.anim-c->born)/420,0,1),ease=1-pow(1-anim,3);
  double H=d->h*z*lvlScale(c->lvl)*ease;
  if(H<1)return;
  COLORREF base=d->col;
  /* 阴影 */
  p[0].x=ir(cx+ww*.25+H*.16);p[0].y=ir(cy+hh*.1+H*.07);
  p[1].x=ir(cx+ww*1.05+H*.16);p[1].y=ir(cy+hh*.45+H*.07);
  p[2].x=ir(cx+ww*.25+H*.16);p[2].y=ir(cy+hh*.8+H*.07);
  p[3].x=ir(cx-ww*.55+H*.16);p[3].y=ir(cy+hh*.45+H*.07);
  { HBRUSH b=CreateSolidBrush(g.night?RGB(10,16,30):RGB(90,120,88));
    HGDIOBJ o=SelectObject(dc,b);SelectObject(dc,GetStockObject(NULL_PEN));
    Polygon(dc,p,4);SelectObject(dc,o);DeleteObject(b); }
  double Tx=cx,Ty=cy-hh,Rx=cx+ww,Ry=cy,Bx=cx,By=cy+hh,Lx=cx-ww,Ly=cy;
  p[0].x=ir(Rx);p[0].y=ir(Ry);p[1].x=ir(Bx);p[1].y=ir(By);
  p[2].x=ir(Bx);p[2].y=ir(By-H);p[3].x=ir(Rx);p[3].y=ir(Ry-H);
  polygon(dc,p,4,env(shade(base,-.20)),0);
  p[0].x=ir(Bx);p[0].y=ir(By);p[1].x=ir(Lx);p[1].y=ir(Ly);
  p[2].x=ir(Lx);p[2].y=ir(Ly-H);p[3].x=ir(Bx);p[3].y=ir(By-H);
  polygon(dc,p,4,env(shade(base,-.37)),0);
  if(d->h>=20)drawWindows(dc,cx,cy,ww,hh,H,c,d);
  p[0].x=ir(Tx);p[0].y=ir(Ty-H);p[1].x=ir(Rx);p[1].y=ir(Ry-H);
  p[2].x=ir(Bx);p[2].y=ir(By-H);p[3].x=ir(Lx);p[3].y=ir(Ly-H);
  polygon(dc,p,4,env(shade(base,.24)),env(RGB(150,168,186)));
  if(d->type==TY_POWER){
    seg(dc,cx+ww*.2,cy-H-hh*.1,cx+ww*.2,cy-H-16*z,env(RGB(215,221,230)),2);
    if(anim>.9){HBRUSH b=CreateSolidBrush(env(RGB(225,232,240)));HGDIOBJ o=SelectObject(dc,b);
      double t=fmod(g.anim*.0006+c->seed,1.0),rr=(3+t*7)*z;
      Ellipse(dc,ir(cx+ww*.2+t*8*z-rr),ir(cy-H-18*z-t*22*z-rr),ir(cx+ww*.2+t*8*z+rr),ir(cy-H-18*z-t*22*z+rr));
      SelectObject(dc,o);DeleteObject(b);}
  }
  if(d->h>=100){
    seg(dc,cx,cy-H-hh*.5,cx,cy-H-20*z,env(RGB(207,217,230)),1);
    COLORREF red=(g.night&&sin(g.anim*.004+c->seed)>.2)?RGB(255,93,93):RGB(216,91,91);
    HBRUSH b=CreateSolidBrush(red);HGDIOBJ o=SelectObject(dc,b);
    SelectObject(dc,GetStockObject(NULL_PEN));
    Ellipse(dc,ir(cx-2.1*z),ir(cy-H-21*z-2.1*z),ir(cx+2.1*z),ir(cy-H-21*z+2.1*z));
    SelectObject(dc,o);DeleteObject(b);
  }
  if(d->type==TY_SERVICE){
    COLORREF cc=(c->id==ID_HOSPITAL||c->id==ID_FIRE)?RGB(224,90,80):RGB(77,132,200);
    fillR(dc,ir(cx-3.4*z),ir(cy-H-3.4*z),ir(cx+3.4*z),ir(cy-H+3.4*z),env(RGB(242,245,248)));
    fillR(dc,ir(cx-1*z),ir(cy-H-2.6*z),ir(cx+1*z),ir(cy-H+2.6*z),env(cc));
    fillR(dc,ir(cx-2.6*z),ir(cy-H-1*z),ir(cx+2.6*z),ir(cy-H+1*z),env(cc));
  }
  if(c->lvl>1&&anim>.95)for(int q=0;q<c->lvl-1;q++)
    fillR(dc,ir(cx-ww*.7+q*4*z),ir(cy-H-6*z),ir(cx-ww*.7+q*4*z+2.6*z),ir(cy-H-3.4*z),env(RGB(255,220,130)));
  if(!c->active){
    HBRUSH b=CreateSolidBrush(RGB(255,120,120));HGDIOBJ o=SelectObject(dc,b);
    SelectObject(dc,GetStockObject(NULL_PEN));
    Ellipse(dc,ir(cx-3*z),ir(cy-H-8*z-3*z),ir(cx+3*z),ir(cy-H-8*z+3*z));
    SelectObject(dc,o);DeleteObject(b);
  }
}
static void drawCarsAt(HDC dc,int i,int j){
  double z=g.z;
  for(int k=0;k<carCount;k++){
    Car *c=&cars[k];if(c->i!=i||c->j!=j)continue;
    double off=c->t-.5,sx,sy;
    project(c->i+c->dx*off+.12*c->dy,c->j+c->dy*off-.12*c->dx,&sx,&sy);
    POINT p[4];
    p[0].x=ir(sx-3.4*z);p[0].y=ir(sy-1.6*z);p[1].x=ir(sx+3.4*z);p[1].y=ir(sy-1.6*z);
    p[2].x=ir(sx+3.4*z);p[2].y=ir(sy+1.6*z);p[3].x=ir(sx-3.4*z);p[3].y=ir(sy+1.6*z);
    polygon(dc,p,4,env(c->col),0);
    if(g.night)fillR(dc,ir(sx+2.6*z),ir(sy-1*z),ir(sx+4*z),ir(sy+1*z),RGB(255,230,150));
  }
}
static void drawHover(HDC dc){
  if(!hasHover||panning)return;
  Cell *c=at(g.hoverI,g.hoverJ);if(!c)return;
  double cx,cy;project(g.hoverI,g.hoverJ,&cx,&cy);double z=g.z,ww=TW*.5*z,hh=TH*.5*z;
  const Def *d=&DEFS[g.tool];int ok=1;
  if(g.tool==ID_BULLDOZE)ok=c->has||c->tree;
  else if(g.tool==ID_INSPECT)ok=c->has;
  else ok=!c->has&&(g.sandbox||g.money>=d->cost);
  COLORREF edge=ok?RGB(97,216,164):RGB(255,110,110);
  POINT p[4];diamond(p,cx,cy,ww,hh);polygon(dc,p,4,0,edge);
  if(!ok||g.tool==ID_BULLDOZE||g.tool==ID_INSPECT)return;
  double H=d->h*z;if(H<=2)return;
  double w2=ww*(d->w?d->w:.8),h2=hh*(d->w?d->w:.8);
  double T[2]={cx,cy-h2-H},R[2]={cx+w2,cy-H},B[2]={cx,cy+h2-H},L[2]={cx-w2,cy-H};
  double T2[2]={cx,cy-h2},R2[2]={cx+w2,cy},B2[2]={cx,cy+h2},L2[2]={cx-w2,cy};
  seg(dc,T[0],T[1],R[0],R[1],edge,1);seg(dc,R[0],R[1],B[0],B[1],edge,1);
  seg(dc,B[0],B[1],L[0],L[1],edge,1);seg(dc,L[0],L[1],T[0],T[1],edge,1);
  seg(dc,T[0],T[1],T2[0],T2[1],edge,1);seg(dc,R[0],R[1],R2[0],R2[1],edge,1);
  seg(dc,B[0],B[1],B2[0],B2[1],edge,1);seg(dc,L[0],L[1],L2[0],L2[1],edge,1);
}
static void drawBase(HDC dc){
  double A[2],B[2],C[2],D[2];
  project(-.5,-.5,&A[0],&A[1]);project(GRID-.5,-.5,&B[0],&B[1]);
  project(GRID-.5,GRID-.5,&C[0],&C[1]);project(-.5,GRID-.5,&D[0],&D[1]);
  double dy=16*g.z;POINT p[4];
  p[0].x=ir(A[0]);p[0].y=ir(A[1]+dy);p[1].x=ir(B[0]);p[1].y=ir(B[1]+dy);
  p[2].x=ir(C[0]);p[2].y=ir(C[1]+dy);p[3].x=ir(D[0]);p[3].y=ir(D[1]+dy);
  polygon(dc,p,4,env(RGB(64,96,60)),0);
  p[0].x=ir(D[0]);p[0].y=ir(D[1]);p[1].x=ir(C[0]);p[1].y=ir(C[1]);
  p[2].x=ir(C[0]);p[2].y=ir(C[1]+dy);p[3].x=ir(D[0]);p[3].y=ir(D[1]+dy);
  polygon(dc,p,4,env(RGB(74,107,67)),0);
  p[0].x=ir(C[0]);p[0].y=ir(C[1]);p[1].x=ir(B[0]);p[1].y=ir(B[1]);
  p[2].x=ir(B[0]);p[2].y=ir(B[1]+dy);p[3].x=ir(C[0]);p[3].y=ir(C[1]+dy);
  polygon(dc,p,4,env(RGB(56,84,58)),0);
  p[0].x=ir(A[0]);p[0].y=ir(A[1]);p[1].x=ir(B[0]);p[1].y=ir(B[1]);
  p[2].x=ir(C[0]);p[2].y=ir(C[1]);p[3].x=ir(D[0]);p[3].y=ir(D[1]);
  polygon(dc,p,4,env(RGB(122,176,105)),0);
}
static void renderMap(HDC dc){
  int i0,i1,j0,j1;viewRange(&i0,&i1,&j0,&j1);
  drawBase(dc);
  for(int sum=i0+j0;sum<=i1+j1;sum++){
    int lo=(sum-j1>i0?sum-j1:i0),hi=(sum-j0<i1?sum-j0:i1);
    for(int i=lo;i<=hi;i++){
      int j=sum-i;if(j<j0||j>j1)continue;
      double cx,cy;project(i,j,&cx,&cy);
      if(cx<-90||cx>W+90||cy<-300*g.z||cy>H+120)continue;
      Cell *c=&cells[j*GRID+i];
      drawGround(dc,i,j);
      if(c->has)drawBuilding(dc,i,j,c);
      else if(c->tree)drawTree(dc,cx,cy,g.z,(unsigned)(rnd(i,j,5)*1000)+(i*7+j));
      drawCarsAt(dc,i,j);
    }
  }
  drawHover(dc);
}

/* ============================ UI 布局 ============================ */
#define LEFT_X 14
#define LEFT_Y 82
#define LEFT_W 212
#define BTN_W 60
#define BTN_H 54
#define GAP 4
#define ROW_H (BTN_H+5)
#define PANEL_B (H-12)          /* 左工具面板底边：底部提示条只占右侧，左侧可用满高 */
static void buildFlat(void){
  int row=0,k=0;
  for(int gi=0;gi<5;gi++){
    row++;
    for(int q=0;q<GROUPS[gi].n;q++){
      int id=GROUPS[gi].ids[q];
      flatList[k++]=id;flatRow[id]=row+q/3;flatCol[id]=q%3;
    }
    row+=(GROUPS[gi].n+2)/3;
  }
  flatN=k;totalRows=row;
}
static int contentY(void){ return LEFT_Y+12+20-g.toolScroll; }
static int panelMaxScroll(void){
  int contentH=totalRows*ROW_H+3*20+4*28+60;
  int viewH=PANEL_B-LEFT_Y-16;
  int m=contentH-viewH; return m<0?0:m;
}
static void toolRect(int id,RECT *r){
  r->left=LEFT_X+12+flatCol[id]*(BTN_W+GAP);
  r->top=contentY()+flatRow[id]*ROW_H;
  r->right=r->left+BTN_W;r->bottom=r->top+BTN_H;
}
static int optionBase(void){ return contentY()+totalRows*ROW_H+8; }
static void optRect(int k,RECT *r){
  r->left=LEFT_X+12;r->top=optionBase()+k*20;r->right=LEFT_X+LEFT_W-12;r->bottom=r->top+19;
}
static void cityBtnRect(int k,RECT *r){
  r->left=LEFT_X+12;r->top=optionBase()+3*20+8+k*28;
  r->right=LEFT_X+LEFT_W-12;r->bottom=r->top+24;
}
static void topBtnRect(int k,RECT *r){
  int bw=58,gap=6,x0=W-14-(5*bw+4*gap);
  r->left=x0+k*(bw+gap);r->top=22;r->right=r->left+bw;r->bottom=58;
}
static void briefRect(RECT *r){ r->left=W-14-300;r->top=H-60-268;r->right=W-14;r->bottom=H-60; }
static void briefOptRect(int k,RECT *r){
  RECT b;briefRect(&b);r->left=b.left+14;r->top=b.bottom-96+k*42;r->right=b.right-14;r->bottom=r->top+38;
}
static void cardRect(RECT *r){
  double cx,cy;project(g.selI,g.selJ,&cx,&cy);
  int maxTop=H-310;if(maxTop<76)maxTop=76;
  r->left=(int)clampd(cx+34,8,W-274);r->top=(int)clampd(cy-150,76,maxTop);
  r->right=r->left+260;r->bottom=r->top+292;  /* 底部升级/拆除按钮需要 278px */
}
static void modalRect(RECT *r){
  int w=560,h=560;if(W<w+40)w=W-40;if(H<h+40)h=H-40;
  r->left=(W-w)/2;r->top=(H-h)/2;r->right=r->left+w;r->bottom=r->top+h;
}
static int inR(const RECT *r,int x,int y){ return x>=r->left&&x<=r->right&&y>=r->top&&y<=r->bottom; }
static void panel(HDC dc,RECT r){
  fillR(dc,r.left,r.top,r.right,r.bottom,RGB(16,24,40));
  frameR(dc,r.left,r.top,r.right,r.bottom,RGB(52,68,92),12);
}

/* ---------- 各部分 UI ---------- */
static void drawToolIcon(HDC dc,int x,int y,int id){
  const Def *d=&DEFS[id];POINT p[4];
  if(id==ID_ROAD){
    p[0].x=x-11;p[0].y=y-2;p[1].x=x+11;p[1].y=y-8;p[2].x=x+11;p[2].y=y+2;p[3].x=x-11;p[3].y=y+8;
    polygon(dc,p,4,RGB(89,99,111),RGB(140,153,168));
    seg(dc,x-6,y+1,x+6,y-4,RGB(235,242,248),1);return;
  }
  if(id==ID_INSPECT){
    HBRUSH b=CreateSolidBrush(RGB(60,90,130));HGDIOBJ o=SelectObject(dc,b);
    SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,RGB(127,184,255));
    Ellipse(dc,x-9,y-10,x+5,y+4);SelectObject(dc,o);DeleteObject(b);
    seg(dc,x+4,y+3,x+11,y+10,RGB(127,184,255),2);return;
  }
  if(id==ID_BULLDOZE){
    seg(dc,x-9,y-9,x+9,y+9,RGB(224,107,107),2);seg(dc,x+9,y-9,x-9,y+9,RGB(224,107,107),2);return;
  }
  if(id==ID_PARK){
    HBRUSH b=CreateSolidBrush(RGB(95,178,104));HGDIOBJ o=SelectObject(dc,b);
    SelectObject(dc,GetStockObject(NULL_PEN));
    Ellipse(dc,x-9,y-13,x+7,y+2);fillR(dc,x-2,y,x+1,y+9,RGB(122,91,61));
    SelectObject(dc,o);DeleteObject(b);return;
  }
  int h=d->h>=200?15:d->h>=120?13:d->h>=80?11:d->h>=50?9:7;
  int bx=x,by=y+6;
  COLORREF top=shade(d->col,.24),lft=shade(d->col,-.36),rgt=shade(d->col,-.18);
  p[0].x=bx-10;p[0].y=by-h;p[1].x=bx;p[1].y=by+5-h;p[2].x=bx;p[2].y=by+5;p[3].x=bx-10;p[3].y=by;
  polygon(dc,p,4,lft,0);
  p[0].x=bx;p[0].y=by+5-h;p[1].x=bx+10;p[1].y=by-h;p[2].x=bx+10;p[2].y=by;p[3].x=bx;p[3].y=by+5;
  polygon(dc,p,4,rgt,0);
  p[0].x=bx;p[0].y=by-5-h;p[1].x=bx+10;p[1].y=by-h;p[2].x=bx;p[2].y=by+5-h;p[3].x=bx-10;p[3].y=by-h;
  polygon(dc,p,4,top,0);
  if(d->h>=140)seg(dc,bx,by-5-h,bx,by-10-h,RGB(207,217,230),1);
}
static void drawDemand(HDC dc,int x,int y,const char *name,double v,COLORREF c){
  txt(dc,x,y,name,RGB(157,176,201),fntS);
  const char *s=v>.25?"需求旺盛":(v<-.25?"趋于饱和":"平稳");
  txt(dc,x+130,y,s,RGB(157,176,201),fntS);
  fillR(dc,x,y+17,x+186,y+23,RGB(40,54,74));
  int w=(int)((v+1)*50)/100.0*186;if(w<0)w=0;if(w>186)w=186;
  fillR(dc,x,y+17,x+w,y+23,c);
}
static void drawUI(HDC dc){
  RECT r;
  /* 顶栏 */
  r.left=14;r.top=12;r.right=W-14;r.bottom=70;panel(dc,r);
  fillR(dc,24,22,60,58,RGB(90,210,164));
  txt(dc,30,30,"CS",RGB(8,32,58),fntB);
  txt(dc,70,20,"自由造城",RGB(234,241,250),fntN);
  txt(dc,70,40,"岚湾南岸 · 2026",RGB(157,176,201),fntS);
  {
    char b[128];int sx=240;
    if(W>1180){
      const char *labels[5]={"资金","常住人口","日期","市民满意度","电力"};
      char vals[5][128];
      if(g.sandbox)snprintf(vals[0],128,"∞ %s",money(g.money,nb(),192));else money(g.money,vals[0],sizeof(vals[0]));
      snprintf(vals[1],128,"%s 人",cnum(g.pop,nb()));
      snprintf(vals[2],128,"%d年%d月",2026+g.months/12,g.months%12+1);
      snprintf(vals[3],128,"%d%%",(int)st.happy);
      snprintf(vals[4],128,"%s / %s",cnum(st.use,nb()),cnum(st.gen,nb()));
      int sw=(W-14-(5*58+4*6)-240)/5;if(sw<86)sw=86;
      for(int k=0;k<5;k++){
        int x=sx+k*sw;
        txt(dc,x,20,labels[k],RGB(157,176,201),fntS);
        txt(dc,x,36,vals[k],k==3?(st.happy<45?RGB(255,126,126):RGB(97,216,164)):RGB(234,241,250),fntN);
      }
    }
  }
  {
    const char *names[5]={"1×","夜晚","全览","纪事","?"};
    char sp[16];snprintf(sp,16,g.speed==0?"暂停":(g.speed==1?"1×":(g.speed==2?"2×":"4×")));
    names[0]=sp;names[1]=g.night?"白天":"夜晚";
    for(int k=0;k<5;k++){
      topBtnRect(k,&r);
      int on=(k==0&&g.speed>1)||(k==1&&g.night);
      fillR(dc,r.left,r.top,r.right,r.bottom,on?RGB(35,86,72):RGB(34,46,66));
      frameR(dc,r.left,r.top,r.right,r.bottom,RGB(70,88,112),7);
      int tw=textW(dc,names[k],fntS);
      txt(dc,r.left+(r.right-r.left-tw)/2,r.top+9,names[k],on?RGB(185,244,217):RGB(234,241,250),fntS);
    }
  }
  /* 左工具面板 */
  r.left=LEFT_X;r.top=LEFT_Y;r.right=LEFT_X+LEFT_W;r.bottom=PANEL_B;panel(dc,r);
  HRGN clip=CreateRectRgn(LEFT_X+2,LEFT_Y+2,LEFT_X+LEFT_W-2,PANEL_B-2);
  SelectClipRgn(dc,clip);
  txt(dc,LEFT_X+12,LEFT_Y+4,"建造工具",RGB(157,176,201),fntS);
  txt(dc,LEFT_X+126,LEFT_Y+4,"滚轮 · 拖拽",RGB(111,130,157),fntS);
  for(int gi=0;gi<5;gi++){
    int y=contentY()+(totalRows-0)*0;/* 组标题位置由行号推算 */
    int firstRow=0,cnt=0;
    for(int q=0;q<gi;q++)cnt+=1+(GROUPS[q].n+2)/3;
    firstRow=cnt;
    y=contentY()+firstRow*ROW_H+2;
    txt(dc,LEFT_X+12,y,GROUPS[gi].name,RGB(157,176,201),fntS);
  }
  for(int k=0;k<flatN;k++){
    int id=flatList[k];toolRect(id,&r);
    if(r.bottom<LEFT_Y||r.top>PANEL_B)continue;
    int sel=(g.tool==id);
    fillR(dc,r.left,r.top,r.right,r.bottom,sel?RGB(31,80,64):RGB(30,42,60));
    frameR(dc,r.left,r.top,r.right,r.bottom,sel?RGB(97,216,164):RGB(58,74,98),7);
    drawToolIcon(dc,r.left+BTN_W/2,r.top+18,id);
    int tw=textW(dc,DEFS[id].name,fntS);
    txt(dc,r.left+(BTN_W-tw)/2,r.top+33,DEFS[id].name,RGB(234,241,250),fntS);
    char price[64];
    if(DEFS[id].cost)snprintf(price,64,"¥%s",cnum(DEFS[id].cost,nb()));
    else snprintf(price,64,"%s",id==ID_BULLDOZE?"返还30%":"看档案");
    tw=textW(dc,price,fntT);
    txt(dc,r.left+(BTN_W-tw)/2,r.top+45,price,RGB(255,204,115),fntT);
  }
  {
    const char *opts[3]={"无限资金 · 自由沙盒","自动昼夜循环","显示地块网格"};
    int vals[3]={g.sandbox,g.autoNight,g.grid};
    for(int k=0;k<3;k++){
      optRect(k,&r);
      fillR(dc,r.left,r.top+3,r.left+12,r.top+15,RGB(24,34,50));
      frameR(dc,r.left,r.top+3,r.left+12,r.top+15,RGB(90,110,140),2);
      if(vals[k])fillR(dc,r.left+3,r.top+6,r.left+9,r.top+12,RGB(97,216,164));
      txt(dc,r.left+18,r.top+1,opts[k],RGB(157,176,201),fntS);
    }
    const char *bn[4]={"保存进度","读取进度","生成示范街区","清空地图"};
    for(int k=0;k<4;k++){
      cityBtnRect(k,&r);
      fillR(dc,r.left,r.top,r.right,r.bottom,RGB(34,46,66));
      frameR(dc,r.left,r.top,r.right,r.bottom,RGB(70,88,112),7);
      int tw=textW(dc,bn[k],fntS);
      txt(dc,r.left+(r.right-r.left-tw)/2,r.top+5,bn[k],RGB(215,228,244),fntS);
    }
  }
  SelectClipRgn(dc,NULL);DeleteObject(clip);
  { /* 左面板滚动条：让「设置 / 存读档」在下方这件事看得见 */
    int ms=panelMaxScroll();
    if(ms>0){
      int tx=LEFT_X+LEFT_W-7,tt=LEFT_Y+24,tb=PANEL_B-6;
      fillR(dc,tx,tt,tx+3,tb,RGB(28,40,58));
      double visible=(tb-tt)/(double)(ms+tb-tt);
      int th=(int)((tb-tt)*visible);if(th<20)th=20;if(th>tb-tt)th=tb-tt;
      int ty=tt+(int)((tb-tt-th)*(g.toolScroll/(double)ms));
      fillR(dc,tx,ty,tx+3,ty+th,RGB(97,140,174));
    }
  }
  /* 右信息面板 */
  if(W>1050){
    r.left=W-14-232;r.top=82;r.right=W-14;r.bottom=(H-150<570?H-150:570);panel(dc,r);
    int x=r.left+12,y=r.top+12;
    txt(dc,x,y,"城市概况",RGB(157,176,201),fntS);y+=22;
    char b[128];
    const char *lab[6]={"月度收入","月度支出","净现金流","建筑 / 道路","就业岗位","供电率"};
    char val[6][128];
    snprintf(val[0],128,"+%s",money(st.income,nb(),192));
    snprintf(val[1],128,"-%s",money(st.expense,nb(),192));
    money(st.net,val[2],sizeof(val[2]));
    snprintf(val[3],128,"%d / %d",st.buildings,st.roads);
    snprintf(val[4],128,"%d",st.jobsNum);
    snprintf(val[5],128,"%d%%",(int)(st.ratio*100));
    for(int k=0;k<6;k++){
      txt(dc,x,y,lab[k],RGB(157,176,201),fntS);
      int tw=textW(dc,val[k],fntS);
      txt(dc,r.right-12-tw,y,val[k],k==2?(st.net>=0?RGB(97,216,164):RGB(255,126,126)):RGB(234,241,250),fntS);
      y+=20;
    }
    y+=8;txt(dc,x,y,"发展需求",RGB(157,176,201),fntS);y+=20;
    drawDemand(dc,x,y,"住宅",st.rD,RGB(126,214,168));y+=30;
    drawDemand(dc,x,y,"商业",st.cD,RGB(127,184,255));y+=30;
    drawDemand(dc,x,y,"办公",st.oD,RGB(224,185,120));y+=38;
    txt(dc,x,y,"城市动态",RGB(157,176,201),fntS);y+=20;
    for(int k=0;k<6&&k<g.logN;k++){
      LogItem *e=&g.logs[g.logN-1-k];
      char line[300];snprintf(line,sizeof(line),"%s %s",e->d,e->t);
      RECT tr;tr.left=x;tr.top=y;tr.right=r.right-12;tr.bottom=y+32;
      para(dc,tr,line,e->tone==1?RGB(255,155,155):(e->tone==2?RGB(255,208,122):RGB(185,201,222)),fntT);
      y+=30;
    }
  }
  /* 底部提示 */
  r.left=LEFT_X+LEFT_W+18;r.right=W-14-250;if(r.right<r.left+200)r.right=r.left+200;
  r.top=H-48;r.bottom=H-12;panel(dc,r);
  {
    char hint[512];snprintf(hint,sizeof(hint),"%s · %s",DEFS[g.tool].name,DEFS[g.tool].lore);
    RECT tr;tr.left=r.left+12;tr.top=r.top+4;tr.right=r.right-12;tr.bottom=r.bottom-2;
    para(dc,tr,hint,RGB(215,228,244),fntS);
  }
  /* 查询卡片 */
  if(g.selOn){
    cardRect(&r);panel(dc,r);
    Cell *c=at(g.selI,g.selJ);
    if(c&&c->has){
      const Def *d=&DEFS[c->id];int x=r.left+12,y=r.top+10;char b[128];
      snprintf(b,128,"建筑档案 · %d-%d",g.selI+1,g.selJ+1);
      txt(dc,x,y,b,RGB(97,216,164),fntS);y+=20;
      txt(dc,x,y,d->name,RGB(234,241,250),fntB);y+=26;
      RECT tr;tr.left=x;tr.top=y;tr.right=r.right-12;tr.bottom=y+86;
      para(dc,tr,d->lore,RGB(198,213,232),fntS);y+=88;
      const char *rows[6][2];
      static char rv[6][64];
      snprintf(rv[0],64,"%s",d->group);snprintf(rv[1],64,"Lv.%d / 3",c->lvl);
      snprintf(rv[2],64,"%s",c->active?(c->eff<.99?"电力不足":"运转正常"):"未接入马路");
      money(d->cost,rv[3],sizeof(rv[3]));money(d->upkeep*lvlScale(c->lvl),rv[4],sizeof(rv[4]));
      if(d->cap)snprintf(rv[5],64,"%s 人",cnum(d->cap*lvlScale(c->lvl),nb()));
      else snprintf(rv[5],64,"%s / 月",money(d->tax*lvlScale(c->lvl),nb(),192));
      const char *lab[6]={"类型","等级","状态","造价","维护",d->cap?"居住容量":"税收"};
      for(int k=0;k<6;k++){
        txt(dc,x,y,lab[k],RGB(157,176,201),fntS);
        int tw=textW(dc,rv[k],fntS);txt(dc,r.right-12-tw,y,rv[k],RGB(234,241,250),fntS);
        y+=17;
      }
      y+=6;
      if(c->id!=ID_ROAD&&c->lvl<3){
        RECT u;u.left=x;u.top=y;u.right=x+118;u.bottom=y+26;
        fillR(dc,u.left,u.top,u.right,u.bottom,RGB(35,86,72));frameR(dc,u.left,u.top,u.right,u.bottom,RGB(97,216,164),6);
        snprintf(b,128,"升级 ¥%s",cnum(upCost(c),nb()));
        txt(dc,x+8,y+6,b,RGB(185,244,217),fntS);
      }
      RECT u2;u2.left=x+124;u2.top=y;u2.right=r.right-12;u2.bottom=y+26;
      fillR(dc,u2.left,u2.top,u2.right,u2.bottom,RGB(80,42,48));frameR(dc,u2.left,u2.top,u2.right,u2.bottom,RGB(200,100,100),6);
      snprintf(b,128,"拆除 +¥%s",cnum(d->cost*.3*lvlScale(c->lvl),nb()));
      txt(dc,u2.left+8,y+6,b,RGB(255,190,190),fntS);
      txt(dc,r.right-22,r.top+8,"×",RGB(157,176,201),fntN);
    }
  }
  /* 城市简报 */
  if(g.brief){
    briefRect(&r);panel(dc,r);
    const Event *e=&EVENTS[g.briefIdx];int x=r.left+14,y=r.top+12;
    txt(dc,x,y,e->from,RGB(97,216,164),fntS);y+=20;
    txt(dc,x,y,e->title,RGB(234,241,250),fntB);y+=28;
    RECT tr;tr.left=x;tr.top=y;tr.right=r.right-14;tr.bottom=y+86;
    para(dc,tr,e->text,RGB(198,213,232),fntS);
    for(int k=0;k<2;k++){
      RECT o;briefOptRect(k,&o);
      fillR(dc,o.left,o.top,o.right,o.bottom,RGB(34,46,66));
      frameR(dc,o.left,o.top,o.right,o.bottom,RGB(70,88,112),7);
      txt(dc,o.left+8,o.top+3,e->opt[k].label,RGB(234,241,250),fntS);
      txt(dc,o.left+8,o.top+19,e->opt[k].desc,RGB(157,176,201),fntT);
    }
  }
  /* 弹窗 */
  if(g.modal){
    fillR(dc,0,0,W,H,RGB(8,16,30));
    modalRect(&r);panel(dc,r);
    int x=r.left+26,y=r.top+22,w=r.right-r.left-52;
    if(g.modal==1){
      txt(dc,x,y,"LANWAN SOUTH BANK · 2026",RGB(97,216,164),fntS);y+=22;
      txt(dc,x,y,"自由造城",RGB(234,241,250),fntL);y+=36;
      RECT tr;tr.left=x;tr.top=y;tr.right=x+w;tr.bottom=y+104;
      para(dc,tr,"十二年前围海造出的南岸地一直空着。旧港的吊机还在，仓库拆了一半，野草长到齐膝。今年一月，市规划局把这片地交到你手上。",RGB(201,216,234),fntN);y+=108;
      fillR(dc,x,y,x+3,y+62,RGB(97,216,164));
      tr.left=x+14;tr.top=y;tr.right=x+w;tr.bottom=y+70;
      para(dc,tr,"批复只有一句话：\n「先修路，剩下的你自己定。」\n—— 岚湾市规划局 · 林工转发",RGB(230,241,255),fntN);y+=76;
      tr.left=x;tr.top=y;tr.right=x+w;tr.bottom=y+42;
      para(dc,tr,"没有关卡、没有倒计时。城市会自己长出人口、财政，和一堆需要你签字的小事。",RGB(201,216,234),fntN);y+=48;
      txt(dc,x,y,"操作要点",RGB(255,204,115),fntN);y+=24;
      tr.left=x;tr.top=y;tr.right=x+w;tr.bottom=y+112;
      para(dc,tr,"左键点击 / 拖拽：连续铺路、连排盖楼、批量拆除\n右键或中键拖动：平移视角　滚轮：缩放\n建筑必须紧挨马路才运转；用电建筑需要清洁能源站\n查询工具点建筑：看档案故事、升级到 Lv.3、拆除\n1-9 选工具 · R 马路 · X 拆除 · I 查询 · 空格 暂停 · N 昼夜 · F 全览",RGB(201,216,234),fntS);
      y+=122;
      txt(dc,x,y,"每栋楼都有自己的来历。月份推进会收到居民、施工队、报社发来的城市简报，你的每个选择都会写进「城市纪事」。",RGB(157,176,201),fntS);
      RECT b1; b1.left=x;b1.top=r.bottom-52;b1.right=x+(w-10)/2;b1.bottom=r.bottom-16;
      RECT b2; b2.left=b1.right+10;b2.top=b1.top;b2.right=x+w;b2.bottom=b1.bottom;
      fillR(dc,b1.left,b1.top,b1.right,b1.bottom,RGB(79,191,149));frameR(dc,b1.left,b1.top,b1.right,b1.bottom,RGB(120,230,190),8);
      txt(dc,b1.left+12,b1.top+9,"保留示范街区，开始建造",RGB(6,32,51),fntS);
      fillR(dc,b2.left,b2.top,b2.right,b2.bottom,RGB(34,46,66));frameR(dc,b2.left,b2.top,b2.right,b2.bottom,RGB(70,88,112),8);
      txt(dc,b2.left+22,b2.top+9,"从一片空地开始",RGB(215,228,244),fntS);
    }else{
      char b[256];
      txt(dc,x,y,"CHRONICLE · 城市纪事",RGB(97,216,164),fntS);y+=22;
      txt(dc,x,y,"岚湾南岸 · 编年",RGB(234,241,250),fntB);y+=30;
      snprintf(b,sizeof(b),"2026 年 1 月至今，%d 个月。下面是这片地上发生过的事。",g.months);
      txt(dc,x,y,b,RGB(157,176,201),fntS);y+=24;
      HRGN cl=CreateRectRgn(x,r.top+90,r.right-14,r.bottom-58);SelectClipRgn(dc,cl);
      int cy=y-g.modalScroll;
      for(int k=0;k<CHAPTER_COUNT;k++){
        int locked=k>=g.chapters;
        txt(dc,x,cy,CHAPTERS[k].t,locked?RGB(90,104,126):RGB(255,204,115),fntN);cy+=22;
        RECT tr;tr.left=x;tr.top=cy;tr.right=x+w;tr.bottom=cy+100;
        if(locked){char h[128];snprintf(h,128,"尚未解锁 · %s",k==g.chapters?
          (k==0?"先铺下第一条马路":k==1?"把路连成网（14 段以上）":k==2?"让常住人口超过 180":k==3?"建起 22 栋建筑":k==4?"盖一栋百米高楼":"让人口达到 1400"):"继续发展这座城");
          para(dc,tr,h,RGB(90,104,126),fntS);cy+=26;}
        else{para(dc,tr,CHAPTERS[k].p,RGB(174,191,213),fntS);cy+=72;}
        cy+=8;
      }
      txt(dc,x,cy,"简报与回执",RGB(255,204,115),fntN);cy+=24;
      for(int k=0;k<g.logN&&k<20;k++){
        LogItem *e=&g.logs[g.logN-1-k];
        char line[300];snprintf(line,sizeof(line),"%s  %s",e->d,e->t);
        RECT tr;tr.left=x;tr.top=cy;tr.right=x+w;tr.bottom=cy+34;
        para(dc,tr,line,RGB(174,191,213),fntS);cy+=30;
      }
      SelectClipRgn(dc,NULL);DeleteObject(cl);
      RECT bc;bc.left=x;bc.top=r.bottom-52;bc.right=x+w;bc.bottom=r.bottom-16;
      fillR(dc,bc.left,bc.top,bc.right,bc.bottom,RGB(79,191,149));
      frameR(dc,bc.left,bc.top,bc.right,bc.bottom,RGB(120,230,190),8);
      txt(dc,(bc.left+bc.right)/2-28,bc.top+9,"回到城市",RGB(6,32,51),fntS);
    }
  }
  /* toast */
  if(nowms()<toastUntil&&toastMsg[0]){
    int tw=textW(dc,toastMsg,fntN);int bw=tw+32;
    r.left=(W-bw)/2;r.top=78;r.right=r.left+bw;r.bottom=r.top+32;
    fillR(dc,r.left,r.top,r.right,r.bottom,RGB(12,22,38));
    frameR(dc,r.left,r.top,r.right,r.bottom,RGB(80,110,140),12);
    txt(dc,r.left+16,r.top+7,toastMsg,RGB(230,241,255),fntN);
  }
}
static void renderAll(HDC dc){
  /* 天空渐变 */
  COLORREF a,b;
  if(g.night){a=RGB(8,15,38);b=RGB(29,53,80);}else{a=RGB(168,215,239);b=RGB(233,243,230);}
  for(int y=0;y<H;y+=4){
    double t=y/(double)H;
    COLORREF c=RGB((BYTE)(GetRValue(a)+(GetRValue(b)-GetRValue(a))*t),
                   (BYTE)(GetGValue(a)+(GetGValue(b)-GetGValue(a))*t),
                   (BYTE)(GetBValue(a)+(GetBValue(b)-GetBValue(a))*t));
    fillR(dc,0,y,W,(y+4<H?y+4:H),c);
  }
  renderMap(dc);
  drawUI(dc);
}

/* ============================ 存档 / 地图 ============================ */
static void initCells(void){
  for(int j=0;j<GRID;j++)for(int i=0;i<GRID;i++){
    Cell *c=&cells[j*GRID+i];memset(c,0,sizeof(Cell));
    int center=(abs(i-GRID/2)<7&&abs(j-GRID/2)<7);
    c->tree=center?0:(rnd(i,j,7)<.075);
  }
}
static void clearMap(void){
  initCells();g.money=60000;g.pop=0;g.months=0;g.mood=0;g.extraGen=0;
  g.chapters=0;g.logN=0;g.brief=0;g.selOn=0;g.modalScroll=0;
  memset(g.seen,0,sizeof(g.seen));carCount=0;
  compute(0);
}
static void demoCity(void){
  clearMap();
  int cx=GRID/2,cy=GRID/2;
  for(int d=-6;d<=6;d++)for(int q=0;q<3;q++){
    int o=(q==0?-3:(q==1?0:3));
    Cell *a=at(cx+d,cy+o),*b=at(cx+o,cy+d);
    if(a){a->has=1;a->id=ID_ROAD;a->lvl=1;a->tree=0;a->active=1;a->eff=1;a->born=g.anim-1000;a->seed=(unsigned)(d*31+q*17+1000);}
    if(b){b->has=1;b->id=ID_ROAD;b->lvl=1;b->tree=0;b->active=1;b->eff=1;b->born=g.anim-1000;b->seed=(unsigned)(d*41+q*19+2000);}
  }
  const int plan[][3]={
    {-2,-2,ID_HOUSE},{1-2,-2,ID_APART},{1,-2,ID_SHOP},{2,-2,ID_OFFICE},
    {-2,-1,ID_PARK},{-1,-1,ID_APART},{1,-1,ID_MALL},{2,-1,ID_HOUSE},
    {-2,1,ID_RTOWER},{-1,1,ID_HOUSE},{1,1,ID_SCHOOL},{2,1,ID_HQ},
    {-2,2,ID_FIRE},{-1,2,ID_HOUSE},{1,2,ID_SHOP},{2,2,ID_PARK},
    {-5,-2,ID_HOUSE},{-5,2,ID_HOSPITAL},{5,-2,ID_PLANT},{5,2,ID_APART},
    {-2,-5,ID_HOUSE},{2,-5,ID_FACTORY},{-2,5,ID_APART},{2,5,ID_HOUSE}
  };
  for(int k=0;k<24;k++){
    int i=cx+plan[k][0],j=cy+plan[k][1];Cell *c=at(i,j);if(!c)continue;
    c->has=1;c->id=plan[k][2];c->lvl=(plan[k][2]==ID_HQ?2:1);c->tree=0;
    c->active=1;c->eff=1;c->born=g.anim-1000;c->seed=(unsigned)(k*7919+13);
  }
  g.pop=210;g.money=60000;g.months=2;g.chapters=3;
  compute(0);addLog("示范街区已交付：路与灯都通了。剩下的，交给你。",2);
  toast("示范街区已生成");
}
static void saveGame(int silent){
  wchar_t path[MAX_PATH];gamePath(SAVE_NAME,path);
  FILE *f=_wfopen(path,L"wb");if(!f){if(!silent)toast("保存失败");return;}
  int magic=0x43535931;
  fwrite(&magic,sizeof(int),1,f);
  fwrite(&g,sizeof(Game),1,f);
  fwrite(cells,sizeof(Cell),N,f);
  fclose(f);
  if(!silent)toast("进度已保存到 exe 同目录");
}
static void loadGame(void){
  wchar_t path[MAX_PATH];gamePath(SAVE_NAME,path);
  FILE *f=_wfopen(path,L"rb");if(!f){toast("还没有存档");return;}
  int magic=0;fread(&magic,sizeof(int),1,f);
  if(magic!=0x43535931){fclose(f);toast("存档版本不兼容");return;}
  Game ng;Cell nc[N];
  size_t a=fread(&ng,sizeof(Game),1,f),b=fread(nc,sizeof(Cell),N,f);
  fclose(f);
  if(a!=1||b!=N){toast("存档不完整");return;}
  g=ng;memcpy(cells,nc,sizeof(Cell)*N);
  g.selOn=0;g.brief=0;g.modal=0;carCount=0;
  compute(0);toast("进度已读取");
}

/* ============================ 交互 ============================ */
static void hitLeft(int x,int y){
  RECT r;
  if(g.modal){
    modalRect(&r);
    int w=r.right-r.left-52,bx=r.left+26;
    RECT b1; b1.left=bx;b1.top=r.bottom-52;b1.right=bx+(w-10)/2;b1.bottom=r.bottom-16;
    RECT b2; b2.left=b1.right+10;b2.top=b1.top;b2.right=bx+w;b2.bottom=b1.bottom;
    if(g.modal==1){
      if(inR(&b1,x,y)){g.modal=0;return;}
      if(inR(&b2,x,y)){clearMap();g.modal=0;toast("一片空地交给你了");return;}
    }else{
      if(inR(&b1,x,y)||inR(&b2,x,y)||(x>b1.left&&x<b2.right&&y>b1.top&&y<b1.bottom)){g.modal=0;return;}
    }
    return;
  }
  if(g.brief){for(int k=0;k<2;k++){briefOptRect(k,&r);if(inR(&r,x,y)){chooseBrief(k);return;}}}
  for(int k=0;k<5;k++){
    topBtnRect(k,&r);if(!inR(&r,x,y))continue;
    if(k==0){g.speed=g.speed==0?1:(g.speed==1?2:(g.speed==2?4:1));}
    else if(k==1)g.night=!g.night;
    else if(k==2)resetView(1);
    else if(k==3){g.modal=2;g.modalScroll=0;}
    else if(k==4)g.modal=1;
    return;
  }
  if(g.selOn){
    cardRect(&r);
    RECT close;close.left=r.right-30;close.top=r.top;close.right=r.right;close.bottom=r.top+28;
    if(inR(&close,x,y)){g.selOn=0;return;}
    Cell *c=at(g.selI,g.selJ);
    if(c&&c->has){
      int by=r.top+10+20+26+88+6*17+6;
      RECT u;u.left=r.left+12;u.top=by;u.right=u.left+118;u.bottom=by+26;
      RECT u2;u2.left=r.left+12+124;u2.top=by;u2.right=r.right-12;u2.bottom=by+26;
      if(inR(&u,x,y)&&c->id!=ID_ROAD&&c->lvl<3){upgrade(g.selI,g.selJ);return;}
      if(inR(&u2,x,y)){int old=g.tool;g.tool=ID_BULLDOZE;place(g.selI,g.selJ);g.tool=old;g.selOn=0;return;}
    }
  }
  if(x>=LEFT_X&&x<=LEFT_X+LEFT_W&&y>=LEFT_Y&&y<=PANEL_B){
    for(int k=0;k<flatN;k++){
      int id=flatList[k];toolRect(id,&r);
      if(inR(&r,x,y)){setTool(id);return;}
    }
    for(int k=0;k<3;k++){
      optRect(k,&r);if(!inR(&r,x,y))continue;
      if(k==0){g.sandbox=!g.sandbox;toast(g.sandbox?"自由沙盒：资金不再限制建造":"挑战模式：开始精打细算");}
      else if(k==1)g.autoNight=!g.autoNight;
      else if(k==2)g.grid=!g.grid;
      return;
    }
    for(int k=0;k<4;k++){
      cityBtnRect(k,&r);if(!inR(&r,x,y))continue;
      if(k==0)saveGame(0);
      else if(k==1)loadGame();
      else if(k==2){if(MessageBoxW(hwndMain,U8("用示范街区覆盖当前城市？"),U8("自由造城"),MB_OKCANCEL|MB_ICONQUESTION)==IDOK)demoCity();}
      else if(k==3){if(MessageBoxW(hwndMain,U8("确定清空整座城市？建议先保存进度。"),U8("自由造城"),MB_OKCANCEL|MB_ICONWARNING)==IDOK)clearMap();}
      return;
    }
    return;
  }
  /* 地图 */
  int i,j;
  if(pick(x,y,&i,&j)){
    painting=1;lastPI=i;lastPJ=j;place(i,j);
  }
}
static void onWheel(int x,int y,int delta){
  if(g.modal){g.modalScroll+=delta>0?-40:40;if(g.modalScroll<0)g.modalScroll=0;if(g.modalScroll>1800)g.modalScroll=1800;return;}
  if(x>=LEFT_X&&x<=LEFT_X+LEFT_W&&y>=LEFT_Y&&y<=PANEL_B){
    int maxScroll=panelMaxScroll();
    g.toolScroll+=delta>0?-40:40;
    g.toolScroll=(int)clampd(g.toolScroll,0,maxScroll);return;
  }
  double wx,wy;unproject(x,y,&wx,&wy);
  double nz=clampd(g.z*(delta>0?1.12:1/1.12),.22,2.6);
  g.z=nz;
  double a=(wx-wy),b=(wx+wy);
  g.ox=x-a*TW*.5*nz;g.oy=y-b*TH*.5*nz;
}
static LRESULT CALLBACK WndProc(HWND hw,UINT msg,WPARAM wp,LPARAM lp){
  switch(msg){
    case WM_CREATE:
      SetTimer(hw,1,40,NULL);return 0;
    case WM_SIZE:{
      W=LOWORD(lp);H=HIWORD(lp);
      if(W<400)W=400; if(H<300)H=300;   /* 最小化时不按 0 尺寸渲染 */
      /* 位图仍被选在 memDC 里，必须先销毁 DC，否则 DeleteObject 失败并泄漏 GDI 句柄 */
      if(memDC){DeleteDC(memDC);memDC=NULL;}
      if(memBM){DeleteObject(memBM);memBM=NULL;}
      HDC dc=GetDC(hw);
      memDC=CreateCompatibleDC(dc);
      memBM=CreateCompatibleBitmap(dc,W,H);
      SelectObject(memDC,memBM);ReleaseDC(hw,dc);return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
      PAINTSTRUCT ps;HDC dc=BeginPaint(hw,&ps);
      if(memDC)BitBlt(dc,0,0,W,H,memDC,0,0,SRCCOPY);
      EndPaint(hw,&ps);return 0;
    }
    case WM_TIMER:{
      static ULONGLONG last=0,lastSave=0;ULONGLONG t=GetTickCount64();
      double dt=last?fmin(.06,(t-last)/1000.0):0;last=t;g.anim=(double)t;
      if(!lastSave)lastSave=t;
      if(g.speed>0){
        double interval=1150.0/g.speed;
        if(t-g.lastSim>interval){g.lastSim=(double)t;simulate();}
        if(t-g.lastCar>230){g.lastCar=(double)t;if(rand()%100<75)spawnCar();}
        stepCars(dt*g.speed);
      }
      if(g.brief&&(double)t>g.briefUntil)chooseBrief(1);
      if(t-lastSave>60000){lastSave=t;saveGame(1);}  /* 每 60 秒自动存档 */
      if(memDC)renderAll(memDC);
      InvalidateRect(hw,NULL,FALSE);
      return 0;
    }
    case WM_LBUTTONDOWN:{
      int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
      SetCapture(hw);
      hitLeft(x,y);
      return 0;
    }
    case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:{
      panning=1;lastX=GET_X_LPARAM(lp);lastY=GET_Y_LPARAM(lp);SetCapture(hw);return 0;
    }
    case WM_MOUSEMOVE:{
      int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
      if(panning){g.ox+=x-lastX;g.oy+=y-lastY;lastX=x;lastY=y;}
      int i,j;
      if(pick(x,y,&i,&j)){hasHover=1;g.hoverI=i;g.hoverJ=j;}else hasHover=0;
      if(painting&&hasHover&&(i!=lastPI||j!=lastPJ)){lastPI=i;lastPJ=j;place(i,j);}
      return 0;
    }
    case WM_LBUTTONUP:painting=0;ReleaseCapture();return 0;
    case WM_RBUTTONUP:case WM_MBUTTONUP:panning=0;ReleaseCapture();return 0;
    case WM_MOUSEWHEEL:{
      int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp),d=(short)HIWORD(wp);
      POINT p;p.x=x;p.y=y;ScreenToClient(hw,&p);
      onWheel(p.x,p.y,d);return 0;
    }
    case WM_KEYDOWN:{
      int k=(int)wp;
      if(k==VK_ESCAPE){g.modal=0;g.selOn=0;return 0;}
      if(k==VK_SPACE){g.speed=g.speed==0?1:0;return 0;}
      if(k=='R'){setTool(ID_ROAD);return 0;}
      if(k=='X'){setTool(ID_BULLDOZE);return 0;}
      if(k=='I'||k=='Q'){setTool(ID_INSPECT);return 0;}
      if(k=='N'){g.night=!g.night;return 0;}
      if(k=='F'){resetView(1);return 0;}
      if(k=='S'&&(GetKeyState(VK_CONTROL)&0x8000)){saveGame(0);return 0;}
      if(k>='1'&&k<='9'){int n=k-'1';if(n<flatN){setTool(flatList[n]);return 0;}}
      if(k==VK_ADD||k==VK_OEM_PLUS){g.z=clampd(g.z*1.15,.22,2.6);return 0;}
      if(k==VK_SUBTRACT||k==VK_OEM_MINUS){g.z=clampd(g.z/1.15,.22,2.6);return 0;}
      return 0;
    }
    case WM_DESTROY:
      saveGame(1);
      KillTimer(hw,1);
      DeleteObject(fntS);DeleteObject(fntN);DeleteObject(fntB);DeleteObject(fntL);DeleteObject(fntT);
      if(memDC){DeleteDC(memDC);memDC=NULL;}if(memBM){DeleteObject(memBM);memBM=NULL;}
      PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(hw,msg,wp,lp);
}

/* ============================ 入口 ============================ */
static void initFonts(void){
  fntS=CreateFontW(12,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
  fntN=CreateFontW(15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
  fntB=CreateFontW(17,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
  fntL=CreateFontW(24,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
  fntT=CreateFontW(11,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei");
}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE hp,LPSTR cmd,int show){
  (void)hp;(void)cmd;
  srand((unsigned)GetTickCount());
  getDir();buildFlat();initFonts();
  memset(&g,0,sizeof(Game));
  g.money=60000;g.speed=1;g.sandbox=1;g.grid=1;g.tool=ID_ROAD;g.z=.9;
  g.anim=nowms();g.lastSim=g.anim;g.lastCar=g.anim;
  W=1100;H=760;
  initCells();resetView(0);demoCity();compute(0);
  wchar_t seenPath[MAX_PATH];gamePath(SEEN_NAME,seenPath);
  FILE *sf=_wfopen(seenPath,L"rb");
  if(!sf){g.modal=1;sf=_wfopen(seenPath,L"wb");if(sf){fputc('1',sf);fclose(sf);}}
  else fclose(sf);

  WNDCLASSW wc;memset(&wc,0,sizeof(wc));
  wc.lpfnWndProc=WndProc;wc.hInstance=hi;wc.hCursor=LoadCursor(NULL,IDC_CROSS);
  wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
  wc.lpszClassName=L"CityscapeWin";
  wc.style=CS_HREDRAW|CS_VREDRAW;
  if(!RegisterClassW(&wc))return 1;
  hwndMain=CreateWindowExW(0,L"CityscapeWin",L"自由造城 · 岚湾南岸  |  C / Win32 GDI",
    WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1160,820,NULL,NULL,hi,NULL);
  if(!hwndMain)return 1;
  ShowWindow(hwndMain,show);UpdateWindow(hwndMain);
  MSG m;
  while(GetMessageW(&m,NULL,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
  return (int)m.wParam;
}
