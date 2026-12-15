#pragma once
#include "../roof_fog_diagnostic/capture.h"
static _Thread_local uintptr_t trace_vertex_return;
static GLuint trace_unknown_programs[16];
static unsigned trace_unknown_count;
static void trace_shader_program(GLuint program){
    uintptr_t manager=0,table=0;uint32_t count=0;bool found=false;
    if(batch_shader_manager_global&&batch_shader_read(batch_shader_manager_global,&manager,sizeof manager)&&manager&&
       batch_shader_read((const void*)(manager+0x20040),&table,sizeof table)&&table&&
       batch_shader_read((const void*)(manager+0x20048),&count,sizeof count)&&count<=4096){
        for(uint32_t i=0;i<count;i++){
            if(!batch_shader_records[i].fragment[0])continue;
            uintptr_t obj=0;GLuint id=0;
            if(batch_shader_read((const void*)(table+(uintptr_t)i*sizeof obj),&obj,sizeof obj)&&obj&&
               batch_shader_read((const void*)obj,&id,sizeof id)&&id==program){
                api->Log("GIB PIXEL shader program=%u handle=%u vertex=%s fragment=%s flags=%llx",program,i,batch_shader_records[i].vertex,batch_shader_records[i].fragment,(unsigned long long)batch_shader_records[i].flags);
                found=true;
            }
        }
    }
    if(!found)api->Log("GIB PIXEL shader program=%u has no recorded native handle",program);
    for(unsigned i=0;i<trace_unknown_count;i++)if(trace_unknown_programs[i]==program)return;
    if(trace_unknown_count>=16)return;
    trace_unknown_programs[trace_unknown_count++]=program;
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
        api->Log("GIB PIXEL fragment source program=%u length=%d map-sample=%d native-floor-projection=%d",program,(int)written,
            strstr(buf,"RAKE_MAP_SAMPLE_V1")!=NULL,strstr(buf,"RAKE_MAP_AREA_PLANE_V1")!=NULL);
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
static struct {bool down,active;double u,v;unsigned draws,changes,area_reports,surface_reports;const char *phase;uintptr_t base;} suspicion_trace;
#include "depth_trace.h"
/* Keep the existing 32-bit texture name and encode the optional stencil
   reading in the unused upper scratch bits. Zero means unavailable. */
static uint64_t trace_pack_texture_stencil(GLuint texture,int stencil){
    return (uint64_t)texture|((uint64_t)(stencil+1)<<32);
}
static int trace_unpack_stencil(uint64_t packed){return (int)(packed>>32)-1;}
static uint64_t suspicion_trace_pixel(int *stencil){
    if(stencil)*stencil=-1;
    if(!suspicion_trace.active||!capture_load())return 0;
    GLint fb=0,view[4]={0};glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,view);
    if(fb!=0||view[2]<=0||view[3]<=0)return 0;
    int x=view[0]+(int)(suspicion_trace.u*view[2]);
    int y=view[1]+(int)((1.0-suspicion_trace.v)*view[3]);
    if(x>=view[0]+view[2])x=view[0]+view[2]-1;
    if(y>=view[1]+view[3])y=view[1]+view[3]-1;
    unsigned char rgba[4]={0};ReadState state;read_begin(&state,true);
    glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    if(stencil){
        GLint bits=0;glGetIntegerv(GL_STENCIL_BITS,&bits);
        if(bits>0&&bits<=8){
            unsigned char value=0;
            glReadPixels(x,y,1,1,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,&value);
            *stencil=value;
        }
    }
    read_end(&state);
    return 0x100000000ull|((uint64_t)rgba[0]<<24)|((uint64_t)rgba[1]<<16)|((uint64_t)rgba[2]<<8)|rgba[3];
}
static void suspicion_trace_phase(const char *phase){
    if(!suspicion_trace.active)return;
    suspicion_trace.phase=phase;
    if(live.loaded&&live.context==wglGetCurrentContext()&&(!strcmp(phase,"ui-entry")||!strcmp(phase,"area-entry")))
        trace_depth_report(phase,suspicion_trace.u,suspicion_trace.v);
    int stencil=-1;uint64_t pixel=suspicion_trace_pixel(&stencil);
    if(pixel)api->Log("GIB PIXEL phase=%s rgba=%08x stencil=%d",phase,(unsigned)pixel,stencil);
    else api->Log("GIB PIXEL phase=%s default framebuffer unavailable",phase);
}
static void suspicion_trace_start(void){
    bool down=api&&api->IsGameFocused&&api->IsGameFocused()&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState(VK_F9)&0x8000);
    if(down&&!suspicion_trace.down){
        (void)write_bmp; /* shared capture header; no image export */
        HWND w=WindowFromDC(wglGetCurrentDC());RECT rect;POINT point;
        if(w&&GetClientRect(w,&rect)&&GetCursorPos(&point)&&ScreenToClient(w,&point)&&rect.right>0&&rect.bottom>0&&point.x>=0&&point.x<rect.right&&point.y>=0&&point.y<rect.bottom){
            suspicion_trace.u=(point.x+.5)/rect.right;suspicion_trace.v=(point.y+.5)/rect.bottom;
            suspicion_trace.active=true;suspicion_trace.draws=suspicion_trace.changes=suspicion_trace.area_reports=suspicion_trace.surface_reports=0;trace_unknown_count=0;
            memset(&depth_trace,0,sizeof depth_trace);
            suspicion_trace.base=(uintptr_t)GetModuleHandleW(NULL);
            api->Log("GIB PIXEL start cursor=%ld,%ld client=%ld,%ld",point.x,point.y,rect.right,rect.bottom);
            suspicion_trace_phase("game-entry");
        }else api->Log("GIB PIXEL unable to locate cursor within GL window");
    }
    suspicion_trace.down=down;
}
static void suspicion_trace_draw_pre(DK2ML_Regs *r){
    r->scratch[1]=r->scratch[2]=r->scratch[3]=0;
    if(!suspicion_trace.active||wall_replay)return;
    /* Native linearization can use an offscreen target; observe it before
       the legacy default-framebuffer-only colour trace returns early. */
    trace_depth_draw(suspicion_trace.u,suspicion_trace.v,suspicion_trace.base,trace_vertex_return);
    int stencil=-1;uint64_t before=suspicion_trace_pixel(area_scope?&stencil:NULL);if(!before)return;
    GLint program=0;glGetIntegerv(0x8b8d,&program);
    GLint active=0,tex0=0;glGetIntegerv(0x84e0,&active);
    if(live.loaded){lActiveTexture(0x84c0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex0);lActiveTexture((GLenum)active);}
    r->scratch[1]=trace_pack_texture_stencil((GLuint)tex0,stencil);
    uintptr_t caller=r->stack?(uintptr_t)r->stack[0]:0;
    r->scratch[2]=before|((uint64_t)(uint32_t)program<<33);
    r->scratch[3]=caller>=suspicion_trace.base?caller-suspicion_trace.base:0;
    suspicion_trace.draws++;
}
static int trace_uniform(GLuint program,const char *name){
    GLint location=lGetUniformLocation(program,name),value=-1;
    if(location>=0)lGetUniformiv(program,location,&value);
    return value;
}
static void trace_overlay_state(GLuint program){
    if(!live.loaded||!program)return;
    GLint active=0,tex=0,format=0,width=0,height=0,src=0,dst=0;
    glGetIntegerv(0x84e0,&active);lActiveTexture(0x84c0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
    if(tex){
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_INTERNAL_FORMAT,&format);
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
    }
    lActiveTexture((GLenum)active);
    glGetIntegerv(0x80c9,&src);glGetIntegerv(0x80c8,&dst);
    api->Log("GIB PIXEL overlay program=%u enabled=%d map-ready=%d live-enabled=%d map-space=%d surface-depth=%d grenade-ring=%d trajectory=%d batch=%d native-inTex0=%d texture0=%d format=0x%x size=%dx%d depth-test=%d stencil-test=%d blend=%d src=0x%x dst=0x%x",
        program,enable_setting.value,live.map_ready,trace_uniform(program,"rakeLiveEnabled"),trace_uniform(program,"rakeMapSpace"),
        trace_uniform(program,"rakeAreaDepthEnabled"),trace_uniform(program,"rakeGrenadeRing"),trace_uniform(program,"rakeLiveTrajectory"),trace_uniform(program,"rakeBatchSuspicion"),
        trace_uniform(program,"inTex0"),tex,(unsigned)format,width,height,glIsEnabled(GL_DEPTH_TEST),glIsEnabled(GL_STENCIL_TEST),glIsEnabled(GL_BLEND),(unsigned)src,(unsigned)dst);
}
static void suspicion_trace_draw_post(DK2ML_Regs *r){
    if(!suspicion_trace.active||!r->scratch[2])return;
    int stencil_before=trace_unpack_stencil(r->scratch[1]),stencil_after=-1;
    uint64_t before=r->scratch[2]&0x1ffffffffull,after=suspicion_trace_pixel(area_scope?&stencil_after:NULL);
    if(!after)return;
    /* Include unchanged colour draws, otherwise a correctly masked control
       pixel supplies no stencil evidence. Only manual traced frames reach here. */
    if(area_scope&&suspicion_trace.area_reports<512){
        suspicion_trace.area_reports++;
        GLint func=0,ref=0,mask=0,write=0;
        glGetIntegerv(GL_STENCIL_FUNC,&func);glGetIntegerv(GL_STENCIL_REF,&ref);
        glGetIntegerv(GL_STENCIL_VALUE_MASK,&mask);glGetIntegerv(GL_STENCIL_WRITEMASK,&write);
        uintptr_t wrapper=trace_vertex_return>=suspicion_trace.base?trace_vertex_return-suspicion_trace.base:0;
        GLuint program=(GLuint)(r->scratch[2]>>33);
        api->Log("GIB STENCIL draw=%u caller-rva=0x%llx vertex-parent-rva=0x%llx program=%u rgba=%08x->%08x stencil=%d->%d test=%d func=0x%x ref=0x%x mask=0x%x write=0x%x live-enabled=%d map-space=%d",
            suspicion_trace.draws,(unsigned long long)r->scratch[3],(unsigned long long)wrapper,program,
            (unsigned)before,(unsigned)after,stencil_before,stencil_after,glIsEnabled(GL_STENCIL_TEST),
            (unsigned)func,(unsigned)ref,(unsigned)mask,(unsigned)write,
            program&&live.loaded?trace_uniform(program,"rakeLiveEnabled"):-1,
            program&&live.loaded?trace_uniform(program,"rakeMapSpace"):-1);
    }
    if((uint32_t)before==(uint32_t)after)return;
    suspicion_trace.changes++;
    if(suspicion_trace.changes<=512){
        uintptr_t wrapper=trace_vertex_return>=suspicion_trace.base?trace_vertex_return-suspicion_trace.base:0;
        GLuint program=(GLuint)(r->scratch[2]>>33);
        api->Log("GIB PIXEL draw=%u phase=%s caller-rva=0x%llx vertex-parent-rva=0x%llx program=%u texture0=%u rgba=%08x->%08x scopes=%u/%u/%u",
            suspicion_trace.draws,suspicion_trace.phase,(unsigned long long)r->scratch[3],(unsigned long long)wrapper,program,(unsigned)r->scratch[1],(unsigned)before,(unsigned)after,area_scope,fov_scope,suspicion_scope);
        if(program){trace_overlay_state(program);trace_shader_program(program);}
    }
}
static int suspicion_trace_game_pre(DK2ML_Regs *r,void *u){
    (void)r;(void)u;suspicion_trace_start();return DK2ML_CALL_ORIGINAL;
}
static void suspicion_trace_game_post(DK2ML_Regs *r,void *u){
    (void)r;(void)u;if(!suspicion_trace.active)return;
    suspicion_trace_phase("game-exit");
    api->Log("GIB PIXEL end draws=%u changes=%u area-stencil-reports=%u surface-reports=%u",suspicion_trace.draws,suspicion_trace.changes,suspicion_trace.area_reports,suspicion_trace.surface_reports);
    api->Log("GIB DEPTH end linearize-seen=%d height-fog-seen=%d producer=%u depth-texture=%u grenade-samples=%u",depth_trace.linear_seen,depth_trace.fog_seen,depth_trace.output,depth_trace.depth.id,depth_trace.area_samples);
    suspicion_trace.active=false;
}
