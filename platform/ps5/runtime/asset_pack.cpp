#include "../data_root.h"
#include "SDL.h"
#include "SDL_ttf.h"
#include "gfx.h"
#include "IOGfxDisplaySW.h"
#include "asset_path.h"
#include <minizip/unzip.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <cctype>
static void checkpoint(const char *s) {
 int fd=open(FD_DATA_PATH("/startup.log"),O_WRONLY|O_CREAT|O_APPEND,0666);
 if(fd>=0){write(fd,s,strlen(s));close(fd);}
}
static void failure(const char *op,const std::string &path,int e){
 char msg[800];snprintf(msg,sizeof(msg),"asset: %s failed errno=%d path=%s\n",op,e,path.c_str());checkpoint(msg);
}
static const char *root=FD_DATA_PATH("/dink/");
static const char *pack=FD_DATA_PATH("/freedink-assets.zip");
static bool dir(const std::string &p){
 std::string path=p;while(path.size()>1&&path.back()=='/')path.pop_back();
 int fd=open(path.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
 if(fd>=0){close(fd);return true;}
 int oe=errno;int rc=mkdir(path.c_str(),0777);int me=errno;
 fd=open(path.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
 if(fd>=0){close(fd);return true;}
 char msg[700];snprintf(msg,sizeof(msg),"asset: dir failed %s open=%d mkdir=%d errno=%d retry=%d\n",path.c_str(),oe,rc,me,errno);checkpoint(msg);return false;
}
static TTF_Font *font=nullptr,*heading=nullptr;
static SDL_Surface *screen=nullptr;
static bool ttf_owned=false;
static void label(TTF_Font *f,const char *s,int y,SDL_Color c){
 if(!f||!screen)return;
 SDL_Surface *t=TTF_RenderUTF8_Blended(f,s,c);if(!t)return;
 SDL_Rect r={(screen->w-t->w)/2,y,t->w,t->h};SDL_BlitSurface(t,nullptr,screen,&r);SDL_FreeSurface(t);
}
static void progress(unsigned done,unsigned count,unsigned long long bytes,unsigned long long total,const char *state,bool force=false){
 if(!screen)return;
 static Uint32 last=0;Uint32 now=SDL_GetTicks();if(!force&&now-last<100)return;last=now;
 SDL_PumpEvents();
 int w=screen->w,h=screen->h;
 SDL_FillRect(screen,nullptr,SDL_MapRGB(screen->format,16,24,17));
 SDL_Rect border={w/25,h/18,w*23/25,h*8/9};
 SDL_FillRect(screen,&border,SDL_MapRGB(screen->format,126,113,73));
 SDL_Rect inside={border.x+2,border.y+2,border.w-4,border.h-4};SDL_FillRect(screen,&inside,SDL_MapRGB(screen->format,19,29,20));
 SDL_Color gold={223,199,139,255},white={240,238,228,255},muted={175,185,172,255};
 label(heading,"GNU FreeDink",h*16/100,gold);
 label(font,"NATIVE PS5 PORT",h*31/100,muted);
 label(font,state,h*43/100,white);
 if(strncmp(state,"Extraction failed",17)==0) label(font,"Check asset-pack.log before retrying",h*51/100,muted);
 else if(strcmp(state,"All game assets prepared successfully")!=0) label(font,"First-time setup - Please do not close the application",h*51/100,muted);
 SDL_Rect bar={w/8,h*62/100,w*3/4,h/35};SDL_FillRect(screen,&bar,SDL_MapRGB(screen->format,52,60,50));
 unsigned pct=total?(unsigned)(bytes*100/total):0;if(pct>100)pct=100;bar.w=bar.w*pct/100;SDL_FillRect(screen,&bar,SDL_MapRGB(screen->format,182,160,107));
 char msg[120];snprintf(msg,sizeof(msg),"%u%%   -   %u / %u files processed",pct,done,count);label(font,msg,h*70/100,gold);
 if(strcmp(state,"All game assets prepared successfully")==0) label(font,"Starting FreeDink...",h*78/100,gold);
 else if(strncmp(state,"Extraction failed",17)==0) label(font,"(X) Retry",h*78/100,gold);
 label(font,"PPSA89215 - Existing saved games will be preserved",h*88/100,muted);
 SDL_UpdateWindowSurface(g_display->window);
}
static void splash_start(){
 if(SDL_Init(SDL_INIT_TIMER)!=0)return;
 g_display=new IOGfxDisplaySW(640,480,true,SDL_WINDOW_FULLSCREEN_DESKTOP);
 if(!g_display->open()){delete g_display;g_display=nullptr;return;}
 screen=SDL_GetWindowSurface(g_display->window);
 if(screen&&TTF_Init()==0){ttf_owned=true;
 font=TTF_OpenFont(FD_DATA_PATH("/LiberationSans-Regular.ttf"),screen->h/32);
 heading=TTF_OpenFont(FD_DATA_PATH("/LiberationSans-Regular.ttf"),screen->h/13);
 }
 progress(0,0,0,0,"Preparing game assets",true);
}
static void wait_cross(){
 if(!screen)return;
 if(SDL_InitSubSystem(SDL_INIT_JOYSTICK)!=0){checkpoint("asset: joystick init failed\n");SDL_Delay(5000);return;}
 SDL_Joystick *joy=nullptr;bool released=false,done=false;
 checkpoint("asset: waiting for Cross\n");
 while(!done){
  SDL_Event ev;while(SDL_PollEvent(&ev)){if(ev.type==SDL_QUIT)done=true;if(ev.type==SDL_KEYDOWN&&ev.key.keysym.sym==SDLK_RETURN)done=true;}
  if(joy&&!SDL_JoystickGetAttached(joy)){SDL_JoystickClose(joy);joy=nullptr;released=false;}
  if(!joy&&SDL_NumJoysticks()>0)joy=SDL_JoystickOpen(0);
  SDL_JoystickUpdate();
  if(joy){bool pressed=SDL_JoystickGetButton(joy,0)!=0;if(!pressed)released=true;else if(released)done=true;}
  SDL_Delay(16);
 }
 if(joy)SDL_JoystickClose(joy);SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
 checkpoint("asset: confirmation received\n");
}
static void splash_end(){
 if(font)TTF_CloseFont(font);if(heading)TTF_CloseFont(heading);
 font=heading=nullptr;screen=nullptr;if(ttf_owned){TTF_Quit();ttf_owned=false;}
}
static bool extract_attempt(){
 checkpoint("asset: native open probe\n");
 int probe=open(pack,O_RDONLY);
 if(probe<0){int e=errno;char msg[100];snprintf(msg,sizeof(msg),"asset: open failed errno=%d\n",e);checkpoint(msg);return e==ENOENT;}
 close(probe);checkpoint("asset: native open passed\n");if(!g_display)splash_start();
 FILE *log=fopen(FD_DATA_PATH("/asset-pack.log"),"a");
 checkpoint("asset: before unzOpen64\n"); unzFile z=unzOpen64(pack);checkpoint(z?"asset: unzOpen64 passed\n":"asset: unzOpen64 failed\n");bool ok=z&&dir(root);checkpoint(ok?"asset: root passed\n":"asset: root failed\n");unsigned count=0,skipped=0;unsigned long long total=0;
 unsigned long long expected=0,processed=0;unsigned entries=0;
 if(ok){int q=unzGoToFirstFile(z);while(q==UNZ_OK){unz_file_info64 i;if(unzGetCurrentFileInfo64(z,&i,nullptr,0,nullptr,0,nullptr,0)!=UNZ_OK||++entries>20000||i.uncompressed_size>512ULL*1024*1024||(expected+=i.uncompressed_size)>4ULL*1024*1024*1024){ok=false;break;}q=unzGoToNextFile(z);}if(q!=UNZ_END_OF_LIST_OF_FILE)ok=false;}
 progress(0,entries,0,expected,"Verifying and extracting game resources",true);
 int r=ok?unzGoToFirstFile(z):UNZ_ERRNO;
 while(ok&&r==UNZ_OK){
  unz_file_info64 info;char name[513]={};if(unzGetCurrentFileInfo64(z,&info,name,sizeof(name),0,0,0,0)!=UNZ_OK||info.size_filename>=sizeof(name)||strlen(name)!=info.size_filename){ok=false;break;}
  std::string s(name);if(!ps5_asset_path_safe(s)||((info.external_fa>>16)&0170000)==0120000||++count>20000||info.uncompressed_size>512ULL*1024*1024||(total+=info.uncompressed_size)>4ULL*1024*1024*1024){ok=false;break;}
  std::string dest=std::string(root)+s;for(size_t i=strlen(root);i<dest.size();++i)if(dest[i]=='/'&&!dir(dest.substr(0,i))){ok=false;break;}if(!ok)break;
  if(s.back()=='/'){r=unzGoToNextFile(z);continue;}
  int existing=open(dest.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
 bool exists=existing>=0;
 if(exists){struct stat st;int rc=fstat(existing,&st);close(existing);if(rc!=0||!S_ISREG(st.st_mode)){checkpoint("asset: existing fstat/type failed\n");ok=false;break;}}
 else if(errno!=ENOENT){checkpoint("asset: existing open failed\n");ok=false;break;}
  if(unzOpenCurrentFile(z)!=UNZ_OK){ok=false;break;}
  std::string tmp=dest+".asset-pack.tmp";int fd=exists?-1:open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0666);
  if(!exists&&fd<0&&errno==EEXIST){
   int stale=open(tmp.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
   if(stale>=0){struct stat st;bool regular=fstat(stale,&st)==0&&S_ISREG(st.st_mode);close(stale);
    if(regular&&unlink(tmp.c_str())==0){checkpoint("asset: discarded stale temporary file\n");fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0666);}
   }
  }
  if(!exists&&fd<0){failure("create",tmp,errno);ok=false;}
  char buf[32768];int n;while(ok&&(n=unzReadCurrentFile(z,buf,sizeof(buf)))>0){processed+=n;progress(count-1,entries,processed,expected,"Verifying and extracting game resources");if(fd>=0){int off=0;while(off<n){ssize_t w=write(fd,buf+off,n-off);if(w<0&&errno==EINTR)continue;if(w<=0){failure("write",tmp,errno);ok=false;break;}off+=w;}}}
  if(ok&&n<0){failure("unzip read",dest,n);ok=false;}int crc=unzCloseCurrentFile(z);if(crc!=UNZ_OK){failure("unzip close",dest,crc);ok=false;}
  if(fd>=0){if(close(fd)!=0){failure("close",tmp,errno);ok=false;}if(ok&&rename(tmp.c_str(),dest.c_str())!=0){failure("rename",dest,errno);ok=false;}if(!ok)unlink(tmp.c_str());}else if(exists)++skipped;
  if(log){fprintf(log,"%s %s\n",ok?(exists?"verified existing":"extracted"):"FAILED",name);fflush(log);}
  r=unzGoToNextFile(z);
 }
 ok=ok&&r==UNZ_END_OF_LIST_OF_FILE&&count>0;if(z)unzClose(z);
 if(ok)ok=rename(pack,FD_DATA_PATH("/freedink-assets.installed.zip"))==0;
 progress(ok?entries:(count?count-1:0),entries,processed,expected,ok?"All game assets prepared successfully":"Extraction failed - check asset-pack.log",true);checkpoint(ok?"asset: extraction passed\n":"asset: extraction failed\n");if(log){fprintf(log,"result=%d entries=%u skipped=%u bytes=%llu\n",ok,count,skipped,total);fclose(log);}return ok;
}

bool ps5_extract_assets(){
 // An unavailable selected device is not an instruction to create a new
 // data root or fall back to the internal campaign.
 int storage=open(FREEDINK_DATA_ROOT,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
 if(storage<0){
  fprintf(stderr,"Selected FreeDink storage unavailable: %s (errno=%d)\n",FREEDINK_DATA_ROOT,errno);
  return false;
 }
 close(storage);
 while(!extract_attempt()){
  if(!g_display)splash_start();
  progress(0,0,0,0,"Extraction failed - check asset-pack.log",true);
  checkpoint("asset: awaiting retry\n");
  if(screen)wait_cross();else SDL_Delay(5000);
 }
 if(g_display){
  // Successful verification/extraction should never block on a button.
  // Keep the completion indication briefly visible; retry still requires
  // explicit confirmation after a failure.
  checkpoint("asset: continuing automatically\n");
  if(screen) SDL_Delay(300);
  splash_end();delete g_display;g_display=nullptr;
 }
 return true;
}
