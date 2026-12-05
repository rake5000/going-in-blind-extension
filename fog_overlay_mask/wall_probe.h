#pragma once
/* Manual-only image export. The live capture algorithm is not changed. */
#include "../roof_fog_diagnostic/capture.h"
static struct {bool down,requested;unsigned count;struct {GLint program;unsigned area,path;bool standard,trajectory;} draws[128];} wall_probe;
static wchar_t wall_probe_directory[32768];
static void wall_probe_poll(void){
    bool down=api->IsGameFocused()&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState(VK_F10)&0x8000);
    if(down&&!wall_probe.down){wall_probe.requested=true;wall_probe.count=0;api->Log("Wall coverage probe armed for current UI frame");}wall_probe.down=down;
}
static void wall_probe_draw(bool standard,bool trajectory){
    if(!wall_probe.requested||wall_probe.count>=128)return;unsigned i=wall_probe.count++;glGetIntegerv(0x8b8d,&wall_probe.draws[i].program);wall_probe.draws[i].area=area_scope;wall_probe.draws[i].path=fov_scope;wall_probe.draws[i].standard=standard;wall_probe.draws[i].trajectory=trajectory;
}
static bool wall_probe_save(const wchar_t *game_dir){
    if(!live.ready||!capture_load())return false;GLint view[4],fb;glGetIntegerv(GL_VIEWPORT,view);glGetIntegerv(L_DRAW_BINDING,&fb);if(fb!=0||memcmp(view,live.view,sizeof view))return false;
    SYSTEMTIME t;GetLocalTime(&t);wchar_t *folder=wall_probe_directory,path[32768];if(swprintf(folder,32768,L"%lsGIBWall-%04u%02u%02u-%02u%02u%02u-%03u\\",game_dir,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds)<0||!CreateDirectoryW(folder,NULL))return false;
    size_t n=(size_t)live.width*live.height;unsigned char *mask=malloc(n),*scene=malloc(n*4);bool ok=false;
    if(mask&&scene){
        ReadState state;read_begin(&state,false);GLint draw_read;glGetIntegerv(L_READ_BINDING,&draw_read);bind_framebuffer(L_READ,live.direct_mode?wall_roofs.resolve:live.resolve);GLint old;glGetIntegerv(GL_READ_BUFFER,&old);glReadBuffer(L_COLOR);glReadPixels(0,0,live.width,live.height,GL_RED,GL_UNSIGNED_BYTE,mask);glReadBuffer((GLenum)old);bind_framebuffer(L_READ,(GLuint)draw_read);read_end(&state);
        swprintf(path,32768,L"%lsconcealment.pgm",folder);FILE *f=_wfopen(path,L"wb");if(f){ok=fprintf(f,"P5\n%d %d\n255\n",live.width,live.height)>0;for(int y=live.height-1;y>=0;y--)ok=(fwrite(mask+(size_t)y*live.width,1,(size_t)live.width,f)==(size_t)live.width)&&ok;fclose(f);}
        if(live_wall_ready){
            read_begin(&state,false);glGetIntegerv(L_READ_BINDING,&draw_read);bind_framebuffer(L_READ,wall_roofs.resolve);glGetIntegerv(GL_READ_BUFFER,&old);glReadBuffer(L_COLOR);glReadPixels(0,0,live.width,live.height,GL_RED,GL_UNSIGNED_BYTE,mask);glReadBuffer((GLenum)old);bind_framebuffer(L_READ,(GLuint)draw_read);read_end(&state);
            swprintf(path,32768,L"%lswall-supplement.pgm",folder);f=_wfopen(path,L"wb");if(f){ok=(fprintf(f,"P5\n%d %d\n255\n",live.width,live.height)>0)&&ok;for(int y=live.height-1;y>=0;y--)ok=(fwrite(mask+(size_t)y*live.width,1,(size_t)live.width,f)==(size_t)live.width)&&ok;fclose(f);}else ok=false;
        }
        read_begin(&state,true);glReadPixels(0,0,live.width,live.height,GL_RGBA,GL_UNSIGNED_BYTE,scene);read_end(&state);swprintf(path,32768,L"%lsscene.bmp",folder);ok=write_bmp(path,scene,live.width,live.height,-2)&&ok;
        swprintf(path,32768,L"%lsdraws.csv",folder);f=_wfopen(path,L"wb");if(f){fputs("Program,AreaScope,PathScope,StandardMaskBound,ThrowMaskBound\n",f);for(unsigned i=0;i<wall_probe.count;i++)fprintf(f,"%d,%u,%u,%d,%d\n",wall_probe.draws[i].program,wall_probe.draws[i].area,wall_probe.draws[i].path,wall_probe.draws[i].standard,wall_probe.draws[i].trajectory);fclose(f);}else ok=false;
    }
    free(mask);free(scene);api->Log("Wall coverage probe %s in %ls",ok?"saved":"partially saved",folder);return ok;
}

/* Manual one-pixel draw attribution. No readbacks on ordinary frames.
   Sample the same default-framebuffer pixel before/after each native draw. */
static struct {bool down,active;double u,v;unsigned draws,changes;const char *phase;uintptr_t base;} suspicion_trace;
static uint64_t suspicion_trace_pixel(void){
    if(!suspicion_trace.active||!capture_load())return 0;
    GLint fb=0,view[4]={0};glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,view);
    if(fb!=0||view[2]<=0||view[3]<=0)return 0;
    int x=view[0]+(int)(suspicion_trace.u*view[2]);
    int y=view[1]+(int)((1.0-suspicion_trace.v)*view[3]);
    if(x>=view[0]+view[2])x=view[0]+view[2]-1;
    if(y>=view[1]+view[3])y=view[1]+view[3]-1;
    unsigned char rgba[4]={0};ReadState state;read_begin(&state,true);
    glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba);read_end(&state);
    return 0x100000000ull|((uint64_t)rgba[0]<<24)|((uint64_t)rgba[1]<<16)|((uint64_t)rgba[2]<<8)|rgba[3];
}
static void suspicion_trace_phase(const char *phase){
    if(!suspicion_trace.active)return;
    suspicion_trace.phase=phase;uint64_t pixel=suspicion_trace_pixel();
    if(pixel)api->Log("GIB PIXEL phase=%s rgba=%08x",phase,(unsigned)pixel);
    else api->Log("GIB PIXEL phase=%s default framebuffer unavailable",phase);
}
static void suspicion_trace_start(void){
    bool down=api&&api->IsGameFocused()&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState(VK_F9)&0x8000);
    if(down&&!suspicion_trace.down){
        HWND w=WindowFromDC(wglGetCurrentDC());RECT rect;POINT point;
        if(w&&GetClientRect(w,&rect)&&GetCursorPos(&point)&&ScreenToClient(w,&point)&&rect.right>0&&rect.bottom>0&&point.x>=0&&point.x<rect.right&&point.y>=0&&point.y<rect.bottom){
            suspicion_trace.u=(point.x+.5)/rect.right;suspicion_trace.v=(point.y+.5)/rect.bottom;
            suspicion_trace.active=true;suspicion_trace.draws=suspicion_trace.changes=0;
            suspicion_trace.base=(uintptr_t)GetModuleHandleW(NULL);
            api->Log("GIB PIXEL start cursor=%ld,%ld client=%ld,%ld",point.x,point.y,rect.right,rect.bottom);
            suspicion_trace_phase("game-entry");
        }else api->Log("GIB PIXEL unable to locate cursor within GL window");
    }
    suspicion_trace.down=down;
}
static void suspicion_trace_draw_pre(DK2ML_Regs *r){
    r->scratch[2]=r->scratch[3]=0;
    if(!suspicion_trace.active||wall_replay)return;
    uint64_t before=suspicion_trace_pixel();if(!before)return;
    GLint program=0;glGetIntegerv(0x8b8d,&program);
    uintptr_t caller=r->stack?(uintptr_t)r->stack[0]:0;
    r->scratch[2]=before|((uint64_t)(uint32_t)program<<33);
    r->scratch[3]=caller>=suspicion_trace.base?caller-suspicion_trace.base:0;
    suspicion_trace.draws++;
}
static void suspicion_trace_draw_post(DK2ML_Regs *r){
    if(!suspicion_trace.active||!r->scratch[2])return;
    uint64_t before=r->scratch[2]&0x1ffffffffull,after=suspicion_trace_pixel();
    if(!after||(uint32_t)before==(uint32_t)after)return;
    suspicion_trace.changes++;
    if(suspicion_trace.changes<=512)api->Log("GIB PIXEL draw=%u phase=%s caller-rva=0x%llx program=%u rgba=%08x->%08x scopes=%u/%u/%u",
        suspicion_trace.draws,suspicion_trace.phase,(unsigned long long)r->scratch[3],(unsigned)(r->scratch[2]>>33),(unsigned)before,(unsigned)after,area_scope,fov_scope,suspicion_scope);
}
static int suspicion_trace_game_pre(DK2ML_Regs *r,void *u){
    (void)r;(void)u;suspicion_trace_start();return DK2ML_CALL_ORIGINAL;
}
static void suspicion_trace_game_post(DK2ML_Regs *r,void *u){
    (void)r;(void)u;if(!suspicion_trace.active)return;
    suspicion_trace_phase("game-exit");
    api->Log("GIB PIXEL end draws=%u changes=%u",suspicion_trace.draws,suspicion_trace.changes);
    suspicion_trace.active=false;
}
