#include <unistd.h>
#include <dirent.h>
#include <orbis/_types/bgft.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <GoldHEN.h>
#include <SDL2/SDL.h>
#include <ntfs-3g/volume.h>
#include <ntfs-3g/device.h>
#include <ntfs-3g/dir.h>
#include <ntfs-3g/attrib.h>
#include <ntfs-3g/unistr.h>
static SDL_Window *window;
static SDL_Surface *surface,*screen;
static void show(void){
 render();SDL_BlitSurface(surface,NULL,screen,NULL);SDL_UpdateWindowSurface(window);
}
static void notice(const char *s){mode=3;snprintf(msg,sizeof msg,"%s",s);}
typedef struct ntfs_device D;
static int fd=-1,slot=-1;
static s64 cursor;
static int ropen(D*d,int flags){
 if((flags&O_ACCMODE)!=O_RDONLY){errno=EROFS;return -1;}
 fd=sceKernelOpen(d->d_name,O_RDONLY,0);
 if(fd<0)return -1;
 cursor=0;NDevSetOpen(d);NDevSetReadOnly(d);NDevSetBlock(d);return 0;
}
static int rclose(D*d){NDevClearOpen(d);int f=fd;fd=-1;return close(f);}
static s64 seekdev(D*d,s64 n,int wh){
 if(wh==SEEK_CUR){n+=cursor;wh=SEEK_SET;}
 s64 r=lseek(fd,n,wh);if(r>=0)cursor=r;return r;
}
static unsigned char chunk[1024*1024] __attribute__((aligned(4096)));
static s64 getdev(D*d,void*buf,s64 n,s64 off){
 if(off<0||n<0)return -1;
 s64 done=0;
 while(done<n){
 int skip=off%512;
 int want=n-done>sizeof(chunk)-skip?sizeof(chunk)-skip:n-done;
 if(lseek(fd,off-skip,SEEK_SET)<0)return -1;
 int got=read(fd,chunk,(want+skip+511)&~511);
 if(got<=skip)return done?done:-1;
 if(want>got-skip)want=got-skip;
 memcpy((char*)buf+done,chunk+skip,want);off+=want;done+=want;
 }return done;
}
static s64 nextdev(D*d,void*b,s64 n){s64 r=getdev(d,b,n,cursor);if(r>0)cursor+=r;return r;}
static s64 deny(D*d,const void*b,s64 n){errno=EROFS;return -1;}
static s64 denyat(D*d,const void*b,s64 n,s64 o){return deny(d,b,n);}
static int syncdev(D*d){return 0;}
static int statdev(D*d,struct stat*st){memset(st,0,sizeof *st);st->st_mode=S_IFBLK|0444;st->st_blksize=512;return 0;}
static int ctldev(D*d,unsigned long a,void*b){errno=ENOTTY;return -1;}
static struct ntfs_device_operations ops={ropen,rclose,seekdev,nextdev,deny,getdev,denyat,syncdev,statdev,ctldev};
static ntfs_volume *vol;
static uint64_t refs[64]={5};
static int saved[64];
static int fill(void*u,const ntfschar*name,int len,int type,s64 pos,MFT_REF ref,unsigned dt){
 if(type==2||MREF(ref)<16||count>=4096||!(dt==NTFS_DT_DIR||dt==NTFS_DT_REG))return 0;
 Entry *e=files+count;char *p=e->name;
 int n=ntfs_ucstombs(name,len,&p,sizeof e->name);
 if(n<1||n>=sizeof e->name)return 0;
 p[n]=0;if(!strcmp(p,".")||!strcmp(p,".."))return 0;e->kind=dt==NTFS_DT_DIR?0:n>=4&&!strcasecmp(p+n-4,".pkg")?1:2;
 if(only&&e->kind==2)return 0;
 e->ref=ref;e->size=-1;count++;return 0;
}
static int cmp(const void*a,const void*b){
 const Entry*x=a,*y=b;return x->kind!=y->kind?x->kind-y->kind:strcasecmp(x->name,y->name);
}

static int localpath(char *out,const char *leaf){
 int used=0;out[0]=0;
 for(int k=1;k<=depth+1;k++){
  const char *part=k<=depth?path[k]:leaf;
  if(!part)break;
  if(!*part||strchr(part,'/')||!strcmp(part,".")||!strcmp(part,".."))return 0;
  int len=strlen(part);if(used+len+2>1024)return 0;
  out[used++]='/';memcpy(out+used,part,len+1);used+=len;
 }
 if(!used)strcpy(out,"/");
 return 1;
}
static void localList(int at){
 char dir[1024],file[1024];count=sel=0;
 if(!localpath(dir,NULL)){notice("Folder path too long.");return;}
 DIR *d=opendir(dir);
 if(!d){notice("Cannot open this PS4 folder.");return;}
 struct dirent *ent;
 while(count<4096&&(ent=readdir(d))){
  char *name=ent->d_name;
  if(!strcmp(name,".")||!strcmp(name,"..")||(!depth&&!strcmp(name,"dev")))continue;
  struct stat st;
  if(!localpath(file,name)||lstat(file,&st)||(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)))continue;
  int n=strlen(name);
  int kind=S_ISDIR(st.st_mode)?0:n>=4&&!strcasecmp(name+n-4,".pkg")?1:2;
  if(only&&kind==2)continue;
  Entry *e=&files[count++];strcpy(e->name,name);e->kind=kind;e->size=st.st_size;e->ref=0;
 }
 closedir(d);qsort(files,count,sizeof(Entry),cmp);if(at<count)sel=at;
 if(count==4096)notice("Showing the first 4,096 entries.");
}
static void info(void){
 if(local)return;
 if(!count||!files[sel].kind)return;
 ntfs_inode*i=ntfs_inode_open(vol,files[sel].ref);if(i){files[sel].size=i->data_size;ntfs_inode_close(i);}
}
static void list(int at){
 if(local){localList(at);return;}
 count=sel=0;s64 off=0;
 ntfs_inode*i=ntfs_inode_open(vol,refs[depth]);
 if(!i){notice("Cannot read folder. Try rescanning.");return;}
 int rc=ntfs_readdir(i,&off,NULL,fill);ntfs_inode_close(i);
 if(rc<0)notice("Folder read failed. Try rescanning.");
 qsort(files,count,sizeof(Entry),cmp);if(at<count)sel=at;info();
 if(count==4096)notice("Showing the first 4,096 entries.");
}
static void unmountdrive(void){
 if(vol)ntfs_umount(vol,0);vol=NULL;device[0]=0;count=sel=depth=0;
}
static void scan(int next){
 unmountdrive();
 for(int t=0;t<20;t++){
 int k=(t+(next?slot+1:0))%20;char node[40];
 snprintf(node,40,"/dev/da%ds%d",k/5,k%5+1);if(k%5==4)node[8]=0;
 int f=sceKernelOpen(node,O_RDONLY,0);if(f<0)continue;
 int ok=read(f,chunk,512)==512&&!memcmp(chunk+3,"NTFS    ",8);close(f);
 if(!ok)continue;
 D*d=ntfs_device_alloc(node,0,&ops,NULL);if(!d)continue;
 vol=ntfs_device_mount(d,NTFS_MNT_RDONLY);
 if(!vol){if(NDevOpen(d))rclose(d);ntfs_device_free(d);continue;}
 slot=k;snprintf(device,sizeof device,"USB %d",1+k/5);list(0);return;
 }}

static int (*regStorage)(OrbisBgftDownloadParamEx*,int*);
static int (*startTask)(int);
static unsigned char heap[1048576] __attribute__((aligned(16384)));
static int initCode=-1;
static void setupInstaller(void){
 sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
 int h=sceKernelLoadStartModule("/system/common/lib/libSceBgft.sprx",0,NULL,0,NULL,NULL);
 int (*init)(OrbisBgftInitParams*)=NULL;
 if(h<0){initCode=h;return;}
 if(sceKernelDlsym(h,"sceBgftServiceIntInit",(void**)&init)||!init||
    sceKernelDlsym(h,"sceBgftServiceIntDownloadRegisterTaskByStorageEx",(void**)&regStorage)||
    sceKernelDlsym(h,"sceBgftServiceIntDownloadStartTask",(void**)&startTask))return;
 OrbisBgftInitParams args={heap,sizeof heap};initCode=init(&args);
}
static void submit(const char *file,const char *name){
 char canonical[1040],id[49]={0};unsigned char header[0x80];
 int f=open(file,O_RDONLY);
 if(f<0){notice("Package unavailable.");return;}
 int got=read(f,header,sizeof header);close(f);
 if(got!=sizeof header||memcmp(header,"\177CNT",4)){notice("Invalid package header.");return;}
 memcpy(id,header+0x40,36);
 if(strlen(id)!=36){notice("Invalid package content ID.");return;}
 snprintf(canonical,sizeof canonical,"%s%s",!strncmp(file,"/data/",6)?"/user":"",file);
 // Leave optional size and slot zero, including the 64-bit ABI padding.
 union {OrbisBgftDownloadParamEx params;unsigned char raw[192];} req;
 memset(&req,0,sizeof req);
 OrbisBgftDownloadParam *p=&req.params.params;
 p->id=id;p->entitlementType=5;p->contentUrl=canonical;p->contentName=name;
 p->iconPath="";p->playgoScenarioId="0";p->option=ORBIS_BGFT_TASK_OPT_FORCE_UPDATE;
 int task=-1,rc=regStorage(&req.params,&task);
 const char *stage="Register";
 if(!rc&&task>=0){stage="Start";rc=startTask(task);}
 else if(!rc)rc=-1;
 mode=3;
 if((U)rc==0x80990088)notice("Already installed. Existing app kept.");
 else if((U)rc==0x80990086)notice("Already queued. Check Downloads.");
 else if(rc)snprintf(msg,sizeof msg,"%s failed (0x%08X)",stage,(U)rc);
 else notice("Queued. Check Notifications > Downloads.");
 snprintf(detail,sizeof detail,"%s%s",local?"Source: ":"Copy saved: ",file);
}

static unsigned char data[1024*1024];
static void readfile(int install){
 Entry*e=files+sel;detail[0]=0;
 ntfs_inode*i=NULL;ntfs_attr*a=NULL;int src=-1;char file[1024];L total;
 if(install&&(initCode||!regStorage||!startTask)){
  mode=3;snprintf(msg,sizeof msg,"Installer unavailable (0x%08X)",(U)initCode);return;
 }
 if(local){
  struct stat st;
  if(!localpath(file,e->name)||lstat(file,&st)||!S_ISREG(st.st_mode)||(src=open(file,O_RDONLY))<0){notice("Cannot open this file.");return;}
  total=st.st_size;
 }else{
  i=ntfs_inode_open(vol,e->ref);
  if(!i){notice("Cannot open file. Check USB.");return;}
  a=ntfs_attr_open(i,AT_DATA,AT_UNNAMED,0);
  if(!a){notice("Cannot read file.");goto end;}
  total=a->data_size;
 }
 if(!install){
 L left=total-page[pg];int len=left>1400?1400:left;
 int n=left<=0?0:local?(lseek(src,page[pg],SEEK_SET)<0?-1:read(src,data,len)):ntfs_attr_pread(a,page[pg],len,data);
 if(n<0){notice("Read failed.");goto end;}
 memset(preview,0,sizeof preview);int binary=0;
 for(int k=0;k<n;k++)if(data[k]<9||(data[k]>13&&data[k]<32))binary=1;
 int k=0;if(binary){for(;k<n&&k<288;k++)sprintf(preview[k/16]+3*(k%16),"%02X ",data[k]);}
 else {int r=0,c=0;for(;k<n&&r<18;k++){
 if(data[k]=='\r')continue;if(data[k]=='\n'){r++;c=0;continue;}
 preview[r][c++]=data[k]=='\t'?' ':data[k];if(c>=52){c=0;r++;}}} more=pg<4095&&k>0&&k<left;if(more)page[pg+1]=page[pg]+k;
 mode=4;goto end;
 }
 if(local){submit(file,e->name);goto end;}
 if(total<4096||ntfs_attr_pread(a,0,4,data)!=4||memcmp(data,"\177CNT",4)){notice("Invalid PS4 package header.");goto end;}
 char dest[100];int out=-1;
 for(int j=0;j<100;j++){
 snprintf(dest,sizeof dest,"/data/Port-%02d.pkg",j);
 out=open(dest,O_WRONLY|O_CREAT|O_EXCL,0644);if(out>=0||errno!=EEXIST)break;}
 if(out<0){notice("Cannot create internal copy.");goto end;}
 mode=2;progress=0;show();L at=0;U last=SDL_GetTicks();
 while(at<total){
 int n=ntfs_attr_pread(a,at,total-at>sizeof data?sizeof data:total-at,data);
 if(n<=0||write(out,data,n)!=n)break;
 at+=n;if(SDL_GetTicks()-last>400){progress=100*at/total;show();SDL_PumpEvents();last=SDL_GetTicks();}
 }
 int failed=close(out);
 if(at!=total||failed){unlink(dest);notice("Copy failed. Check USB and console space.");goto end;}
 progress=100;show();
 submit(dest,e->name);
 end:if(src>=0)close(src);if(a)ntfs_attr_close(a);ntfs_inode_close(i);
}
int main(void){
 initfont("/app0/font.ttf");
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK))return 1;
 window=SDL_CreateWindow("Port",0,0,1920,1080,0);if(!window)return 2;
 screen=SDL_GetWindowSurface(window);surface=SDL_CreateRGBSurfaceFrom(frame,1920,1080,32,7680,0xff0000,0xff00,0xff,0);
 if(!screen||!surface)return 3;
 SDL_JoystickOpen(0);
 struct jailbreak_backup state={0};
 int allowed=sys_sdk_version()>0&&sys_sdk_jailbreak(&state)==0;
 int (*init)(void)=NULL;
 sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
 int h=sceKernelLoadStartModule("/system/common/lib/libSceAppInstUtil.sprx",0,NULL,0,NULL,NULL);
 if(h>=0&&!sceKernelDlsym(h,"sceAppInstUtilInitialize",(void**)&init)&&init)init();
 setupInstaller();
 ntfs_set_char_encoding("UTF-8");scan(0);
 if(!allowed&&!vol)notice("USB access unavailable. Check GoldHEN.");
 show();U last=SDL_GetTicks();int quit=0;
 while(!quit){
 SDL_Event ev;
 if(!local&&!mode&&SDL_GetTicks()-last>2000){
 last=SDL_GetTicks();
 if(!vol||getdev(NULL,data,512,0)!=512||memcmp(data+3,"NTFS    ",8)){scan(0);show();}
 }
 while(SDL_PollEvent(&ev)){
 if(ev.type==SDL_QUIT)quit=1;
 if(ev.type!=SDL_JOYBUTTONDOWN)continue;
 int k=ev.jbutton.button;
 if(mode){if(mode==4&&k==16&&more){pg++;readfile(0);}else if(mode==4&&k==15&&pg){pg--;readfile(0);}else if(k==1){mode=0;detail[0]=0;}else if(mode==1&&k==0)readfile(1);}
 else if(k==4){
  unmountdrive();local=!local;only=0;
  if(local){strcpy(device,"PS4 storage");list(0);}else scan(0);
 }
 else if(k==3||k==5){if(local)list(sel);else scan(k==5);}
 else if(k==1){if(depth){depth--;list(saved[depth]);}else quit=1;}
 else if((vol||local)&&k==2){only=!only;list(0);}
 else if(count){
 if(k>=13&&k<=16){sel+=k==13?-1:k==14?1:k==15?-6:6;if(sel<0)sel=0;if(sel>=count)sel=count-1;info();}
 if(k==0){
 Entry *e=files+sel;
 if(e->kind==1)mode=1;
 else if(e->kind){pg=0;readfile(0);}
 else if(depth<63){saved[depth++]=sel;refs[depth]=e->ref;strcpy(path[depth],e->name);list(0);}
 else notice("Folder depth limit reached.");
 }}
 show();
 }SDL_Delay(16);
 }
 unmountdrive();if(allowed)sys_sdk_unjailbreak(&state);SDL_Quit();return 0;
}
