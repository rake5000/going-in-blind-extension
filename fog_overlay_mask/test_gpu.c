#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include "interior_gpu.h"
#include "shader_patch.h"
GPU_PROC(GLuint,CreateShader,(GLenum));
GPU_PROC(void,ShaderSource,(GLuint,GLsizei,const char*const*,const GLint*));
GPU_PROC(void,CompileShader,(GLuint));
GPU_PROC(void,GetShaderiv,(GLuint,GLenum,GLint*));
GPU_PROC(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,char*));
GPU_PROC(GLuint,CreateProgram,(void));
GPU_PROC(void,AttachShader,(GLuint,GLuint));
GPU_PROC(void,BindFragDataLocation,(GLuint,GLuint,const char*));
GPU_PROC(void,LinkProgram,(GLuint));
GPU_PROC(void,GetProgramiv,(GLuint,GLenum,GLint*));
GPU_PROC(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,char*));
GPU_PROC(void,UseProgram,(GLuint));
GPU_PROC(void,GenFramebuffers,(GLsizei,GLuint*));
GPU_PROC(void,BindFramebuffer,(GLenum,GLuint));
GPU_PROC(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint));
GPU_PROC(void,DrawBuffers,(GLsizei,const GLenum*));
GPU_PROC(GLenum,CheckFramebufferStatus,(GLenum));
GPU_PROC(void,GenSamplers,(GLsizei,GLuint*));
GPU_PROC(void,SamplerParameteri,(GLuint,GLenum,GLint));
GPU_PROC(void,GenRenderbuffers,(GLsizei,GLuint*));GPU_PROC(void,BindRenderbuffer,(GLenum,GLuint));
GPU_PROC(void,RenderbufferStorage,(GLenum,GLenum,GLsizei,GLsizei));GPU_PROC(void,FramebufferRenderbuffer,(GLenum,GLenum,GLenum,GLuint));
static GLuint compile(GLenum type,const char *source) {
    GLuint shader=rCreateShader(type);rShaderSource(shader,1,&source,NULL);rCompileShader(shader);
    GLint ok;rGetShaderiv(shader,0x8b81,&ok);
    if(!ok){char log[8192];rGetShaderInfoLog(shader,sizeof log,NULL,log);fprintf(stderr,"%s\n",log);}
    assert(ok);return shader;
}
static GLuint file_shader(const char *path,GLenum type){
    char text[65536];FILE *f=fopen(path,"rb");assert(f);size_t n=fread(text,1,sizeof text-1,f);text[n]=0;fclose(f);
    GLuint shader=compile(type,text);printf("PASS driver compile: %s\n",path);return shader;
}
static GLuint link(GLuint vertex,GLuint fragment){
    GLuint p=rCreateProgram();rAttachShader(p,vertex);rAttachShader(p,fragment);
    rBindFragDataLocation(p,0,"outFragColor0");rBindFragDataLocation(p,1,"outFragColor1");rLinkProgram(p);
    GLint ok;rGetProgramiv(p,0x8b82,&ok);if(!ok){char log[8192];rGetProgramInfoLog(p,sizeof log,NULL,log);puts(log);}assert(ok);return p;
}
static void quad(float z){glBegin(GL_QUADS);glVertex3f(-1,-1,z);glVertex3f(1,-1,z);glVertex3f(1,1,z);glVertex3f(-1,1,z);glEnd();}
int main(void){
    setvbuf(stdout,NULL,_IONBF,0);
    WNDCLASSA wc={0};wc.style=CS_OWNDC;wc.lpfnWndProc=DefWindowProcA;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="Rake5000OfflineShaderTest";
    assert(RegisterClassA(&wc));
    HWND window=CreateWindowExA(0,wc.lpszClassName,"Offline shader validation",WS_POPUP,0,0,16,16,NULL,NULL,wc.hInstance,NULL);assert(window);
    /* This test's own window remains hidden. No game process is started. */
    HDC dc=GetDC(window);PIXELFORMATDESCRIPTOR pf={0};pf.nSize=sizeof pf;pf.nVersion=1;pf.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pf.iPixelType=PFD_TYPE_RGBA;pf.cColorBits=32;
    int format=ChoosePixelFormat(dc,&pf);assert(format&&SetPixelFormat(dc,format,&pf));HGLRC context=wglCreateContext(dc);assert(context&&wglMakeCurrent(dc,context));assert(gpu_load());
    printf("Independent offline OpenGL context: %s\n",glGetString(GL_VERSION));
#define LOAD_TEST(name) r##name=(void*)wglGetProcAddress("gl" #name);assert(r##name)
    LOAD_TEST(CreateShader);LOAD_TEST(ShaderSource);LOAD_TEST(CompileShader);LOAD_TEST(GetShaderiv);LOAD_TEST(GetShaderInfoLog);
    LOAD_TEST(CreateProgram);LOAD_TEST(AttachShader);LOAD_TEST(BindFragDataLocation);LOAD_TEST(LinkProgram);LOAD_TEST(GetProgramiv);LOAD_TEST(GetProgramInfoLog);LOAD_TEST(UseProgram);LOAD_TEST(GenFramebuffers);LOAD_TEST(BindFramebuffer);LOAD_TEST(FramebufferTexture2D);LOAD_TEST(DrawBuffers);LOAD_TEST(CheckFramebufferStatus);
    LOAD_TEST(GenSamplers);LOAD_TEST(SamplerParameteri);assert(patch_kind("unified.frag")==-1);
    GLuint fv=file_shader("gl-fixtures/patched-0-fov_mask.vert",0x8b31);
    for(int i=0;i<2;i++){char path[200];snprintf(path,sizeof path,"gl-fixtures/patched-%d-fov_mask_falloff.frag",i);link(fv,file_shader(path,0x8b30));}



    LOAD_TEST(GenRenderbuffers);LOAD_TEST(BindRenderbuffer);LOAD_TEST(RenderbufferStorage);LOAD_TEST(FramebufferRenderbuffer);
    GLuint fb,color,depth;rGenFramebuffers(1,&fb);rBindFramebuffer(0x8d40,fb);
    rGenRenderbuffers(1,&color);rBindRenderbuffer(0x8d41,color);rRenderbufferStorage(0x8d41,GL_RGBA8,8,4);rFramebufferRenderbuffer(0x8d40,0x8ce0,0x8d41,color);
    rGenRenderbuffers(1,&depth);rBindRenderbuffer(0x8d41,depth);rRenderbufferStorage(0x8d41,0x88f0,8,4);rFramebufferRenderbuffer(0x8d40,0x821a,0x8d41,depth);
    glDrawBuffer(0x8ce0);glReadBuffer(0x8ce0);glViewport(0,0,8,4);assert(rCheckFramebufferStatus(0x8d40)==0x8cd5);
    glClearColor(0,0,0,1);glClearStencil(0xa0);glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);glEnable(GL_SCISSOR_TEST);glScissor(0,0,4,4);glClearStencil(0xc0);glClear(GL_STENCIL_BUFFER_BIT);
    /* Lighting/colour is deliberately unrelated to indoor/outdoor coverage. */
    glClearColor(.9f,.9f,.9f,1);glClear(GL_COLOR_BUFFER_BIT);glScissor(1,1,1,1);glStencilMask(0);
    /* Reproduce one format rejected by 0.5.0: stencil exists without depth. */
    rFramebufferRenderbuffer(0x8d40,0x8d00,0x8d41,0);assert(rCheckFramebufferStatus(0x8d40)==0x8cd5);
    gpu_observe_scene();rBindFramebuffer(0x8ca8,0);assert(gpu_capture_stencil());assert(gpu.depth_bits==0&&gpu.stencil_bits==8);assert(glGetError()==GL_NO_ERROR);
    GLint value;glGetIntegerv(0x8ca6,&value);assert((GLuint)value==fb);glGetIntegerv(0x8caa,&value);assert(value==0);assert(glIsEnabled(GL_SCISSOR_TEST));glGetIntegerv(GL_STENCIL_WRITEMASK,&value);assert(value==0);
    glDisable(GL_SCISSOR_TEST);glStencilMask(255);
    unsigned char packed[32];glBindTexture(GL_TEXTURE_2D,gpu.texture);glGetTexImage(GL_TEXTURE_2D,0,0x8d94,GL_UNSIGNED_BYTE,packed);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++)assert((packed[y*8+x]&255u)==(x<4?0xc0u:0xa0u));
    puts("PASS compatibility stencil readback/upload preserves exact roof bits; stencil writes disabled; scissor and framebuffers restored");
    GLuint v=compile(0x8b31,"#version 140\n#extension GL_ARB_compatibility : enable\nout vec4 pxMapTexCoords;void main(){gl_Position=gl_Vertex;pxMapTexCoords=vec4(.5);}");
    char fragment[65536]="#version 140\nuniform sampler2D inTex5;in vec4 pxMapTexCoords;out vec4 outFragColor0;void main(){outFragColor0=vec4(.1,.6,.9,1);}\n";
    assert(patch_source(fragment,strlen(fragment),sizeof fragment,1)>0);GLuint program=link(v,compile(0x8b30,fragment));rUseProgram(program);
    GLuint fog;rGenRenderbuffers(1,&color);glGenTextures(1,&fog);rActiveTexture(R_TEXTURE0+5);glBindTexture(GL_TEXTURE_2D,fog);unsigned char zero[4]={0};glTexImage2D(GL_TEXTURE_2D,0,0x8229,1,1,0,GL_RED,GL_UNSIGNED_BYTE,zero);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);rUniform1i(rGetUniformLocation(program,"inTex5"),5);
    GLuint host;rGenSamplers(1,&host);rSamplerParameteri(host,GL_TEXTURE_MIN_FILTER,GL_LINEAR);rSamplerParameteri(host,GL_TEXTURE_MAG_FILTER,GL_LINEAR);rBindSampler(23,host);rActiveTexture(R_TEXTURE0+3);
    GPUDrawState state;gpu_draw_before(&state,true,true);quad(0);gpu_draw_after(&state);
    GLint active,sampler;glGetIntegerv(R_ACTIVE_TEXTURE,&active);assert(active==R_TEXTURE0+3);rGetIntegeri_v(0x8919,23,&sampler);assert((GLuint)sampler==host);
    unsigned char rgba[128];rBindFramebuffer(0x8ca8,fb);glReadBuffer(0x8ce0);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++)assert(rgba[(y*8+x)*4+3]==(x<4?0:255));
    puts("PASS actual FOV patch: bright hidden interior suppressed; pitch-black exterior retained using roof bits, with sampler state restored");
    rActiveTexture(R_TEXTURE0+5);unsigned char visible[4]={255};glBindTexture(GL_TEXTURE_2D,fog);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RED,GL_UNSIGNED_BYTE,visible);gpu_draw_before(&state,true,true);quad(0);gpu_draw_after(&state);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for(int i=0;i<32;i++)assert(rgba[i*4+3]==255);
    rActiveTexture(R_TEXTURE0+5);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RED,GL_UNSIGNED_BYTE,zero);
    gpu_draw_before(&state,true,false);quad(0);gpu_draw_after(&state);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for(int i=0;i<32;i++)assert(rgba[i*4+3]==255);
    gpu_draw_before(&state,true,true);quad(0);gpu_draw_after(&state);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++)assert(rgba[(y*8+x)*4+3]==(x<4?0:255));
    puts("PASS disabling restores original FOV immediately; re-enabling restores masking without restarting");
    assert(patch_kind("area_highlight.frag")==-1&&patch_kind("unified.frag")==-1);
    puts("PASS revealed interior retains FOV; grenade and scene shaders are not patched in this proof");
    wglMakeCurrent(NULL,NULL);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);puts("Offline GPU checks passed; no game launched or controlled.");return 0;
}
