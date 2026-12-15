#pragma once
/* Supplement grenade consumers with official roof geometry at its native
   height. The normal GIB surface capture and the FOV consumer are unchanged.
   This is one extra roof-only pass, never a replay of scene objects. */
static void (*wall_render_roofs)(bool,int,void*);
static _Thread_local bool wall_replay;
#define FOM_MAP_SIZE 2048
static struct {
    HGLRC context;GLuint target,resolve,texture,multisample;
    int width,height,samples;GLfloat positions[32][2];
    bool attempted,valid,fast_used,programmed,map_mode;unsigned passes,errors;GLenum error;
} wall_roofs;
#include "roof_surface.h"
static void wall_reset(void){roof_surface.valid=false;wall_roofs.attempted=wall_roofs.valid=false;live.roof_aligned=false;live_wall_ready=false;live_primary_mask=0;live.map_ready=false;live.map_binding=-1;live.map_rejected=0;live.map_rejected_program=0;}
/* Prepare the native scene route without allocating/copying scene color or
   depth/stencil, whether the game renders to the window or an offscreen FBO. */
#ifdef FOG_MASK_TEST
/* Force the production standard route on an ARB-capable regression GPU. */
static bool roof_force_standard_samples;
#endif
static bool roof_direct_prepare(bool map){
    if(!live_load()||!live.observed||live.phase)return false;
    GLenum entry=live_errors(&live.entry_errors);if(entry)live.entry_error=entry;
    GLint fb,view[4];glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,view);
    if(fb!=live.observed_fb||memcmp(view,live.observed_view,sizeof view)||view[0]||view[1]||view[2]<=0||view[3]<=0||view[2]>16384||view[3]>16384){live.failure=1;return false;}
    glGetIntegerv(0x80a9,&live.samples);if(live.samples>32){live.failure=2;return false;}
    memcpy(live.view,view,sizeof view);live.width=view[2];live.height=view[3];memset(live.positions,0,sizeof live.positions);
    live.roof_aligned=false;
    /* The isolated roof mask does not copy native color/depth/stencil samples.
       A standard fixed-location MSAA texture is sufficient when exact native
       sample positions cannot be reproduced. Only subpixel edges may differ. */
    if(!map&&live.samples&&!live.sample_locations_rejected&&live_sample_locations_available()
#ifdef FOG_MASK_TEST
       &&!roof_force_standard_samples
#endif
    ){
        GLint programmed=0,grid=0;lGetFramebufferParameteriv(L_DRAW,0x9342,&programmed);lGetFramebufferParameteriv(L_DRAW,0x9343,&grid);
        if(!(programmed&&grid)){
            for(GLint i=0;i<live.samples;i++)lGetMultisamplefv(programmed?0x9341:0x8e50,(GLuint)i,live.positions[i]);
            live.roof_aligned=true;
        }
        GLenum error=live_errors(&live.entry_errors);
        if(error){live.entry_error=error;live.roof_aligned=false;live.sample_locations_rejected=true;}
        if(!live.roof_aligned)memset(live.positions,0,sizeof live.positions);
    }
    return true;
}
static bool wall_allocate(bool map){
    int width=map?FOM_MAP_SIZE:live.width,height=map?FOM_MAP_SIZE:live.height,samples=map?0:live.samples;
    bool aligned=samples&&(!live.direct_mode||live.roof_aligned);
    if(wall_roofs.context!=live.context){memset(&wall_roofs,0,sizeof wall_roofs);wall_roofs.context=live.context;wall_roofs.attempted=true;}
    if(wall_roofs.texture&&wall_roofs.width==width&&wall_roofs.height==height&&wall_roofs.samples==samples&&wall_roofs.map_mode==map&&wall_roofs.programmed==aligned&&!memcmp(wall_roofs.positions,live.positions,sizeof wall_roofs.positions))return true;
    /* Invalidate the cache before allocation so a failed attempt cannot reuse it. */
    wall_roofs.width=0;
    GLint target,binding,ms_binding,unpack;glGetIntegerv(L_DRAW_BINDING,&target);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(0x9104,&ms_binding);glGetIntegerv(0x88ef,&unpack);lBindBuffer(0x88ec,0);
    if(!wall_roofs.target)lGenFramebuffers(1,&wall_roofs.target);if(!wall_roofs.resolve)lGenFramebuffers(1,&wall_roofs.resolve);
    if(!wall_roofs.texture)glGenTextures(1,&wall_roofs.texture);if(!wall_roofs.multisample)glGenTextures(1,&wall_roofs.multisample);
    glBindTexture(GL_TEXTURE_2D,wall_roofs.texture);glTexImage2D(GL_TEXTURE_2D,0,0x8229,width,height,0,GL_RED,GL_UNSIGNED_BYTE,NULL);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,map?GL_LINEAR:GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,map?GL_LINEAR:GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
    lBindFramebuffer(L_DRAW,wall_roofs.resolve);lFramebufferTexture2D(L_DRAW,L_COLOR,GL_TEXTURE_2D,wall_roofs.texture,0);glDrawBuffer(L_COLOR);bool ok=lCheckFramebufferStatus(L_DRAW)==0x8cd5;
    lBindFramebuffer(L_DRAW,wall_roofs.target);
    if(samples){
        glBindTexture(L_MS,wall_roofs.multisample);lTexImage2DMultisample(L_MS,samples,0x8229,width,height,GL_TRUE);lFramebufferTexture2D(L_DRAW,L_MASK,L_MS,wall_roofs.multisample,0);
        if(aligned){lFramebufferSampleLocationsfvARB(L_DRAW,0,samples,&live.positions[0][0]);lFramebufferParameteri(L_DRAW,0x9343,GL_FALSE);lFramebufferParameteri(L_DRAW,0x9342,GL_TRUE);wall_roofs.programmed=true;}
    }else lFramebufferTexture2D(L_DRAW,L_MASK,GL_TEXTURE_2D,wall_roofs.texture,0);
    /* Clear our own prior programmable state when switching routes. On a
       driver without the extension this flag is never set. */
    if(!aligned&&wall_roofs.programmed){lFramebufferParameteri(L_DRAW,0x9342,GL_FALSE);wall_roofs.programmed=false;}
    GLenum buffers[8]={GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,L_MASK};lDrawBuffers(8,buffers);ok=(lCheckFramebufferStatus(L_DRAW)==0x8cd5)&&ok;
    GLenum error=live_errors(&wall_roofs.errors);if(error)wall_roofs.error=error;
    lBindFramebuffer(L_DRAW,(GLuint)target);glBindTexture(GL_TEXTURE_2D,(GLuint)binding);glBindTexture(L_MS,(GLuint)ms_binding);lBindBuffer(0x88ec,(GLuint)unpack);
    if(!ok||error)return false;
    wall_roofs.width=width;wall_roofs.height=height;wall_roofs.samples=samples;wall_roofs.map_mode=map;memcpy(wall_roofs.positions,live.positions,sizeof wall_roofs.positions);return true;
}
static void wall_capture(void *shader){
    if((!live.direct_mode&&(!live.phase||!live.valid))||wall_roofs.attempted||!shader||!wall_render_roofs)return;
    wall_roofs.attempted=true;
    GLint current,model,program,probe,vao;glGetIntegerv(L_DRAW_BINDING,&current);if((GLuint)current!=(live.direct_mode?(GLuint)live.observed_fb:live.mirror))return;glGetIntegerv(0x8b8d,&current);memcpy(&program,shader,4);memcpy(&model,(const char*)shader+0x10,4);
    glGetIntegerv(0x85b5,&vao);/* The audited helper returns with VAO/cache zero. */
    if(current!=program||model<0||vao!=0)return;
    probe=live_location((GLuint)program,U_COVERAGE);if(probe<0)return;
    /* 114-B only. If the exact vertex projection patch or the native
       map uniform block is unavailable, preserve the old screen route. */
    GLint map_uniform=live_location((GLuint)program,U_MAP_CAPTURE),map_binding=-1,buffer=0;
    GLuint block;
    bool map=live.direct_mode&&separate_guarded_paths&&map_uniform>=0&&
        live_map_binding((GLuint)program,&block,&map_binding);
    if(map){lGetIntegeri_v(0x8a28,(GLuint)map_binding,&buffer);map=buffer!=0;}
    if(live.direct_mode&&!roof_direct_prepare(map))return;
    if(!wall_allocate(map)){
        if(map||!live.direct_mode||!live.roof_aligned){live.failure=5;return;}
        /* A driver can advertise the extension but reject our programmed FBO.
           Retry once with standard locations and remember this for the context. */
        live.roof_aligned=false;live.sample_locations_rejected=true;memset(live.positions,0,sizeof live.positions);
        if(!wall_allocate(false)){live.failure=5;return;}
    }
    GLfloat matrix[12];GLint old_probe;lGetUniformfv((GLuint)program,model,matrix);lGetUniformiv((GLuint)program,probe,&old_probe);
    LiveDraw state={0};lGetBooleani_v(GL_COLOR_WRITEMASK,7,state.mask);state.blend=lIsEnabledi(GL_BLEND,7);lGetIntegeri_v(0x80c9,7,&state.src);lGetIntegeri_v(0x80c8,7,&state.dst);lGetIntegeri_v(0x80cb,7,&state.srca);lGetIntegeri_v(0x80ca,7,&state.dsta);lGetIntegeri_v(0x8009,7,&state.eq);lGetIntegeri_v(0x883d,7,&state.eqa);
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),stencil=glIsEnabled(GL_STENCIL_TEST),scissor=glIsEnabled(GL_SCISSOR_TEST),cull=glIsEnabled(GL_CULL_FACE);
    GLint old_map=0;if(map)lGetUniformiv((GLuint)program,map_uniform,&old_map);
    glGetIntegerv(L_DRAW_BINDING,&current);lBindFramebuffer(L_DRAW,wall_roofs.target);lColorMaski(7,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDisable(GL_SCISSOR_TEST);const GLfloat zero[4]={0};lClearBufferfv(0x1800,7,zero);if(scissor&&!map)glEnable(GL_SCISSOR_TEST);
    if(map){glViewport(0,0,wall_roofs.width,wall_roofs.height);glDisable(GL_CULL_FACE);lUniform1i(map_uniform,1);}
    glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);lEnablei(GL_BLEND,7);lBlendEquationSeparatei(7,0x8008,0x8008);lBlendFuncSeparatei(7,GL_ONE,GL_ONE,GL_ONE,GL_ONE);lUniform1i(probe,1);
    GLint fast=live_location((GLuint)program,U_ROOF),old_fast=0;if(fast>=0){lGetUniformiv((GLuint)program,fast,&old_fast);lUniform1i(fast,FOM_FAST_ROOF?1:0);}wall_roofs.fast_used=fast>=0&&FOM_FAST_ROOF;
    int timer=perf_begin(P_ROOF);LONGLONG cpu=perf_cpu_begin();
    wall_replay=true;if(live.direct_mode)wall_render_roofs(true,2,shader);wall_render_roofs(false,2,shader);wall_replay=false;
    perf_cpu_add(cpu,P_ROOF);perf_end(timer);if(fast>=0)lUniform1i(fast,old_fast);
    lUniformMatrix3x4fv(model,1,GL_FALSE,matrix);lUniform1i(probe,old_probe);
    if(map){lUniform1i(map_uniform,old_map);glViewport(live.view[0],live.view[1],live.view[2],live.view[3]);if(cull)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);if(scissor)glEnable(GL_SCISSOR_TEST);else glDisable(GL_SCISSOR_TEST);}
    if(depth)glEnable(GL_DEPTH_TEST);if(stencil)glEnable(GL_STENCIL_TEST);lColorMaski(7,state.mask[0],state.mask[1],state.mask[2],state.mask[3]);lBlendFuncSeparatei(7,(GLenum)state.src,(GLenum)state.dst,(GLenum)state.srca,(GLenum)state.dsta);lBlendEquationSeparatei(7,(GLenum)state.eq,(GLenum)state.eqa);if(state.blend)lEnablei(GL_BLEND,7);else lDisablei(GL_BLEND,7);lBindFramebuffer(L_DRAW,(GLuint)current);
    GLenum error=live_errors(&wall_roofs.errors);if(error)wall_roofs.error=error;
    wall_roofs.valid=error==0;if(wall_roofs.valid&&map)live.map_binding=map_binding;wall_roofs.passes++;
    if(wall_roofs.valid&&map)roof_surface_capture(shader,(GLuint)program,model,probe,map_uniform);
}
static void wall_finish(void){
    live_wall_ready=false;if(!live.ready||!wall_roofs.valid)return;
    if(live.samples&&!live_copy(wall_roofs.target,L_MASK,wall_roofs.resolve,GL_COLOR_BUFFER_BIT))return;
    live_wall_texture=wall_roofs.texture;live_wall_ready=true;
}
static bool roof_direct_finish(void){
    live.ready=live_wall_ready=live.map_ready=false;if(!wall_roofs.valid||live.phase){if(!live.failure)live.failure=10;return false;}
    if(wall_roofs.samples&&!live_copy(wall_roofs.target,L_MASK,wall_roofs.resolve,GL_COLOR_BUFFER_BIT)){live.failure=8;return false;}
    live_primary_mask=wall_roofs.texture;live.map_ready=wall_roofs.map_mode;live.valid=live.ready=true;return true;
}
static int roofs_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=!wall_replay&&enable_setting.value&&(live.phase||live.direct_mode)&&(r->rcx&255)==1&&(unsigned)r->rdx==2?r->r8:0;
    if(r->scratch[0]&&live.direct_mode&&!wall_roofs.attempted)live_observe();
    return DK2ML_CALL_ORIGINAL;
}
static void roofs_post(DK2ML_Regs *r,void *u){(void)u;if(r->scratch[0])wall_capture((void*)(uintptr_t)r->scratch[0]);}
