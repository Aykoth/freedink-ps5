#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_title.h"
#include "hd_glow.h"
#include "log.h"
#include "ps5_dmod_ui.h"
#include "hd_resources.h"
#include "game_engine.h"
#include "game_choice.h"
#include "live_sprites_manager.h"
#include "dinkc.h"
#include "input.h"
#include "paths.h"
#include "SDL_mixer.h"
#include "hd_settings.h"
#include "hd_art.h"
#include "hd_controller.h"
#include "quick_save.h"
#include "wide.h"
#include "cheats.h"
#include "problem_report.h"
#ifdef FREEDINK_DMOD_SELECTOR
#include "../online/dmod_store.h"
#ifdef FREEDINK_DMOD_ONLINE
#include "../online/dmod_http.h"
#include "../online/dmod_archive.h"
#include <atomic>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cstddef>
#include <cerrno>
#include <cctype>
static std::vector<dmod::CatalogEntry> online_entries;
static dmod::TransferProgress online_progress;
static dmod::ArchiveProgress archive_progress;
static std::atomic<bool> extracting{false};
static dmod::Installed completed_mod;
static bool install_complete=false;
static DmodInstallSelection completion_selection;
static dmod::IncomingArchiveTicket completed_archive;
static std::atomic<bool> online_done{false};
static SDL_Thread *online_worker=nullptr;
static bool online_open=false, online_install=false, online_ok=false, local_open=false;
static std::vector<std::string> local_files;
static std::string online_error;
static void scan_local() {
    local_files.clear();
    const char *root=FD_DATA_PATH("/incoming");
    mkdir(root,0777);
    int fd=open(root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0){online_error="Cannot open incoming folder";return;}
    alignas(16384) static char buffer[65536];
    long base=0;bool valid=true;
    for(;;){
        int n=getdirentries(fd,buffer,sizeof(buffer),&base);
        if(n==0)break;
        if(n<0||n>static_cast<int>(sizeof(buffer))){valid=false;break;}
        size_t pos=0;
        while(pos<static_cast<size_t>(n)){
            if(static_cast<size_t>(n)-pos<offsetof(struct dirent,d_name)+1){valid=false;break;}
            auto *e=reinterpret_cast<const struct dirent*>(buffer+pos);
            size_t rec=e->d_reclen;
            if(rec<offsetof(struct dirent,d_name)+1||rec>static_cast<size_t>(n)-pos){valid=false;break;}
            if(memchr(e->d_name,0,rec-off_t(offsetof(struct dirent,d_name)))){
                std::string name=e->d_name,lower=name;
                for(char &c:lower)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if(!name.empty()&&name[0]!='.'&&name.find('/')==std::string::npos&&dmod::archive_filename(lower)){
                    int f=open((std::string(root)+"/"+name).c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
                    if(f>=0){struct stat st={};if(fstat(f,&st)==0&&S_ISREG(st.st_mode))local_files.push_back(name);close(f);}
                }
            }
            pos+=rec;
        }
        if(!valid||local_files.size()>4096)break;
    }
    close(fd);
    if(!valid||local_files.size()>4096){local_files.clear();online_error="Cannot read incoming folder";return;}
    std::sort(local_files.begin(),local_files.end());
}
static int online_row=0,online_top=0;
extern "C" void fd_checkpoint(const char *);
static int online_job(void*) {
    fd_checkpoint("dmod worker entered\n");
    if(local_open) {
        fd_checkpoint("dmod local open\n");
        const auto &name=local_files[online_row];
        int fd=open((FD_DATA_PATH("/incoming/")+name).c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
        struct stat st={};
        FILE *f=fd>=0&&fstat(fd,&st)==0&&S_ISREG(st.st_mode)?fdopen(fd,"rb"):nullptr;
        if(!f&&fd>=0)close(fd);
        extracting=true;
        fd_checkpoint(f?"dmod local stream ready\n":"dmod local stream failed\n");
        online_ok=f&&dmod::install_archive(f,FREEDINK_DATA_ROOT,name,online_progress.cancelled,completed_mod,online_error,&archive_progress,{},true);
        if(f) {
            if(online_ok)fd_checkpoint("dmod local installation published; preparing archive ticket\n");
            if(online_ok&&!completed_archive.remember(FREEDINK_DATA_ROOT,name,fd,st))
                online_error="Installation file retained (not verified)";
            fd_checkpoint("dmod local closing archive stream\n");
            fclose(f);
        } else online_error="Cannot open archive";
    } else {
        dmod::HttpSession http(FD_DATA_PATH("/ca-certificates.crt"));
        if(!online_install) online_ok=http.catalog(online_entries,online_progress,online_error);
        else {
        // Native titles may not have a writable system temporary directory.
        static unsigned download_serial=0;
        int fd=-1;std::string staging;
        for(unsigned attempt=0;attempt<64;++attempt){
            staging=FD_DATA_PATH("/.download-")+std::to_string(getpid())+"-"+std::to_string(++download_serial);
            fd=open(staging.c_str(),O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
            if(fd>=0||errno!=EEXIST)break;
        }
        FILE *f=fd>=0?fdopen(fd,"w+b"):nullptr;
        if(!f) {int saved=errno;if(fd>=0){close(fd);unlink(staging.c_str());}online_error="Cannot create staging file: "+std::to_string(saved);online_ok=false;}
        else {
            auto &entry=online_entries[online_row];
            online_ok=http.download(entry,f,online_progress,online_error);
            if(online_ok) {rewind(f);extracting=true;online_ok=dmod::install_archive(f,FREEDINK_DATA_ROOT,entry.title,online_progress.cancelled,completed_mod,online_error,&archive_progress,entry.version);}
            fclose(f);
            unlink(staging.c_str());
        }
    }
    }
    fd_checkpoint("dmod worker finished\n");
    if(!online_ok) {FILE *log=fopen(FD_DATA_PATH("/dmod-http.log"),"w");if(log){fprintf(log,"%s\n",online_error.c_str());fclose(log);}}
    online_done.store(true);return 0;
}
static void online_start(bool install) {
    online_install=install;install_complete=false;completion_selection.reset();completed_archive.reset();extracting=false;archive_progress.phase=dmod::ArchivePhase::Verifying;archive_progress.bytes=0;archive_progress.total=0;online_error.clear();online_done=false;online_progress.cancelled=false;online_progress.received=0;online_progress.total=0;
    online_worker=SDL_CreateThreadWithStackSize(online_job,"dmod-worker",1024*1024,nullptr);
    if(!online_worker) {online_error="Cannot start worker";online_ok=false;online_done=true;}
}
#endif

static std::vector<dmod::Installed> installed_mods;
static std::string mod_status;
static int mod_row=0, mod_top=0;
static bool management_open=false, management_ok=false;
static dmod::Installed management_target;
static DmodInstallSelection management_selection;
static dmod::UninstallProgress management_progress;
static std::string management_error,management_retained;
static std::atomic<bool> management_done{false};
static SDL_Thread *management_worker=nullptr;
static int management_job(void*) {
    management_ok=dmod::uninstall_managed(FREEDINK_DATA_ROOT,management_target.id,
        management_progress,management_retained,management_error);
    management_done.store(true);return 0;
}
static void management_start() {
    management_done=false;management_ok=false;management_error.clear();management_retained.clear();
    management_progress.processed=0;management_progress.total=0;
    management_worker=SDL_CreateThreadWithStackSize(management_job,"dmod-uninstall",1024*1024,nullptr);
    if(!management_worker){management_error="Cannot start uninstall";management_selection.reset();}
}
extern bool ps5_request_campaign(const std::string &);
extern void ps5_reload_campaign();
extern int truecolor;
#endif

void hd_title_click();
int hd_latest_save();

namespace {
const char *scripts[]={"start-1","start-2","start-4"};
const char *files[]={"bkgd_stone","logo_dink","main_but_new","main_but_load","main_but_quit","main_but_continue","main_but_about","main_but_options"};
SDL_Surface *images[9]={};
bool dmods_open=false;
SDL_Surface *frame=nullptr;
SDL_Surface *fire_frames[4]={};
int selected=0;
int continue_slot=0;
bool about_open=false, options_open=false, controller_open=false, cheats_open=false;
int cheat_row=0;
int option_row=0, controller_row=0;
bool output_at_start=true;
// Rows top to bottom; 6 is the graphics switch, only there when enhanced pictures are installed; 7 the screen shape, 8 the output size.
const int options_all[]={0,1,6,7,8,2,3,4,5}, options_plain[]={0,1,7,8,2,3,4,5};
int option_count() {return hd_enhanced_available()?9:8;}
const int *options_shown() {return hd_enhanced_available()?options_all:options_plain;}
const char *screen_shapes[]={"Screen     < Original 4:3 >","Screen     < Wide >","Screen     < Wide, stone sides >"};
const char *screen_hints[]={"Black bars left and right","Shows the land beside the screen","The original screen between stone"};
int option_next(int row,int step) {
    const int n=option_count(), *o=options_shown(); int i=0;
    while(i<n-1 && o[i]!=row) ++i;
    return o[(i+step+n)%n];
}
bool controller_saved=true;
HdGamepadCapture controller_capture;
bool controller_rejected=false;
const char *controller_actions[]={"Attack","Magic","Talk","Inventory","Map","Pause"};
const char *controller_buttons[]={"Cross","Circle","Square","Triangle","Touchpad"};

bool settings_saved=true;
int volume_direction=0;
Uint32 volume_repeat_at=0;
hd::Font about_font={};
SDL_Surface *about_panel=nullptr;
SDL_Surface *back_arrow=nullptr;
SDL_Surface *glows[7]={};
float scales[7]={1.15f,1.f,1.f,1.f,1.f,1.f,1.f};
Uint32 last_frame=0;

// Cache a soft alpha-mask halo, rather than a rectangular highlight.
SDL_Surface *make_glow(SDL_Surface *src) {
    SDL_Surface *out=SDL_CreateRGBSurfaceWithFormat(0,src->w+12,src->h+12,32,SDL_PIXELFORMAT_RGBA32);
    if(!out) return nullptr;
    if(SDL_LockSurface(src)<0) { SDL_FreeSurface(out); return nullptr; }
    if(SDL_LockSurface(out)<0) { SDL_UnlockSurface(src); SDL_FreeSurface(out); return nullptr; }
    auto *columns=static_cast<unsigned *>(SDL_calloc(src->w,sizeof(unsigned)));
    if(!columns) {
        SDL_UnlockSurface(out); SDL_UnlockSurface(src); SDL_FreeSurface(out);
        return nullptr;
    }
    hd_glow_rgba(static_cast<const Uint8 *>(src->pixels),src->w,src->h,src->pitch,
                 static_cast<Uint8 *>(out->pixels),out->pitch,columns);
    SDL_free(columns);
    SDL_UnlockSurface(out); SDL_UnlockSurface(src);
    SDL_SetSurfaceBlendMode(out,SDL_BLENDMODE_BLEND);
    return out;
}
bool ready=false, attempted=false, entered=false;

bool title_bindings(int *out) {
    if (!paths_getdmoddir() || SDL_strcmp(paths_getdmoddir(), FD_DATA_PATH("/dink")) || mode!=1 || game_choice.active || !spr[1].active || spr[1].brain!=13) return false;
    for(int i=0;i<3;++i) out[i]=0;
    for(int h=2;h<=last_sprite_created;++h) {
        if (!spr[h].active || spr[h].touch_damage!=-1) continue;
        int s=spr[h].script;
        if(s<=0 || s>=MAX_SCRIPTS || !rinfo[s] || !rinfo[s]->name) return false;
        int i=0;
        for(;i<3;++i) if(!SDL_strcasecmp(rinfo[s]->name,scripts[i])) break;
        if(i==3 || out[i]) return false;
        out[i]=s;
    }
    return out[0] && out[1] && out[2];
}
// Reflow the original HD lettering at its transparent inter-word gap.
static SDL_Surface *stack_addon_label(SDL_Surface *src) {
    if(!src || src->format->BytesPerPixel!=4 || SDL_LockSurface(src)<0) return nullptr;
    int left=src->w,right=-1,top=src->h,bottom=-1;
    std::vector<int> ink(src->w,0);
    for(int y=0;y<src->h;++y) for(int x=0;x<src->w;++x) {
        Uint8 r,g,b,a; SDL_GetRGBA(*(Uint32*)((Uint8*)src->pixels+y*src->pitch+x*4),src->format,&r,&g,&b,&a);
        if(a>24) {++ink[x];left=SDL_min(left,x);right=SDL_max(right,x);top=SDL_min(top,y);bottom=SDL_max(bottom,y);}
    }
    SDL_UnlockSurface(src);
    if(right<=left || bottom<=top) return nullptr;
    int split=-1,best=0;
    for(int x=left+(right-left)*35/100;x<left+(right-left)*70/100;) {
        if(ink[x]) {++x;continue;} int start=x;while(x<right && !ink[x]) ++x;
        if(x-start>best) {best=x-start;split=(start+x)/2;}
    }
    if(split<0) return nullptr;
    SDL_Rect a={left,top,split-left,bottom-top+1},b={split,top,right-split+1,bottom-top+1};
    while(a.w>1 && !ink[a.x+a.w-1]) --a.w;
    while(b.w>1 && !ink[b.x]) {++b.x;--b.w;}
    int w=SDL_max(a.w,b.w),gap=SDL_max(2,a.h/8);
    SDL_Surface *out=SDL_CreateRGBSurfaceWithFormat(0,w,a.h+b.h+gap,32,SDL_PIXELFORMAT_RGBA32);
    if(!out) return nullptr;
    SDL_FillRect(out,nullptr,0);SDL_SetSurfaceBlendMode(src,SDL_BLENDMODE_NONE);
    SDL_Rect da={(w-a.w)/2,0,a.w,a.h},db={(w-b.w)/2,a.h+gap,b.w,b.h};
    SDL_BlitSurface(src,&a,out,&da);SDL_BlitSurface(src,&b,out,&db);
    SDL_SetSurfaceBlendMode(src,SDL_BLENDMODE_BLEND);SDL_SetSurfaceBlendMode(out,SDL_BLENDMODE_BLEND);return out;
}
bool prepare() {
    if(attempted) return ready;
    attempted=true;
    const Uint32 started=SDL_GetTicks();
    for(int i=0;i<8;++i) {
        char path[160];
        SDL_snprintf(path,sizeof(path),FD_DATA_PATH("/hd/interface/ipad/%s.rttex"),files[i]);
        images[i]=hd::texture(path);
        if(!images[i]) {
            for(auto &image:images) { SDL_FreeSurface(image); image=nullptr; }
            return false;
        }
    }
    frame=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_RGBA32);
    ready=frame!=nullptr;
    if(ready) {
        back_arrow=hd::texture(FD_DATA_PATH("/hd/interface/large/button_arrow_back.rttex"));
        about_panel=hd::texture(FD_DATA_PATH("/hd/interface/large/pop_up.rttex"));
        if(!hd::font(FD_DATA_PATH("/hd/interface/font_normal.rtfont"),about_font)) {
            SDL_FreeSurface(about_panel); about_panel=nullptr;
        }
        static hd::Font twice={};
        if(hd::font(FD_DATA_PATH("/hd/interface/font_normalx2.rtfont"),twice)) hd_menu_font(about_font,twice);
    }
    if(ready) {
        #ifdef FREEDINK_DMOD_SELECTOR
        images[8]=hd::texture(FD_DATA_PATH("/hd/interface/ipad/main_but_addon10.rttex"));
        if(auto *stacked=stack_addon_label(images[8])) {SDL_FreeSurface(images[8]);images[8]=stacked;}
        #endif
        for(int i=0;i<7;++i) if(images[i+2]) glows[i]=make_glow(images[i+2]);
    }
    if(ready) {
        SDL_Surface *fire=hd::texture(FD_DATA_PATH("/hd/interface/ipad/bkgd_anim_fire.rttex"),true);
        if(fire && fire->w==1024 && fire->h==1024) {
            SDL_SetSurfaceBlendMode(fire,SDL_BLENDMODE_NONE);
            for(int i=0;i<4;++i) {
                fire_frames[i]=SDL_CreateRGBSurfaceWithFormat(0,1024,256,32,SDL_PIXELFORMAT_RGBA32);
                SDL_Rect src={0,i*256,1024,256};
                if(!fire_frames[i] || SDL_BlitSurface(fire,&src,fire_frames[i],nullptr)<0) {
                    for(auto &f:fire_frames) {SDL_FreeSurface(f);f=nullptr;}
                    break;
                }
                SDL_SetSurfaceBlendMode(fire_frames[i],SDL_BLENDMODE_BLEND);
            }
        }
        SDL_FreeSurface(fire);
    }
    if(ready) log_info("HD title resources ready in %u ms",SDL_GetTicks()-started);
    return ready;
}
void draw_back(bool active, int y=332, int h=48) {
    if(active) {
        SDL_Rect highlight={100,y,440,h};
        hd_menu_fill(frame,&highlight,SDL_MapRGB(frame->format,91,55,28));
    }
    const int labelw=about_font.text("Back");
    int labelx=(640-labelw)/2;
    if(back_arrow) {
        const int size=h-6;
        const int x=(640-size-8-labelw)/2;
        SDL_Rect arrow=SDL_Rect{x,y+3,size,size};
        hd_menu_scaled(back_arrow,nullptr,frame,&arrow);
        labelx=x+size+8;
    }
    SDL_SetSurfaceColorMod(about_font.atlas,active?255:40,active?224:30,active?155:12);
    about_font.text("Back",frame,labelx,y+(h-about_font.line)/2);
    SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
}
void draw_setting_row(int y, int h, bool active, const char *label, const char *value=nullptr) {
    if(active) {
        SDL_Rect highlight={100,y,440,h};
        hd_menu_fill(frame,&highlight,SDL_MapRGB(frame->format,91,55,28));
    }
    SDL_SetSurfaceColorMod(about_font.atlas,active?255:40,active?224:30,active?155:12);
    int baseline=y+(h-about_font.line)/2;
    int w=about_font.text(label);
    if(value) {
        about_font.text(label,frame,115,baseline);
        int vw=about_font.text(value);
        about_font.text(value,frame,525-vw,baseline);
    } else {
        about_font.text(label,frame,(640-w)/2,baseline);
    }
    SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
}
// Keep the scrollbar outside the existing 440px selection strip.
void draw_dmod_scrollbar(int count,int top) {
    int offset=0,thumb=0;
    if(!dmod_scrollbar(count,5,top,196,offset,thumb))return;
    SDL_Rect track={551,130,12,196};
    hd_menu_fill(frame,&track,SDL_MapRGB(frame->format,91,55,28));
    SDL_Rect interior={553,132,8,192};
    hd_menu_fill(frame,&interior,SDL_MapRGB(frame->format,154,119,66));
    SDL_Rect grip={552,130+offset,10,thumb};
    hd_menu_fill(frame,&grip,SDL_MapRGB(frame->format,218,188,111));
    SDL_Rect edge={553,130+offset,1,thumb};
    hd_menu_fill(frame,&edge,SDL_MapRGB(frame->format,247,216,149));
}
bool menu_back() {
    return hd_circle_pressed || hd_options_pressed ||
           input_getscancodejustpressed(SDL_SCANCODE_ESCAPE);
}
void consume_menu_edges() {
    for(int a=ACTION_FIRST;a<ACTION_LAST;++a) sjoy.button[a]=0;
    hd_cross_pressed=hd_circle_pressed=hd_options_pressed=hd_any_button_pressed=false;
    hd_physical_pressed=0;
}
bool draw(int i, SDL_Rect dst) {
    return hd_menu_scaled(images[i],nullptr,frame,&dst)==0;
}
}
static int dmod_scroll_direction=0;
static Uint32 dmod_scroll_at=0;
static int dmod_scroll_step() {
    const int direction=int(bool(sjoy.down))-int(bool(sjoy.up));
    const Uint32 now=SDL_GetTicks();
    if(!direction){dmod_scroll_direction=0;return 0;}
    if(direction!=dmod_scroll_direction||sjoy.upd||sjoy.downd){
        dmod_scroll_direction=direction;dmod_scroll_at=now+350;return direction;
    }
    if(SDL_TICKS_PASSED(now,dmod_scroll_at)){dmod_scroll_at=now+100;return direction;}
    return 0;
}
bool hd_title_input(int cursor) {
    static const bool started=(output_at_start=hd_output_automatic(),true); (void)started;
    int actions[3];
    if(cursor!=1) return false;
    if(!title_bindings(actions) || !prepare()) {
        entered=false;dmods_open=false;about_open=false;options_open=false;controller_open=false;cheats_open=false;
        controller_capture.cancel();
        volume_direction=0;return false;
    }
    if(!entered) {selected=0;continue_slot=hd_latest_save();entered=true;}
    if(!dmods_open)dmod_scroll_direction=0;
    if(dmods_open) {
        const int scroll=dmod_scroll_step();
#ifdef FREEDINK_DMOD_SELECTOR
        if(management_open) {
            if(management_worker&&management_done.load()) {
                SDL_WaitThread(management_worker,nullptr);management_worker=nullptr;
                management_selection.reset();
                if(management_ok) {
                    management_open=false;
                    dmod::discover_installed(FREEDINK_DATA_ROOT,installed_mods,mod_status);
                    mod_row=mod_top=0;
                    if(mod_status.empty())mod_status=management_retained.empty()?"D-Mod uninstalled; saves kept":"D-Mod uninstalled; extra files kept";
                }
                consume_menu_edges();return true;
            }
            if(!management_worker) {
                if(menu_back()) {
                    hd_title_click();
                    if(management_selection.confirmation)management_selection.reset();
                    else management_open=false;
                } else {
                    if(scroll){management_selection.move(scroll,true);hd_title_click();}
                    if(hd_cross_pressed) {
                        hd_title_click();
                        switch(management_selection.action(true)) {
                        case DmodInstallAction::Play:
                            if(ps5_request_campaign(management_target.id)){management_open=false;dmods_open=false;entered=false;}
                            else management_error="Unable to launch D-Mod";
                            break;
                        case DmodInstallAction::Delete:
                            management_selection.ask_delete();break;
                        case DmodInstallAction::Back:
                            management_open=false;break;
                        case DmodInstallAction::Keep:
                            management_selection.reset();break;
                        case DmodInstallAction::ConfirmDelete:
                            management_start();break;
                        }
                    }
                }
            }
            consume_menu_edges();return true;
        }
#endif
#ifdef FREEDINK_DMOD_ONLINE
        if(online_open) {
            if(online_worker && online_done.load()) {SDL_WaitThread(online_worker,nullptr);online_worker=nullptr;if(online_install && online_ok) {install_complete=true;completion_selection.reset();dmod::discover_installed(FREEDINK_DATA_ROOT,installed_mods,mod_status);}}
            if(online_worker) {if(menu_back()) online_progress.cancelled=true;}
            else if(install_complete) {
                const bool has_file=completed_archive.available();
                auto leave_success=[&](){
                    completion_selection.reset();completed_archive.reset();
                    install_complete=false;online_open=false;local_open=false;mod_row=mod_top=0;
                };
                if(menu_back()) {
                    hd_title_click();
                    if(completion_selection.confirmation)completion_selection.reset();
                    else leave_success();
                } else {
                    if(scroll){completion_selection.move(scroll,has_file);hd_title_click();}
                    if(hd_cross_pressed) {
                        hd_title_click();
                        switch(completion_selection.action(has_file)) {
                        case DmodInstallAction::Play:
                            if(ps5_request_campaign(completed_mod.id)) {leave_success();dmods_open=false;entered=false;}
                            else online_error="Unable to launch D-Mod";
                            break;
                        case DmodInstallAction::Delete:
                            completion_selection.ask_delete();break;
                        case DmodInstallAction::Back:
                            leave_success();break;
                        case DmodInstallAction::Keep:
                            completion_selection.reset();break;
                        case DmodInstallAction::ConfirmDelete: {
                            dmod::Installed verify;
                            if(!dmod::read_installed(FREEDINK_DATA_ROOT,completed_mod.id,verify)||
                               verify.path!=completed_mod.path) {
                                online_error="D-Mod could not be verified; file kept";
                            } else if(completed_archive.erase(online_error)) {
                                online_error="Installation file deleted";
                            }
                            completion_selection.reset();
                            break;
                        }
                        }
                    }
                }
            }
            else if(menu_back()) {online_open=false;local_open=false;mod_row=mod_top=0;}
            else if(local_open?!local_files.empty():!online_entries.empty()) {
                int n=static_cast<int>(local_open?local_files.size():online_entries.size());
                if(scroll) online_row=(online_row+scroll+n)%n;
                if(online_row<online_top)online_top=online_row;
                if(online_row>=online_top+5)online_top=online_row-4;
                if(hd_cross_pressed)online_start(true);
            }
            consume_menu_edges();return true;
        }

#endif
#ifdef FREEDINK_DMOD_SELECTOR
        const int count=static_cast<int>(installed_mods.size())+1
#ifdef FREEDINK_DMOD_ONLINE
        +2
#endif
        ;
        if(scroll) {mod_row=(mod_row+scroll+count)%count;mod_status.clear();hd_title_click();}
        if(mod_row<mod_top) mod_top=mod_row;
        if(mod_row>=mod_top+5) mod_top=mod_row-4;
        if(menu_back() || (hd_cross_pressed && mod_row==count-1)) {dmods_open=false;hd_title_click();}
#ifdef FREEDINK_DMOD_ONLINE
        else if(hd_cross_pressed && mod_row>=static_cast<int>(installed_mods.size())) {
            online_open=true;online_row=online_top=0;online_entries.clear();online_error.clear();
            local_open=mod_row==static_cast<int>(installed_mods.size())+1;
            if(local_open) {scan_local();if(local_files.empty()&&online_error.empty())online_error="No archives in incoming folder";}
            else online_start(false);
        }
#endif
        else if((hd_physical_pressed&(1u<<2))&&mod_row<static_cast<int>(installed_mods.size())) {
            management_target=installed_mods[mod_row];management_selection.reset();
            management_error.clear();management_retained.clear();management_open=true;hd_title_click();
        }
        else if(hd_cross_pressed && mod_row<static_cast<int>(installed_mods.size())) {hd_title_click();if(ps5_request_campaign(installed_mods[mod_row].id)) {dmods_open=false;entered=false;} else mod_status="Unable to launch D-Mod";}
#endif
        consume_menu_edges();
        return true;
    }
    if(cheats_open) {
        if(sjoy.upd || sjoy.downd) {
            cheat_row=(cheat_row+(sjoy.downd?1:Cheats::rows))%(Cheats::rows+1);
            hd_title_click();
        }
        if(menu_back() || (cheat_row==Cheats::rows && hd_cross_pressed)) {
            cheats_open=false;option_row=4;hd_title_click();
        } else if(cheat_row<Cheats::rows && (hd_cross_pressed || sjoy.leftd || sjoy.rightd)) {
            cheats().change(cheat_row,sjoy.leftd?-1:1,*pgold);
            hd_title_click();
        }
        consume_menu_edges();
        return true;
    }
    if(controller_open) {
        if(controller_capture.active()) {
            const auto result=controller_capture.update(hd_physical_held,hd_physical_pressed,
                input_getscancodejustpressed(SDL_SCANCODE_ESCAPE));
            if(result==HdCaptureResult::Rejected) controller_rejected=true;
            if(result==HdCaptureResult::Assigned || result==HdCaptureResult::SaveFailed) {
                controller_saved=result==HdCaptureResult::Assigned;
                hd_title_click();
            } else if(result==HdCaptureResult::Cancelled) hd_title_click();
            // Capture owns all input: Circle is a valid binding, not Back.
            consume_menu_edges();
            return true;
        }
        if(sjoy.upd || sjoy.downd) {
            do {controller_row=(controller_row+(sjoy.downd?1:7))%8;}
            while(controller_row==5);
            hd_title_click();
        }
        if(menu_back() || (controller_row==7 && hd_cross_pressed)) {
            controller_open=false;option_row=3;hd_title_click();
        } else if(controller_row<HD_CONTROLLER_ROWS && hd_cross_pressed) {
            controller_capture.begin(controller_row);
            controller_rejected=false;
            hd_title_click();
        } else if(controller_row==6 && hd_cross_pressed) {
            controller_saved=hd_controller_restore();
            hd_title_click();
        }
        consume_menu_edges();
        return true;
    }
    if(options_open) {
        if(sjoy.upd || sjoy.downd) {
            option_row=option_next(option_row,sjoy.downd?1:-1);
            volume_direction=0;
            hd_title_click();
        }
        int direction=option_row<2 ? int(bool(sjoy.right))-int(bool(sjoy.left)) : 0;
        Uint32 now=SDL_GetTicks();
        bool adjust=false;
        if(!direction) volume_direction=0;
        else if(direction!=volume_direction || sjoy.leftd || sjoy.rightd) {
            volume_direction=direction;
            volume_repeat_at=now+350;
            adjust=true;
        } else if(SDL_TICKS_PASSED(now,volume_repeat_at)) {
            volume_repeat_at=now+120;
            adjust=true;
        }
        if(adjust) {
            int volume=option_row==0?Mix_VolumeMusic(-1):Mix_MasterVolume(-1);
            int adjusted=SDL_clamp(volume+direction*16,0,MIX_MAX_VOLUME);
            if(adjusted!=volume) {
                if(option_row==0) Mix_VolumeMusic(adjusted);
                else Mix_MasterVolume(adjusted);
                settings_saved=hd_audio_settings_save();
                hd_title_click();
            }
        }
        if(menu_back() || (option_row==5 && hd_cross_pressed)) {
            options_open=false; volume_direction=0; hd_title_click();
            if((hd_truecolor_wanted()||hd_enhanced_wanted())!=(truecolor!=0)) {ps5_reload_campaign();entered=false;}
        } else if(option_row==2 && (hd_cross_pressed || sjoy.leftd || sjoy.rightd)) {
            settings_saved=hd_video_settings_set(!hd_truecolor_wanted());hd_title_click();
        } else if(option_row==6 && (hd_cross_pressed || sjoy.leftd || sjoy.rightd)) {
            settings_saved=hd_enhanced_set(!hd_enhanced_wanted());hd_title_click();
        } else if(option_row==7 && (hd_cross_pressed || sjoy.leftd || sjoy.rightd)) {
            settings_saved=wide_set_shape((wide_shape()+(sjoy.leftd?SHAPES-1:1))%SHAPES);hd_title_click();
        } else if(option_row==8 && (hd_cross_pressed || sjoy.leftd || sjoy.rightd)) {
            settings_saved=hd_output_set(!hd_output_automatic());hd_title_click();
        } else if(option_row==4 && hd_cross_pressed) {
            cheats_open=true;cheat_row=0;volume_direction=0;hd_title_click();
        } else if(option_row==3 && hd_cross_pressed) {
            controller_open=true;controller_row=0;controller_saved=true;
            controller_capture.cancel();controller_rejected=false;
            volume_direction=0;hd_title_click();
        }
        consume_menu_edges();
        return true;
    }
    if(about_open) {
        bool pressed=hd_any_button_pressed || sjoy.upd || sjoy.downd || sjoy.leftd || sjoy.rightd;
        for(int a=ACTION_FIRST;a<ACTION_LAST;++a) pressed=pressed || sjoy.button[a];
        if(pressed) {
            consume_menu_edges();
            sjoy.upd=sjoy.downd=sjoy.leftd=sjoy.rightd=0;
            about_open=false; hd_title_click();
        }
        return true;
    }
    int previous=selected;
    // Follow visual order, not the legacy script/action indices.
    static const int next[]={1,3,0,4,5,6,2};
    static const int previous_button[]={2,0,6,1,3,4,5};
    if(sjoy.leftd) { do {selected=previous_button[selected];} while((selected==3 && !continue_slot)||((selected==4 || selected==5) && !about_panel)||(selected==6 && (!images[8] || !about_panel))); }
    if(sjoy.rightd) { do {selected=next[selected];} while((selected==3 && !continue_slot)||((selected==4 || selected==5) && !about_panel)||(selected==6 && (!images[8] || !about_panel))); }
    if(sjoy.upd || sjoy.downd) {
        if(selected==0) selected=about_panel?4:2;
        else if(selected==1) selected=about_panel?5:2;
        else if(selected==3) selected=(images[8] && about_panel)?6:2;
        else if(selected==6) selected=continue_slot?3:1;
        else if(selected==4) selected=0;
        else if(selected==5) selected=1;
        else selected=continue_slot?3:1;
    }
    if(previous!=selected) hd_title_click();
    if(hd_cross_pressed) {
        hd_title_click();
        consume_menu_edges();
        if(selected==6) {
#ifdef FREEDINK_DMOD_SELECTOR
            installed_mods.clear();mod_status.clear();mod_row=mod_top=0;management_open=false;
            dmod::discover_installed(FREEDINK_DATA_ROOT,installed_mods,mod_status);
            dmods_open=true;
#endif
        } else if(selected==5) {options_open=about_panel!=nullptr;controller_open=false;option_row=0;volume_direction=0;} else if(selected==4) {about_open=about_panel!=nullptr;} else if(selected==3) {
            continue_slot=hd_latest_save();
            if(continue_slot && locate(actions[1],"CLICK")) {
                run_script(actions[1]);
                if(game_choice.active && game_choice.last==11 &&
                   game_choice.script>0 && game_choice.script<MAX_SCRIPTS &&
                   rinfo[game_choice.script] && rinfo[game_choice.script]->name &&
                   !SDL_strcasecmp(rinfo[game_choice.script]->name,"start-2") &&
                   (continue_slot==QUICK_SLOT || game_choice.line_return[continue_slot]==continue_slot)) {
                    int script=game_choice.script;
                    game_choice_stop();
                    *presult=continue_slot;
                    run_script(script);
                }
            }
        } else if(locate(actions[selected],"CLICK")) run_script(actions[selected]);
    }
    return true;
}
bool hd_title_render(SDL_Surface *target) {
    int actions[3];
    const auto &c=game_choice;
    bool loading=mode==1 && paths_getdmoddir() && !SDL_strcmp(paths_getdmoddir(),FD_DATA_PATH("/dink")) &&
        c.active && c.script>0 && c.script<MAX_SCRIPTS && rinfo[c.script] && rinfo[c.script]->name &&
        !SDL_strcasecmp(rinfo[c.script]->name,"start-2") && c.last==11;
    if(!target || target->w!=640 || target->h!=480 || (!loading && !title_bindings(actions)) || !prepare()) return false;
    hd_menu_begin(frame,0,0);
    if(!draw(0,{0,0,640,480})) return false;
    if(truecolor) hd_menu_backdrop(images[0],{0,0,640,480});
    // Original HD sheet: four vertical frames, 125 ms per frame.
    SDL_Surface *fire=fire_frames[(SDL_GetTicks()/125)%4];
    if(fire) {
        SDL_Rect dst={0,320,640,160};
        hd_menu_scaled(fire,nullptr,frame,&dst);
        if(truecolor) hd_menu_backdrop(fire,dst);
    }
    if(!draw(1,{64,30,512,256})) return false;
    SDL_Rect buttons[]={{64,300,160,50},{240,300,160,50},{519,390,81,40},{416,300,160,50},{35,385,130,50},{188,385,130,50},{341,385,130,50}};
    Uint32 now=SDL_GetTicks();
    float delta=last_frame?SDL_min(now-last_frame,120u)/120.f:1.f;
    last_frame=now;
    for(int i=0;i<7;++i) {
        if(!images[i+2]) continue;
        SDL_Rect r=buttons[i];
        if(!images[8]) {if(i==2) r={456,390,81,40}; if(i==5) r={240,385,160,50};}
        if(images[8] && i>=2 && i!=3) {
            const int center=r.x+r.w/2, cy=386;
            const float ratio=float(images[i+2]->w)/images[i+2]->h;
            r.h=SDL_min(i==6?64:42,int(130/ratio));r.w=int(r.h*ratio);
            r.x=center-r.w/2;r.y=cy-r.h/2;
        }
        if(!(images[8] && i>=2 && i!=3)) r.y-=24;
        float goal=(!loading && i==selected)?1.15f:1.f;
        float change=0.15f*delta;
        scales[i]=scales[i]<goal?SDL_min(goal,scales[i]+change):SDL_max(goal,scales[i]-change);
        int w=int(r.w*scales[i]+0.5f),h=int(r.h*scales[i]+0.5f);
        r.x-=(w-r.w)/2; r.y-=(h-r.h)/2; r.w=w; r.h=h;
        if(!loading && i==selected && glows[i]) {
            int px=SDL_max(1,6*w/images[i+2]->w),py=SDL_max(1,6*h/images[i+2]->h);
            SDL_Rect halo={r.x-px,r.y-py,r.w+2*px,r.h+2*py};
            hd_menu_scaled(glows[i],nullptr,frame,&halo);
        }
        Uint8 shade=((i==3 && !continue_slot)||((i==4 || i==5) && !about_panel))?90:((i==selected || loading)?255:178);
        SDL_SetSurfaceColorMod(images[i+2],shade,shade,shade);
        bool ok=draw(i+2,r);
        SDL_SetSurfaceColorMod(images[i+2],255,255,255);
        if(!ok) return false;
    }
    if(dmods_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        hd_menu_blit(about_panel,nullptr,frame,&panel);
#ifdef FREEDINK_DMOD_ONLINE
        if(!online_open)
#endif
#ifdef FREEDINK_DMOD_SELECTOR
        if(!management_open)
#endif
        draw_setting_row(85,40,false,"D-Mods");
#ifdef FREEDINK_DMOD_SELECTOR
        const int count=static_cast<int>(installed_mods.size())+1
#ifdef FREEDINK_DMOD_ONLINE
        +2
#endif
        ;
#ifdef FREEDINK_DMOD_ONLINE
        if(online_open) {
            draw_setting_row(85,40,false,local_open?"Install from File":"Browse the Dink Network");
            if(online_worker) {
                std::string progress;
                if(extracting.load()) {
                    const auto phase=archive_progress.phase.load();
                    if(phase==dmod::ArchivePhase::Publishing)progress="Finalizing installation...";
                    else if(phase==dmod::ArchivePhase::Verifying)
                        progress="Verifying: "+std::to_string(archive_progress.bytes.load()/1024)+" KiB";
                    else {
                        const auto total=archive_progress.total.load(),done=archive_progress.bytes.load();
                        progress="Extracting: "+std::to_string(total?std::min<std::uint64_t>(100,done*100/total):0)+"%";
                    }
                } else {
                    progress=online_install?"Downloading: ":"Loading catalog: ";
                    progress+=std::to_string(online_progress.received.load()/1024)+" KiB";
                }
                draw_setting_row(155,36,false,progress.c_str());
                draw_setting_row(205,36,false,"Circle: Cancel");
            } else if(install_complete) {
                const bool has_file=completed_archive.available();
                if(completion_selection.confirmation) {
                    std::string name=completed_archive.name();
                    while(!name.empty()&&about_font.text(name.c_str())>420)name.pop_back();
                    draw_setting_row(130,36,false,"Delete installation file?");
                    draw_setting_row(170,36,false,name.c_str());
                    draw_setting_row(210,36,false,"D-Mod and saves will be kept.");
                    draw_setting_row(255,36,completion_selection.row==0,"Keep File");
                    draw_setting_row(298,36,completion_selection.row==1,"Delete File");
                } else {
                    std::string name=completed_mod.title;
                    while(!name.empty()&&about_font.text(name.c_str())>420)name.pop_back();
                    draw_setting_row(125,36,false,"Installed successfully");
                    draw_setting_row(167,36,false,name.c_str());
                    draw_setting_row(215,36,completion_selection.row==0,"Play Now");
                    if(has_file)draw_setting_row(258,36,completion_selection.row==1,"Delete Installation File");
                    draw_back(completion_selection.row==(has_file?2:1),has_file?301:258,36);
                    std::string status=online_error;
                    while(!status.empty()&&about_font.text(status.c_str())>420)status.pop_back();
                    if(!status.empty())draw_setting_row(350,36,false,status.c_str());
                }
            } else {
                for(int i=online_top;i<static_cast<int>(local_open?local_files.size():online_entries.size()) && i<online_top+5;++i) {
                    std::string label=local_open?local_files[i]:online_entries[i].title;
                    while(!label.empty() && about_font.text(label.c_str())>420)label.pop_back();
                    draw_setting_row(130+(i-online_top)*40,36,i==online_row,label.c_str());
                }
                draw_dmod_scrollbar(static_cast<int>(local_open?local_files.size():online_entries.size()),online_top);
                std::string status=online_error.empty()?"Cross: Install / Circle: Back":online_error;
                while(!status.empty() && about_font.text(status.c_str())>420)status.pop_back();
                draw_setting_row(350,36,false,status.c_str());
            }
        } else
#endif
        if(management_open) {
            draw_setting_row(85,40,false,"Manage D-Mod");
            std::string name=management_target.title;
            while(!name.empty()&&about_font.text(name.c_str())>420)name.pop_back();
            draw_setting_row(130,36,false,name.c_str());
            if(management_worker) {
                const auto total=management_progress.total.load(),done=management_progress.processed.load();
                draw_setting_row(180,36,false,"Uninstalling D-Mod...");
                const auto status=total?std::to_string(done)+" / "+std::to_string(total)+" files":"Preparing...";
                draw_setting_row(225,36,false,status.c_str());
            } else if(management_selection.confirmation) {
                draw_setting_row(177,36,false,"Uninstall this D-Mod?");
                draw_setting_row(215,36,false,"Saved games will be kept.");
                draw_setting_row(258,36,management_selection.row==0,"Keep D-Mod");
                draw_setting_row(301,36,management_selection.row==1,"Uninstall");
            } else {
                draw_setting_row(185,36,management_selection.row==0,"Play Now");
                draw_setting_row(237,36,management_selection.row==1,"Uninstall");
                draw_back(management_selection.row==2,289,36);
                std::string status=management_error;
                while(!status.empty()&&about_font.text(status.c_str())>420)status.pop_back();
                if(!status.empty())draw_setting_row(350,36,false,status.c_str());
            }
        } else {
        for(int i=mod_top;i<count && i<mod_top+5;++i) {
            const int y=130+(i-mod_top)*40;
            if(i==count-1) draw_back(i==mod_row,y,36);
#ifdef FREEDINK_DMOD_ONLINE
            else if(i==static_cast<int>(installed_mods.size())) draw_setting_row(y,36,i==mod_row,"Browse the Dink Network");
            else if(i==static_cast<int>(installed_mods.size())+1) draw_setting_row(y,36,i==mod_row,"Install from File");
#endif
            else {
                std::string label=installed_mods[i].title;
                while(!label.empty() && about_font.text(label.c_str())>420) label.pop_back();
                draw_setting_row(y,36,i==mod_row,label.c_str());
            }
        }
        draw_dmod_scrollbar(count,mod_top);
        std::string status=mod_status;
        if(status.empty()&&mod_row<static_cast<int>(installed_mods.size()))status="Cross: Play / Square: Manage";
        while(!status.empty()&&about_font.text(status.c_str())>420)status.pop_back();
        if(!status.empty())draw_setting_row(350,36,false,status.c_str());
        }
#endif
    }
    if(about_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        hd_menu_blit(about_panel,nullptr,frame,&panel);
        const char *lines[]={"About GNU FreeDink " FREEDINK_RELEASE,"Dink Smallwood - Seth A. Robinson / RTsoft",
            "GNU FreeDink - Sylvain Beucler and contributors",
            "Native PS5 port - Aykoth","PS5 graphics - ps5-opengl by BlackBearReloaded, Mesa",
            "Enhanced graphics - made with Real-ESRGAN",
            "Free software, GNU GPL v3 or later. No warranty.","Source: github.com/Aykoth/freedink-ps5"};
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        for(int i=0;i<8;++i) {
            int w=about_font.text(lines[i]);
            if(w>0 && w<510) about_font.text(lines[i],frame,(640-w)/2,92+i*32);
        }
        const char *hint="Press any button to close";
        int w=about_font.text(hint);
        about_font.text(hint,frame,(640-w)/2,355);

    }
    if(cheats_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        hd_menu_blit(about_panel,nullptr,frame,&panel);
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        int w=about_font.text("Cheats");
        about_font.text("Cheats",frame,(640-w)/2,92);
        for(int i=0;i<Cheats::rows;++i)
            draw_setting_row(126+i*48,44,cheat_row==i,Cheats::label(i),cheats().value(i));
        draw_back(cheat_row==Cheats::rows,323,44);
        const char *hint="Off again in another quest or when closed";
        w=about_font.text(hint);
        about_font.text(hint,frame,(640-w)/2,375);
    } else if(controller_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        hd_menu_blit(about_panel,nullptr,frame,&panel);
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        int w=about_font.text("Gamepad options");
        about_font.text("Gamepad options",frame,(640-w)/2,84);
        for(int i=0;i<HD_CONTROLLER_ROWS;++i) {
            const char *label=controller_capture.row==i?"Press a button...":
                controller_buttons[hd_controller_button(i)];
            draw_setting_row(109+i*27,26,controller_row==i,controller_actions[i],label);
        }
        draw_setting_row(244,26,false,controller_actions[5],"Options (reserved)");
        draw_setting_row(274,29,controller_row==6,"Restore Defaults");
        draw_back(controller_row==7,305,36);
        char prompt[80];
        const char *hint=controller_saved?"Cross to change - Circle to go back":"Could not save settings";
        if(controller_capture.active()) {
            if(controller_rejected) hint="Use Cross, Circle, Square, Triangle or Touchpad";
            else if(controller_capture.waiting_release) hint="Release button, then press a new one";
            else {
                SDL_snprintf(prompt,sizeof(prompt),"Press a button for %s",controller_actions[controller_capture.row]);
                hint=prompt;
            }
        }
        w=about_font.text(hint);
        about_font.text(hint,frame,(640-w)/2,347);
        if(controller_capture.active()) {
            hint="Options to cancel";
            w=about_font.text(hint);
            about_font.text(hint,frame,(640-w)/2,370);
        }
    } else if(options_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        hd_menu_blit(about_panel,nullptr,frame,&panel);
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        int w=about_font.text("Options");
        about_font.text("Options",frame,(640-w)/2,92);
        const int rows=option_count(), step=rows==9?27:30;
        for(int i=0;i<rows-1;++i) {
            const int row=options_shown()[i];
            char label[80];
            if(row<2) SDL_snprintf(label,sizeof(label),"%s     < %d%% >",row==0?"Music volume":"Sound effects",
                (row==0?Mix_VolumeMusic(-1):Mix_MasterVolume(-1))*100/MIX_MAX_VOLUME);
            else SDL_snprintf(label,sizeof(label),"%s",
                row==6?(hd_enhanced_wanted()?"Graphics     < Enhanced >":"Graphics     < Original >"):
                row==7?screen_shapes[wide_shape()]:
                row==8?(hd_output_automatic()?"Output     < Automatic >":"Output     < 1080p >"):
                row==2?(hd_truecolor_wanted()||hd_enhanced_wanted()?"Colors     < True color >":"Colors     < Original >"):
                row==3?"Gamepad options":"Cheats");
            draw_setting_row((rows==9?118:121)+i*step,step-4,option_row==row,label);
        }
        draw_back(option_row==5,rows==9?333:332,40);
        const char *status=settings_saved?
            (option_row<2?"Left / Right to adjust":option_row==2?(hd_enhanced_wanted()?"Enhanced graphics use true color":"True color suits newer D-Mods"):
             option_row==7?screen_hints[wide_shape()]:
             option_row==8?(hd_output_automatic()!=output_at_start?"Close the game and start it again":hd_output_automatic()?hd_4k_running()?"Follows your TV: 4K now":"Follows your TV: 1080p now":"1080p on every TV"):
             option_row==6?"Enhanced shows the larger pictures":""): "Could not save settings";
        w=about_font.text(status);
        about_font.text(status,frame,(640-w)/2,375);
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_NONE);
    return SDL_BlitSurface(frame,nullptr,target,nullptr)==0;
}
