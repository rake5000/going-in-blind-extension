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

/* Shader attribution is diagnostic-only. Record native shader handles and paths
   at RequestShader, then resolve the actual OpenGL program on a traced draw.
   Table layout and program ID are verified against 114-B before enabling it.
   No shader replacement or graphics state changes. */
static _Thread_local uintptr_t trace_vertex_return;
static const unsigned char *trace_manager_global;
static struct {char vertex[160],fragment[160];uint64_t flags;} trace_shader_records[4096];
// The 0.9.11 runtime trace attributed the leak to this exact native variant.
static bool trace_batch_shader_matches(uint16_t handle){
    return handle<sizeof trace_shader_records/sizeof trace_shader_records[0]&&
        trace_shader_records[handle].flags==0x1400000ull&&
        !strcmp(trace_shader_records[handle].vertex,"data/shaders/unified.vert")&&
        !strcmp(trace_shader_records[handle].fragment,"data/shaders/unified.frag");
}
static bool trace_read(const void *src,void *dst,size_t bytes){
    SIZE_T read=0;return src&&ReadProcessMemory(GetCurrentProcess(),src,dst,bytes,&read)&&read==bytes;
}
static int trace_shader_request_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=r->rcx;r->scratch[1]=r->rdx;r->scratch[2]=r->r8;r->scratch[3]=0;
    (void)trace_read((const void*)(uintptr_t)r->r9,&r->scratch[3],sizeof r->scratch[3]);
    return DK2ML_CALL_ORIGINAL;
}
static void trace_shader_request_post(DK2ML_Regs *r,void *u){
    (void)u;uintptr_t manager=0;
    if(!trace_manager_global||!trace_read(trace_manager_global,&manager,sizeof manager)||manager!=r->scratch[0])return;
    uint32_t handle=(uint32_t)r->rax;
    if(handle>=sizeof trace_shader_records/sizeof trace_shader_records[0])return;
    const char *vert=(const char*)(uintptr_t)r->scratch[1],*frag=(const char*)(uintptr_t)r->scratch[2];
    snprintf(trace_shader_records[handle].vertex,sizeof trace_shader_records[handle].vertex,"%.159s",vert?vert:"");
    snprintf(trace_shader_records[handle].fragment,sizeof trace_shader_records[handle].fragment,"%.159s",frag?frag:"");
    trace_shader_records[handle].flags=r->scratch[3];
}
static void trace_shader_program(GLuint program){
    uintptr_t manager=0,table=0;uint32_t count=0;bool found=false;
    if(trace_manager_global&&trace_read(trace_manager_global,&manager,sizeof manager)&&manager&&
       trace_read((const void*)(manager+0x20040),&table,sizeof table)&&table&&
       trace_read((const void*)(manager+0x20048),&count,sizeof count)&&count<=4096){
        for(uint32_t i=0;i<count;i++){
            if(!trace_shader_records[i].fragment[0])continue;
            uintptr_t obj=0;GLuint id=0;
            if(trace_read((const void*)(table+(uintptr_t)i*sizeof obj),&obj,sizeof obj)&&obj&&
               trace_read((const void*)obj,&id,sizeof id)&&id==program){
                api->Log("GIB PIXEL shader program=%u handle=%u vertex=%s fragment=%s flags=%llx",program,i,trace_shader_records[i].vertex,trace_shader_records[i].fragment,(unsigned long long)trace_shader_records[i].flags);
                found=true;
            }
        }
    }
    if(!found)api->Log("GIB PIXEL shader program=%u has no recorded native handle",program);
    /* Driver source is an additional independent clue if shader objects are retained. */
    void (APIENTRY *attached)(GLuint,GLsizei,GLsizei*,GLuint*)=(void*)wglGetProcAddress("glGetAttachedShaders");
    void (APIENTRY *getiv)(GLuint,GLenum,GLint*)=(void*)wglGetProcAddress("glGetShaderiv");
    void (APIENTRY *source)(GLuint,GLsizei,GLsizei*,char*)=(void*)wglGetProcAddress("glGetShaderSource");
    if((uintptr_t)attached<=3||(intptr_t)attached==-1||(uintptr_t)getiv<=3||(intptr_t)getiv==-1||(uintptr_t)source<=3||(intptr_t)source==-1)return;
    GLuint shaders[8]={0};GLsizei n=0;attached(program,8,&n,shaders);
    for(GLsizei i=0;i<n;i++){
        GLint type=0,len=0;getiv(shaders[i],0x8b4f,&type);if(type!=0x8b30)continue;
        getiv(shaders[i],0x8b88,&len);if(len<=1||len>262144)continue;
        char *buf=malloc((size_t)len);if(!buf)continue;
        GLsizei written=0;source(shaders[i],len,&written,buf);
        /* Export the actual fragment source once per changed draw into the log
           as bounded lines. This is manual diagnostic output only. */
        api->Log("GIB PIXEL fragment source program=%u length=%d",program,(int)written);
        for(char *line=buf;written>0&&line<buf+written;){
            char *end=memchr(line,'\n',(size_t)(buf+written-line));if(!end)end=buf+written;
            size_t remaining=(size_t)(end-line);
            while(remaining){int chunk=remaining>400?400:(int)remaining;api->Log("GIB PIXEL GLSL %.*s",chunk,line);line+=chunk;remaining-=(size_t)chunk;}
            line=end<buf+written?end+1:end;
        }
        free(buf);
    }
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
    if(suspicion_trace.changes<=512){
        uintptr_t wrapper=trace_vertex_return>=suspicion_trace.base?trace_vertex_return-suspicion_trace.base:0;
        GLuint program=(GLuint)(r->scratch[2]>>33);
        api->Log("GIB PIXEL draw=%u phase=%s caller-rva=0x%llx vertex-parent-rva=0x%llx program=%u rgba=%08x->%08x scopes=%u/%u/%u",
            suspicion_trace.draws,suspicion_trace.phase,(unsigned long long)r->scratch[3],(unsigned long long)wrapper,program,(unsigned)before,(unsigned)after,area_scope,fov_scope,suspicion_scope);
        if(program&&suspicion_trace.changes<=16)trace_shader_program(program);
    }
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
