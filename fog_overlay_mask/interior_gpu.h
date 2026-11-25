#pragma once
#include <GL/gl.h>
#define GPU_PROC(ret,name,args) static ret (APIENTRY *r##name) args
GPU_PROC(void,ActiveTexture,(GLenum));GPU_PROC(GLint,GetUniformLocation,(GLuint,const char*));GPU_PROC(void,Uniform1i,(GLint,GLint));
GPU_PROC(void,BindFramebuffer,(GLenum,GLuint));GPU_PROC(void,GenFramebuffers,(GLsizei,GLuint*));
GPU_PROC(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint));GPU_PROC(GLenum,CheckFramebufferStatus,(GLenum));
GPU_PROC(void,BlitFramebuffer,(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum));
GPU_PROC(void,BindBuffer,(GLenum,GLuint));GPU_PROC(void,BindSampler,(GLuint,GLuint));GPU_PROC(void,GetIntegeri_v,(GLenum,GLuint,GLint*));
enum {R_ACTIVE_TEXTURE=0x84e0,R_TEXTURE0=0x84c0,R_PROGRAM=0x8b8d};
static struct {HGLRC context;GLuint texture,framebuffer;GLint scene_framebuffer,scene_view[4];int width,height,depth_bits,stencil_bits,samples,failure;unsigned char *transfer;size_t capacity;bool loaded,observed,ready;} gpu;
static bool gpu_load(void){
    HGLRC current=wglGetCurrentContext();if(!current)return false;
    if(gpu.context==current&&gpu.loaded)return true;
    free(gpu.transfer);memset(&gpu,0,sizeof gpu);gpu.context=current;
#define LOAD(name) do{r##name=(void*)wglGetProcAddress("gl" #name);if((uintptr_t)r##name<=3||(intptr_t)r##name==-1)return false;}while(0)
    LOAD(ActiveTexture);LOAD(GetUniformLocation);LOAD(Uniform1i);LOAD(BindFramebuffer);LOAD(GenFramebuffers);
    LOAD(FramebufferTexture2D);LOAD(CheckFramebufferStatus);LOAD(BlitFramebuffer);LOAD(BindBuffer);LOAD(BindSampler);LOAD(GetIntegeri_v);
#undef LOAD
    GLint units;glGetIntegerv(0x8872,&units);gpu.loaded=units>=24;return gpu.loaded;
}
static void gpu_observe_scene(void){if(gpu_load()){glGetIntegerv(0x8ca6,&gpu.scene_framebuffer);glGetIntegerv(GL_VIEWPORT,gpu.scene_view);gpu.observed=true;}}
static bool gpu_capture_stencil(void){
    if(!gpu_load()||!gpu.observed){gpu.failure=1;return false;}
    GLint draw,read,view[4],depth,stencil,samples;glGetIntegerv(0x8ca6,&draw);glGetIntegerv(GL_VIEWPORT,view);
    if(draw!=gpu.scene_framebuffer||memcmp(view,gpu.scene_view,sizeof view)){gpu.failure=2;return false;}

    glGetIntegerv(0x8caa,&read);rBindFramebuffer(0x8ca8,(GLuint)draw);
    glGetIntegerv(GL_DEPTH_BITS,&depth);glGetIntegerv(GL_STENCIL_BITS,&stencil);glGetIntegerv(0x80a9,&samples);
    gpu.depth_bits=depth;gpu.stencil_bits=stencil;gpu.samples=samples;
    if(stencil<8){rBindFramebuffer(0x8ca8,(GLuint)read);gpu.failure=3;return false;}
    int w=view[0]+view[2],h=view[1]+view[3];
    if(w<=0||h<=0||w>16384||h>16384){rBindFramebuffer(0x8ca8,(GLuint)read);gpu.failure=4;return false;}
    size_t count=(size_t)w*h;
    if(count>gpu.capacity){unsigned char *memory=realloc(gpu.transfer,count);if(!memory){rBindFramebuffer(0x8ca8,(GLuint)read);gpu.failure=6;return false;}gpu.transfer=memory;gpu.capacity=count;}
    GLint active,binding,pack_buffer,unpack_buffer,old[8];
    const GLenum settings[]={GL_PACK_ALIGNMENT,GL_PACK_ROW_LENGTH,GL_PACK_SKIP_ROWS,GL_PACK_SKIP_PIXELS,GL_UNPACK_ALIGNMENT,GL_UNPACK_ROW_LENGTH,GL_UNPACK_SKIP_ROWS,GL_UNPACK_SKIP_PIXELS};
    for(int i=0;i<8;i++){glGetIntegerv(settings[i],&old[i]);glPixelStorei(settings[i],(i==0||i==4)?1:0);}
    glGetIntegerv(0x88ed,&pack_buffer);glGetIntegerv(0x88ef,&unpack_buffer);rBindBuffer(0x88eb,0);rBindBuffer(0x88ec,0);
    /* Same read path as the verified roof diagnostic. A failed read leaves
       conservative indoor bits rather than exposing a concealed room. */
    memset(gpu.transfer,0xc0,count);glReadPixels(0,0,w,h,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,gpu.transfer);
    glGetIntegerv(R_ACTIVE_TEXTURE,&active);rActiveTexture(R_TEXTURE0+23);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
    if(!gpu.texture)glGenTextures(1,&gpu.texture);glBindTexture(GL_TEXTURE_2D,gpu.texture);
    if(w!=gpu.width||h!=gpu.height){
        glTexImage2D(GL_TEXTURE_2D,0,0x8232,w,h,0,0x8d94,GL_UNSIGNED_BYTE,gpu.transfer);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
        gpu.width=w;gpu.height=h;
    }else glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,0x8d94,GL_UNSIGNED_BYTE,gpu.transfer);
    glBindTexture(GL_TEXTURE_2D,(GLuint)binding);rActiveTexture((GLenum)active);
    rBindBuffer(0x88eb,(GLuint)pack_buffer);rBindBuffer(0x88ec,(GLuint)unpack_buffer);
    for(int i=0;i<8;i++)glPixelStorei(settings[i],old[i]);
    rBindFramebuffer(0x8ca8,(GLuint)read);
    gpu.ready=true;gpu.failure=0;return true;
}
typedef struct {bool texture_changed;GLint active,binding,sampler;} GPUDrawState;
static void gpu_draw_before(GPUDrawState *s,bool overlay,bool enabled){
    memset(s,0,sizeof *s);if(!gpu.loaded||!overlay)return;
    GLint program;glGetIntegerv(R_PROGRAM,&program);if(!program)return;
    GLint module=rGetUniformLocation((GLuint)program,"rakeModuleEnabled");if(module>=0)rUniform1i(module,enabled?1:0);
    if(!enabled)return;
    GLint ready=rGetUniformLocation((GLuint)program,"rakeMaskReady");if(ready<0)return;
    GLint view[4];glGetIntegerv(GL_VIEWPORT,view);bool usable=gpu.ready&&gpu.context==wglGetCurrentContext()&&memcmp(view,gpu.scene_view,sizeof view)==0;
    rUniform1i(ready,usable?1:0);if(!usable)return;rUniform1i(rGetUniformLocation((GLuint)program,"rakeRoofMask"),23);
    glGetIntegerv(R_ACTIVE_TEXTURE,&s->active);rActiveTexture(R_TEXTURE0+23);glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->binding);
    rGetIntegeri_v(0x8919,23,&s->sampler);rBindSampler(23,0);glBindTexture(GL_TEXTURE_2D,gpu.texture);rActiveTexture((GLenum)s->active);s->texture_changed=true;
}
static void gpu_draw_after(GPUDrawState *s){if(s->texture_changed){rActiveTexture(R_TEXTURE0+23);glBindTexture(GL_TEXTURE_2D,(GLuint)s->binding);rActiveTexture((GLenum)s->active);rBindSampler(23,(GLuint)s->sampler);}}
