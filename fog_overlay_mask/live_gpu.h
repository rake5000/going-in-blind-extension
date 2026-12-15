#pragma once
#include <GL/gl.h>
#include "runtime_mode.h"
#include "map_math.h"
#define L_PROC(ret,name,args) static ret (APIENTRY *l##name) args
L_PROC(void,BindFramebuffer,(GLenum,GLuint));L_PROC(void,GenFramebuffers,(GLsizei,GLuint*));
L_PROC(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint));
L_PROC(void,FramebufferRenderbuffer,(GLenum,GLenum,GLenum,GLuint));L_PROC(GLenum,CheckFramebufferStatus,(GLenum));
L_PROC(void,GenRenderbuffers,(GLsizei,GLuint*));L_PROC(void,BindRenderbuffer,(GLenum,GLuint));
L_PROC(void,RenderbufferStorage,(GLenum,GLenum,GLsizei,GLsizei));L_PROC(void,RenderbufferStorageMultisample,(GLenum,GLsizei,GLenum,GLsizei,GLsizei));
L_PROC(void,TexImage2DMultisample,(GLenum,GLsizei,GLenum,GLsizei,GLsizei,GLboolean));
L_PROC(void,DrawBuffers,(GLsizei,const GLenum*));L_PROC(void,ClearBufferfv,(GLenum,GLint,const GLfloat*));
L_PROC(void,BlitFramebuffer,(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum));
L_PROC(void,GetFramebufferAttachmentParameteriv,(GLenum,GLenum,GLenum,GLint*));
L_PROC(void,GetFramebufferParameteriv,(GLenum,GLenum,GLint*));L_PROC(void,FramebufferParameteri,(GLenum,GLenum,GLint));
L_PROC(const GLubyte*,GetStringi,(GLenum,GLuint));
L_PROC(void,GetMultisamplefv,(GLenum,GLuint,GLfloat*));L_PROC(void,FramebufferSampleLocationsfvARB,(GLenum,GLuint,GLsizei,const GLfloat*));
L_PROC(GLint,GetUniformLocation,(GLuint,const char*));L_PROC(void,Uniform1i,(GLint,GLint));
L_PROC(void,GetUniformfv,(GLuint,GLint,GLfloat*));L_PROC(void,GetUniformiv,(GLuint,GLint,GLint*));
L_PROC(void,UniformMatrix3x4fv,(GLint,GLsizei,GLboolean,const GLfloat*));
L_PROC(void,UniformMatrix4fv,(GLint,GLsizei,GLboolean,const GLfloat*));L_PROC(void,Uniform2f,(GLint,GLfloat,GLfloat));
L_PROC(GLuint,GetUniformBlockIndex,(GLuint,const char*));L_PROC(void,GetActiveUniformBlockiv,(GLuint,GLuint,GLenum,GLint*));L_PROC(void,UniformBlockBinding,(GLuint,GLuint,GLuint));
L_PROC(void,GetIntegeri_v,(GLenum,GLuint,GLint*));L_PROC(void,GetBooleani_v,(GLenum,GLuint,GLboolean*));
L_PROC(GLboolean,IsEnabledi,(GLenum,GLuint));L_PROC(void,Enablei,(GLenum,GLuint));L_PROC(void,Disablei,(GLenum,GLuint));
L_PROC(void,BlendFuncSeparatei,(GLuint,GLenum,GLenum,GLenum,GLenum));L_PROC(void,BlendEquationSeparatei,(GLuint,GLenum,GLenum));
L_PROC(void,ColorMaski,(GLuint,GLboolean,GLboolean,GLboolean,GLboolean));
L_PROC(void,ActiveTexture,(GLenum));L_PROC(void,BindSampler,(GLuint,GLuint));L_PROC(void,BindBuffer,(GLenum,GLuint));
enum {L_DRAW=0x8ca9,L_READ=0x8ca8,L_DRAW_BINDING=0x8ca6,L_READ_BINDING=0x8caa,L_COLOR=0x8ce0,L_MASK=0x8ce7,L_MS=0x9100};
static struct {
    HGLRC context;bool loaded,observed,phase,valid,ready,broken,direct_mode,ui_observed;
    bool sample_locations_checked,sample_locations_supported,sample_locations_rejected,roof_aligned;
    bool map_ready;GLint map_binding;unsigned map_rejected;GLuint map_rejected_program;
    GLint observed_fb,ui_fb,observed_view[4],view[4],samples,depth,stencil,format,draw_buffer;
    GLuint mirror,resolve,color,ds,mask,mask_ms;int width,height,allocated_width,allocated_height,allocated_samples,allocated_format,allocated_depth,allocated_stencil;
    GLfloat allocated_positions[32][2],positions[32][2];
    unsigned phases,copies,draws,skipped,unexpected,entry_errors,scene_errors,copy_errors,allocation_errors;
    GLenum entry_error,scene_error,copy_error,allocation_error;int failure,perf_scene;
} live;
/* Locations are cached only for the current frame. Shader-source changes
   invalidate them too; no persistent assumptions about reused GL names. */
enum {U_COVERAGE,U_ENABLED,U_TRAJECTORY,U_MASK,U_WALL_READY,U_WALL_MASK,U_ROOF,U_BATCH_SUSPICION,U_GRENADE_RING,U_MAP_CAPTURE,U_MAP_SPACE,U_MAP_INVERSE,U_MAP_VIEWPORT,U_VIEW,U_PROJECTION,U_AREA_DEPTH_ENABLED,U_AREA_DEPTH,U_AREA_DEPTH_CLIP,U_DEPTH_CONVERSION,U_ROOF_SURFACE,U_AREA_ROOF_ENABLED,U_AREA_ROOF,U_COUNT};
static struct {GLuint program;GLint location[U_COUNT];unsigned known;} location_cache[128];
static unsigned location_queries,location_hits;
/* World draws share the native camera within a render pass. Never reuse
   the transform across a frame or the scene-to-UI boundary. */
static struct {GLuint program;GLint target;} map_transforms[128];
static void live_map_transforms_reset(void){memset(map_transforms,0,sizeof map_transforms);}
static void live_locations_reset(void){memset(location_cache,0,sizeof location_cache);live_map_transforms_reset();}
static GLint live_location(GLuint program,unsigned which){
    static const char *names[]={"rakeCoverageProbe","rakeLiveEnabled","rakeLiveTrajectory","rakeLiveMask","rakeWallReady","rakeWallMask","rakeRoofOnly","rakeBatchSuspicion","rakeGrenadeRing","rakeMapCapture","rakeMapSpace","rakeWorldFromClip","rakeMapInvViewport","inViewMatrix","inProjMatrix","rakeAreaDepthEnabled","rakeAreaDepth","rakeAreaDepthClip","zLinearConversion","rakeRoofSurface","rakeAreaRoofEnabled","rakeAreaRoof"};
    unsigned start=(program*2654435761u)%128;
    for(unsigned i=0;i<128;i++){unsigned at=(start+i)%128;if(location_cache[at].program&&location_cache[at].program!=program)continue;
        location_cache[at].program=program;if(!(location_cache[at].known&(1u<<which))){location_cache[at].location[which]=lGetUniformLocation(program,names[which]);location_cache[at].known|=1u<<which;location_queries++;}else location_hits++;
        return location_cache[at].location[which];}
    location_queries++;return lGetUniformLocation(program,names[which]);
}
typedef struct {bool changed;GLint uniform,src,dst,srca,dsta,eq,eqa;GLboolean blend,mask[4];} LiveDraw;
static GLuint live_wall_texture;
static GLuint live_primary_mask;
static bool live_wall_ready;
typedef struct {bool changed,wall,map,map_block_changed,area_depth,area_roof;GLint active,binding,sampler,uniform,wall_binding,wall_sampler,wall_uniform,map_uniform,map_old_binding,depth_flag,depth_binding,depth_sampler,roof_flag,roof_binding,roof_sampler;GLuint map_program,map_block;} LiveConsumer;
static bool live_load(void){
    HGLRC ctx=wglGetCurrentContext();if(!ctx)return false;if(live.loaded&&live.context==ctx)return true;
    memset(&live,0,sizeof live);live.context=ctx;
    live_wall_texture=0;live_wall_ready=false;
    live_primary_mask=0;
    live_locations_reset();
#define L_LOAD(name) do{l##name=(void*)wglGetProcAddress("gl" #name);if((uintptr_t)l##name<=3||(intptr_t)l##name==-1)return false;}while(0)
    L_LOAD(BindFramebuffer);L_LOAD(GenFramebuffers);L_LOAD(FramebufferTexture2D);L_LOAD(FramebufferRenderbuffer);L_LOAD(CheckFramebufferStatus);L_LOAD(GenRenderbuffers);L_LOAD(BindRenderbuffer);L_LOAD(RenderbufferStorage);L_LOAD(RenderbufferStorageMultisample);L_LOAD(TexImage2DMultisample);L_LOAD(DrawBuffers);L_LOAD(ClearBufferfv);L_LOAD(BlitFramebuffer);L_LOAD(GetFramebufferAttachmentParameteriv);L_LOAD(GetStringi);L_LOAD(GetMultisamplefv);L_LOAD(GetUniformLocation);L_LOAD(Uniform1i);L_LOAD(GetUniformfv);L_LOAD(GetUniformiv);L_LOAD(UniformMatrix3x4fv);L_LOAD(GetIntegeri_v);L_LOAD(GetBooleani_v);L_LOAD(IsEnabledi);L_LOAD(Enablei);L_LOAD(Disablei);L_LOAD(BlendFuncSeparatei);L_LOAD(BlendEquationSeparatei);L_LOAD(ColorMaski);L_LOAD(ActiveTexture);L_LOAD(BindSampler);L_LOAD(BindBuffer);
#undef L_LOAD
#define L_OPTIONAL(name) do{l##name=(void*)wglGetProcAddress("gl" #name);if((uintptr_t)l##name<=3||(intptr_t)l##name==-1)l##name=NULL;}while(0)
    L_OPTIONAL(UniformMatrix4fv);L_OPTIONAL(Uniform2f);L_OPTIONAL(GetUniformBlockIndex);L_OPTIONAL(GetActiveUniformBlockiv);L_OPTIONAL(UniformBlockBinding);
#undef L_OPTIONAL
    /* Optional on the shipping roof-only route. The historical scene-copy
       route still requires exact programmable sample alignment for MSAA. */
    lGetFramebufferParameteriv=(void*)wglGetProcAddress("glGetFramebufferParameteriv");
    if((uintptr_t)lGetFramebufferParameteriv<=3||(intptr_t)lGetFramebufferParameteriv==-1)lGetFramebufferParameteriv=NULL;
    lFramebufferParameteri=(void*)wglGetProcAddress("glFramebufferParameteri");
    if((uintptr_t)lFramebufferParameteri<=3||(intptr_t)lFramebufferParameteri==-1)lFramebufferParameteri=NULL;
    lFramebufferSampleLocationsfvARB=NULL;
    GLint targets,units;glGetIntegerv(0x8824,&targets);glGetIntegerv(0x8872,&units);live.loaded=targets>=8&&units>=24;return live.loaded;
}
static bool live_map_api_ready(void){
    return lUniformMatrix4fv&&lUniform2f&&lGetUniformBlockIndex&&lGetActiveUniformBlockiv&&lUniformBlockBinding;
}
static bool live_map_binding(GLuint program,GLuint *block,GLint *binding){
    if(!live_map_api_ready())return false;
    *block=lGetUniformBlockIndex(program,"uniforms");
    if(*block==0xffffffffu)return false;
    lGetActiveUniformBlockiv(program,*block,0x8a3f,binding); /* GL_UNIFORM_BLOCK_BINDING */
    return *binding>=0;
}
static bool live_map_transform(GLuint program,GLint target){
    unsigned start=(program*2654435761u)%128,slot=128;
    for(unsigned i=0;i<128;i++){
        unsigned at=(start+i)%128;
        if(map_transforms[at].program==program&&map_transforms[at].target==target)return true;
        if(!map_transforms[at].program||map_transforms[at].program==program){slot=at;break;}
    }
    GLint view=live_location(program,U_VIEW),proj=live_location(program,U_PROJECTION);
    GLint inverse=live_location(program,U_MAP_INVERSE),viewport=live_location(program,U_MAP_VIEWPORT);
    if(view<0||proj<0||inverse<0||viewport<0||live.width<=0||live.height<=0)return false;
    GLfloat v[16],p[16],out[16];lGetUniformfv(program,view,v);lGetUniformfv(program,proj,p);
    if(!map_clip_inverse(v,p,out))return false;
    lUniformMatrix4fv(inverse,1,GL_FALSE,out);lUniform2f(viewport,1.f/live.width,1.f/live.height);
    if(slot<128){map_transforms[slot].program=program;map_transforms[slot].target=target;}
    return true;
}
static bool live_map_consumer(LiveConsumer *s,GLuint program,GLint target){
    GLint uniform=live_location(program,U_MAP_SPACE),binding=-1,buffer=0;
    GLuint block;
    if(uniform<0||live.map_binding<0||!live_map_binding(program,&block,&binding))return false;
    lGetIntegeri_v(0x8a28,(GLuint)live.map_binding,&buffer); /* GL_UNIFORM_BUFFER_BINDING */
    if(!buffer||!live_map_transform(program,target))return false;
    s->map=true;s->map_uniform=uniform;s->map_program=program;s->map_block=block;s->map_old_binding=binding;
    if(binding!=live.map_binding){lUniformBlockBinding(program,block,(GLuint)live.map_binding);s->map_block_changed=true;}
    lUniform1i(uniform,1);return true;
}
static GLenum live_errors(unsigned *count){GLenum first=0;for(int i=0;i<16;i++){GLenum e=glGetError();if(!e)break;if(!first)first=e;(*count)++;}return first;}
/* Check the advertised extension as well as the dispatch entry points.
   Some drivers expose an address even when the extension is unsupported. */
static bool live_sample_locations_available(void){
    if(!live.sample_locations_checked){
        live.sample_locations_checked=true;
        lFramebufferSampleLocationsfvARB=(void*)wglGetProcAddress("glFramebufferSampleLocationsfvARB");
        if((uintptr_t)lFramebufferSampleLocationsfvARB<=3||(intptr_t)lFramebufferSampleLocationsfvARB==-1)lFramebufferSampleLocationsfvARB=NULL;
        if(lFramebufferSampleLocationsfvARB&&lGetFramebufferParameteriv&&lFramebufferParameteri){
            GLint count=0;glGetIntegerv(0x821d,&count);
            for(GLint i=0;i<count;i++){const GLubyte *name=lGetStringi(GL_EXTENSIONS,(GLuint)i);if(name&&!strcmp((const char*)name,"GL_ARB_sample_locations")){live.sample_locations_supported=true;break;}}
        }
        if(!live.sample_locations_supported)lFramebufferSampleLocationsfvARB=NULL;
    }
    return live.sample_locations_supported;
}
static void live_observe(void){if(live_load()){glGetIntegerv(L_DRAW_BINDING,&live.observed_fb);glGetIntegerv(GL_VIEWPORT,live.observed_view);live.observed=true;}}
/* Direct mode observes the actual native roof target, not the previous UI pass.
   FXAA and other offscreen rendering can use different scene and UI FBOs. */
static void live_observe_ui(void){if(live_load()){glGetIntegerv(L_DRAW_BINDING,&live.ui_fb);live.ui_observed=true;live_map_transforms_reset();}}
/* Raw same-format copies: no scissor or sRGB conversion; restore both states,
   both framebuffer bindings and the source framebuffer's read-buffer selector. */
static bool live_copy(GLuint source,GLenum read_buffer,GLuint destination,GLbitfield bits){
    int timer=perf_begin(bits==GL_COLOR_BUFFER_BIT&&read_buffer==L_MASK?P_RESOLVE:P_TRANSFER);LONGLONG cpu=perf_cpu_begin();
    GLint read,draw,old_buffer;glGetIntegerv(L_READ_BINDING,&read);glGetIntegerv(L_DRAW_BINDING,&draw);
    lBindFramebuffer(L_READ,source);glGetIntegerv(GL_READ_BUFFER,&old_buffer);glReadBuffer(read_buffer);lBindFramebuffer(L_DRAW,destination);
    GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST),srgb=glIsEnabled(0x8db9);glDisable(GL_SCISSOR_TEST);glDisable(0x8db9);
    lBlitFramebuffer(0,0,live.width,live.height,0,0,live.width,live.height,bits,GL_NEAREST);
    GLenum e=live_errors(&live.copy_errors);if(e)live.copy_error=e;
    if(scissor)glEnable(GL_SCISSOR_TEST);if(srgb)glEnable(0x8db9);glReadBuffer((GLenum)old_buffer);lBindFramebuffer(L_READ,(GLuint)read);lBindFramebuffer(L_DRAW,(GLuint)draw);
    live.copies++;perf_cpu_add(cpu,P_TRANSFER);perf_end(timer);return e==0;
}
static GLbitfield live_bits(void){return GL_COLOR_BUFFER_BIT|(live.depth?GL_DEPTH_BUFFER_BIT:0)|(live.stencil?GL_STENCIL_BUFFER_BIT:0);}
static void live_clear_mask(void){
    GLboolean old[4],scissor=glIsEnabled(GL_SCISSOR_TEST);lGetBooleani_v(GL_COLOR_WRITEMASK,7,old);lColorMaski(7,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDisable(GL_SCISSOR_TEST);
    GLenum buffers[8]={L_COLOR,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,L_MASK};lDrawBuffers(8,buffers);const GLfloat zero[4]={0};lClearBufferfv(0x1800,7,zero);glDrawBuffer(L_COLOR);
    if(scissor)glEnable(GL_SCISSOR_TEST);lColorMaski(7,old[0],old[1],old[2],old[3]);
}
static bool live_allocate(const GLfloat positions[32][2]){
    GLint rb,binding,ms_binding,unpack,draw;glGetIntegerv(0x8ca7,&rb);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(0x9104,&ms_binding);glGetIntegerv(0x88ef,&unpack);glGetIntegerv(L_DRAW_BINDING,&draw);lBindBuffer(0x88ec,0);
    if(!live.mirror)lGenFramebuffers(1,&live.mirror);if(!live.resolve)lGenFramebuffers(1,&live.resolve);
    if(!live.color)lGenRenderbuffers(1,&live.color);if(!live.ds)lGenRenderbuffers(1,&live.ds);
    if(!live.mask)glGenTextures(1,&live.mask);if(!live.mask_ms)glGenTextures(1,&live.mask_ms);
    glBindTexture(GL_TEXTURE_2D,live.mask);glTexImage2D(GL_TEXTURE_2D,0,0x8229,live.width,live.height,0,GL_RED,GL_UNSIGNED_BYTE,NULL);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
    lBindFramebuffer(L_DRAW,live.resolve);lFramebufferTexture2D(L_DRAW,L_COLOR,GL_TEXTURE_2D,live.mask,0);glDrawBuffer(L_COLOR);bool ok=lCheckFramebufferStatus(L_DRAW)==0x8cd5;
    lBindFramebuffer(L_DRAW,live.mirror);lBindRenderbuffer(0x8d41,live.color);
    if(live.samples)lRenderbufferStorageMultisample(0x8d41,live.samples,(GLenum)live.format,live.width,live.height);else lRenderbufferStorage(0x8d41,(GLenum)live.format,live.width,live.height);
    lFramebufferRenderbuffer(L_DRAW,L_COLOR,0x8d41,live.color);lFramebufferRenderbuffer(L_DRAW,0x821a,0x8d41,0);
    if(live.depth||live.stencil){
        GLenum format=live.depth?(live.stencil?0x88f0:0x81a6):0x8d48;GLenum attachment=live.depth?(live.stencil?0x821a:0x8d00):0x8d20;
        lBindRenderbuffer(0x8d41,live.ds);if(live.samples)lRenderbufferStorageMultisample(0x8d41,live.samples,format,live.width,live.height);else lRenderbufferStorage(0x8d41,format,live.width,live.height);lFramebufferRenderbuffer(L_DRAW,attachment,0x8d41,live.ds);
    }
    if(live.samples){
        glBindTexture(L_MS,live.mask_ms);lTexImage2DMultisample(L_MS,live.samples,0x8229,live.width,live.height,GL_TRUE);lFramebufferTexture2D(L_DRAW,L_MASK,L_MS,live.mask_ms,0);
        lFramebufferSampleLocationsfvARB(L_DRAW,0,live.samples,&positions[0][0]);lFramebufferParameteri(L_DRAW,0x9343,GL_FALSE);lFramebufferParameteri(L_DRAW,0x9342,GL_TRUE);
    }else {lFramebufferTexture2D(L_DRAW,L_MASK,GL_TEXTURE_2D,live.mask,0);if(lFramebufferSampleLocationsfvARB)lFramebufferParameteri(L_DRAW,0x9342,GL_FALSE);}
    glDrawBuffer(L_COLOR);ok=(lCheckFramebufferStatus(L_DRAW)==0x8cd5)&&ok;
    GLenum e=live_errors(&live.allocation_errors);if(e)live.allocation_error=e;
    glBindTexture(GL_TEXTURE_2D,(GLuint)binding);glBindTexture(L_MS,(GLuint)ms_binding);lBindBuffer(0x88ec,(GLuint)unpack);lBindRenderbuffer(0x8d41,(GLuint)rb);lBindFramebuffer(L_DRAW,(GLuint)draw);
    if(!ok||e)return false;
    live.allocated_width=live.width;live.allocated_height=live.height;live.allocated_samples=live.samples;live.allocated_format=live.format;live.allocated_depth=live.depth;live.allocated_stencil=live.stencil;memcpy(live.allocated_positions,positions,sizeof live.allocated_positions);return true;
}
static bool live_phase_begin(bool reset){
    if(!live_load()||live.broken||live.phase||!live.observed)return false;
    if(reset){live.valid=live.ready=false;live.phases=live.copies=live.draws=live.skipped=live.unexpected=0;live.failure=0;}
    GLenum entry=live_errors(&live.entry_errors);if(entry)live.entry_error=entry;
    GLint fb,view[4];glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,view);
    if(fb!=0||fb!=live.observed_fb||memcmp(view,live.observed_view,sizeof view)||view[0]||view[1]||view[2]<=0||view[3]<=0||view[2]>16384||view[3]>16384){live.failure=1;return false;}
    memcpy(live.view,view,sizeof view);glGetIntegerv(0x80a9,&live.samples);glGetIntegerv(GL_DEPTH_BITS,&live.depth);glGetIntegerv(GL_STENCIL_BITS,&live.stencil);glGetIntegerv(GL_DRAW_BUFFER,&live.draw_buffer);
    if((live.depth!=0&&live.depth!=24)||(live.stencil!=0&&live.stencil!=8)||live.samples>32){live.failure=2;return false;}
    GLint red,green,blue,alpha,encoding,srgb_capable;glGetIntegerv(GL_RED_BITS,&red);glGetIntegerv(GL_GREEN_BITS,&green);glGetIntegerv(GL_BLUE_BITS,&blue);glGetIntegerv(GL_ALPHA_BITS,&alpha);glGetIntegerv(0x8dba,&srgb_capable);
    GLenum attachment=(live.draw_buffer==GL_BACK||live.draw_buffer==GL_BACK_LEFT)?GL_BACK_LEFT:GL_FRONT_LEFT;
    lGetFramebufferAttachmentParameteriv(L_DRAW,attachment,0x8210,&encoding);
    /* This driver's default attachment query can return GL_LINEAR while the
       WGL backbuffer is sRGB-capable and actually converts writes. Preserve
       the default-buffer capability, including when conversion is disabled. */
    if(red==8&&green==8&&blue==8&&(alpha==0||alpha==8))live.format=(srgb_capable||encoding==0x8c40)?(alpha?0x8c43:0x8c41):(alpha?GL_RGBA8:0x8051);
    else if(red==10&&green==10&&blue==10&&alpha==2)live.format=0x8059;
    else {live.failure=3;return false;}
    GLfloat positions[32][2]={{0}};
    if(live.samples){
        if(!live_sample_locations_available()){live.failure=4;return false;}
        GLint programmed,grid;lGetFramebufferParameteriv(L_DRAW,0x9342,&programmed);lGetFramebufferParameteriv(L_DRAW,0x9343,&grid);if(programmed&&grid){live.failure=4;return false;}
        for(GLint i=0;i<live.samples;i++)lGetMultisamplefv(programmed?0x9341:0x8e50,(GLuint)i,positions[i]);
    }
    bool resize=live.allocated_width!=view[2]||live.allocated_height!=view[3]||live.allocated_samples!=live.samples||live.allocated_format!=live.format||live.allocated_depth!=live.depth||live.allocated_stencil!=live.stencil||memcmp(live.allocated_positions,positions,sizeof positions);
    memcpy(live.positions,positions,sizeof live.positions);
    live.width=view[2];live.height=view[3];if(resize&&!live_allocate(positions)){live.failure=5;return false;}
    if(!live_copy(0,(GLenum)live.draw_buffer,live.mirror,live_bits())){live.failure=6;live.broken=true;return false;}
    lBindFramebuffer(L_DRAW,live.mirror);
    if(reset)live_clear_mask();
    live.phase=live.valid=true;live.phases++;live.perf_scene=perf_begin(P_SCENE);return true;
}
static void live_phase_end(void){
    if(!live.phase)return;
    perf_end(live.perf_scene);live.perf_scene=-1;
    GLint current;glGetIntegerv(L_DRAW_BINDING,&current);if((GLuint)current!=live.mirror){live.unexpected++;live.valid=false;live.broken=true;}
    GLenum e=live_errors(&live.scene_errors);if(e)live.scene_error=e;
    if(!live_copy(live.mirror,L_COLOR,0,live_bits())){live.valid=false;live.broken=true;live.failure=7;}
    lBindFramebuffer(L_DRAW,0);live.phase=false;
}
static bool live_finish(void){
    live.ready=false;if(!live.valid||live.phase||live.broken)return false;if(!live.draws){live.failure=9;return false;}
    if(live.samples&&!live_copy(live.mirror,L_MASK,live.resolve,GL_COLOR_BUFFER_BIT)){live.valid=false;live.failure=8;return false;}
    live.ready=true;return true;
}
static void live_draw_before(LiveDraw *s){
    memset(s,0,sizeof *s);if(!live.phase)return;GLint fb,program;glGetIntegerv(L_DRAW_BINDING,&fb);if((GLuint)fb!=live.mirror){live.unexpected++;live.valid=false;return;}
    glGetIntegerv(0x8b8d,&program);if(!program)return;s->uniform=live_location((GLuint)program,U_COVERAGE);if(s->uniform<0)return;
    GLboolean colors[4];lGetBooleani_v(GL_COLOR_WRITEMASK,0,colors);if(!colors[0]&&!colors[1]&&!colors[2])return;
    GLboolean blend=lIsEnabledi(GL_BLEND,0);if(blend){GLint src,dst,eq;lGetIntegeri_v(0x80c9,0,&src);lGetIntegeri_v(0x80c8,0,&dst);lGetIntegeri_v(0x8009,0,&eq);if(eq!=0x8006||dst!=GL_ONE_MINUS_SRC_ALPHA||(src!=GL_SRC_ALPHA&&src!=GL_ONE)){live.skipped++;return;}}
    lGetBooleani_v(GL_COLOR_WRITEMASK,7,s->mask);s->blend=lIsEnabledi(GL_BLEND,7);lGetIntegeri_v(0x80c9,7,&s->src);lGetIntegeri_v(0x80c8,7,&s->dst);lGetIntegeri_v(0x80cb,7,&s->srca);lGetIntegeri_v(0x80ca,7,&s->dsta);lGetIntegeri_v(0x8009,7,&s->eq);lGetIntegeri_v(0x883d,7,&s->eqa);
    GLenum buffers[8]={L_COLOR,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,L_MASK};lDrawBuffers(8,buffers);lColorMaski(7,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);lBlendFuncSeparatei(7,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);lBlendEquationSeparatei(7,0x8006,0x8006);if(blend)lEnablei(GL_BLEND,7);else lDisablei(GL_BLEND,7);
    lUniform1i(s->uniform,1);s->changed=true;live.draws++;
}
static void live_draw_after(LiveDraw *s){
    if(!s->changed)return;lUniform1i(s->uniform,0);glDrawBuffer(L_COLOR);lColorMaski(7,s->mask[0],s->mask[1],s->mask[2],s->mask[3]);lBlendFuncSeparatei(7,(GLenum)s->src,(GLenum)s->dst,(GLenum)s->srca,(GLenum)s->dsta);lBlendEquationSeparatei(7,(GLenum)s->eq,(GLenum)s->eqa);if(s->blend)lEnablei(GL_BLEND,7);else lDisablei(GL_BLEND,7);s->changed=false;
}
static void live_sample_before(LiveConsumer *s,bool enabled,const char *flag){
    memset(s,0,sizeof *s);if(!live_load())return;GLint program;glGetIntegerv(0x8b8d,&program);if(!program)return;GLint uniform=live_location((GLuint)program,!strcmp(flag,"rakeLiveTrajectory")?U_TRAJECTORY:(!strcmp(flag,"rakeBatchSuspicion")?U_BATCH_SUSPICION:(!strcmp(flag,"rakeGrenadeRing")?U_GRENADE_RING:U_ENABLED)));if(uniform<0)return;
    GLint view[4],fb;glGetIntegerv(GL_VIEWPORT,view);glGetIntegerv(L_DRAW_BINDING,&fb);/* Blend consumers belong to the scene pass; UI consumers belong to the
       explicitly observed native UI pass (or the scene before UI begins). */
    GLint target=live.direct_mode?((!strcmp(flag,"rakeBatchSuspicion")||!live.ui_observed)?live.observed_fb:live.ui_fb):0;
    bool ready=enabled&&live.ready&&(!live.direct_mode||live.observed)&&fb==target&&!memcmp(view,live.view,sizeof view);
    if(ready&&live.map_ready&&!live_map_consumer(s,(GLuint)program,target)){
        /* A map texture cannot be sampled as a screen texture. Keep the
           original overlay if a consumer lacks its native camera/block. */
        ready=false;live.map_rejected++;live.map_rejected_program=(GLuint)program;
    }
    lUniform1i(uniform,ready?1:0);if(!ready)return;
    s->uniform=uniform;lUniform1i(live_location((GLuint)program,U_MASK),23);glGetIntegerv(0x84e0,&s->active);lActiveTexture(0x84c0+23);glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->binding);lGetIntegeri_v(0x8919,23,&s->sampler);lBindSampler(23,0);glBindTexture(GL_TEXTURE_2D,live_primary_mask?live_primary_mask:live.mask);lActiveTexture((GLenum)s->active);s->changed=true;
    s->wall_uniform=live_location((GLuint)program,U_WALL_READY);
    if(s->wall_uniform>=0){lUniform1i(s->wall_uniform,live_wall_ready?1:0);if(live_wall_ready){lUniform1i(live_location((GLuint)program,U_WALL_MASK),22);lActiveTexture(0x84c0+22);glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->wall_binding);lGetIntegeri_v(0x8919,22,&s->wall_sampler);lBindSampler(22,0);glBindTexture(GL_TEXTURE_2D,live_wall_texture);lActiveTexture((GLenum)s->active);s->wall=true;}}
}
static void live_consumer_before(LiveConsumer *s,bool enabled){live_sample_before(s,enabled,"rakeLiveEnabled");}
static void live_consumer_after(LiveConsumer *s){if(!s->changed)return;lUniform1i(s->uniform,0);if(s->map){lUniform1i(s->map_uniform,0);if(s->map_block_changed)lUniformBlockBinding(s->map_program,s->map_block,(GLuint)s->map_old_binding);}if(s->wall_uniform>=0)lUniform1i(s->wall_uniform,0);if(s->wall){lActiveTexture(0x84c0+22);glBindTexture(GL_TEXTURE_2D,(GLuint)s->wall_binding);lBindSampler(22,(GLuint)s->wall_sampler);}lActiveTexture(0x84c0+23);glBindTexture(GL_TEXTURE_2D,(GLuint)s->binding);lBindSampler(23,(GLuint)s->sampler);lActiveTexture((GLenum)s->active);s->changed=false;}
