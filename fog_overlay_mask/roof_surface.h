#pragma once
/* Native-height roof-only supplement. The map-space capture remains primary.
   Single-sample RG32F stores concealment and window depth; a private depth
   buffer selects the nearest roof, including explored roofs. No scene copy,
   no AA-specific route, no replay of scene objects. */
static struct {
    HGLRC context;
    GLuint target,texture,depth;
    int width,height;
    bool valid;
    unsigned reports,errors;
} roof_surface;
static bool roof_surface_allocate(void){
    if(roof_surface.context!=live.context){memset(&roof_surface,0,sizeof roof_surface);roof_surface.context=live.context;}
    if(roof_surface.texture&&roof_surface.width==live.width&&roof_surface.height==live.height)return true;
    roof_surface.width=0;
    GLint fb=0,tex=0,rb=0,unpack=0;
    glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
    glGetIntegerv(0x8ca7,&rb);glGetIntegerv(0x88ef,&unpack);
    lBindBuffer(0x88ec,0);
    if(!roof_surface.target)lGenFramebuffers(1,&roof_surface.target);
    if(!roof_surface.texture)glGenTextures(1,&roof_surface.texture);
    if(!roof_surface.depth)lGenRenderbuffers(1,&roof_surface.depth);
    glBindTexture(GL_TEXTURE_2D,roof_surface.texture);
    glTexImage2D(GL_TEXTURE_2D,0,0x8230,live.width,live.height,0,0x8227,GL_FLOAT,NULL); /* RG32F */
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
    lBindRenderbuffer(0x8d41,roof_surface.depth);
    lRenderbufferStorage(0x8d41,0x81a6,live.width,live.height); /* DEPTH_COMPONENT24 */
    lBindFramebuffer(L_DRAW,roof_surface.target);
    lFramebufferTexture2D(L_DRAW,L_MASK,GL_TEXTURE_2D,roof_surface.texture,0);
    lFramebufferRenderbuffer(L_DRAW,0x8d00,0x8d41,roof_surface.depth);
    GLenum buffers[8]={GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,GL_NONE,L_MASK};
    lDrawBuffers(8,buffers);
    bool ok=lCheckFramebufferStatus(L_DRAW)==0x8cd5;
    lBindFramebuffer(L_DRAW,(GLuint)fb);lBindRenderbuffer(0x8d41,(GLuint)rb);
    glBindTexture(GL_TEXTURE_2D,(GLuint)tex);lBindBuffer(0x88ec,(GLuint)unpack);
    GLenum error=live_errors(&roof_surface.errors);
    if(!ok||error)return false;
    roof_surface.width=live.width;roof_surface.height=live.height;return true;
}
static void roof_surface_capture(void *shader,GLuint program,GLint model,GLint probe,GLint map_uniform){
    roof_surface.valid=false;
    GLint surface=live_location(program,U_ROOF_SURFACE),fast=live_location(program,U_ROOF);
    if(surface<0||fast<0||map_uniform<0||!roof_surface_allocate())return;
    GLfloat matrix[12];GLint old_probe=0,old_fast=0,old_surface=0,old_map=0,fb=0,func=0;
    GLdouble range[2];GLboolean write=GL_FALSE,mask[4];
    lGetUniformfv(program,model,matrix);lGetUniformiv(program,probe,&old_probe);
    lGetUniformiv(program,fast,&old_fast);lGetUniformiv(program,surface,&old_surface);
    lGetUniformiv(program,map_uniform,&old_map);
    glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_DEPTH_FUNC,&func);
    glGetDoublev(GL_DEPTH_RANGE,range);glGetBooleanv(GL_DEPTH_WRITEMASK,&write);
    lGetBooleani_v(GL_COLOR_WRITEMASK,7,mask);
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),stencil=glIsEnabled(GL_STENCIL_TEST),
        scissor=glIsEnabled(GL_SCISSOR_TEST),blend=lIsEnabledi(GL_BLEND,7);
    lBindFramebuffer(L_DRAW,roof_surface.target);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);lDisablei(GL_BLEND,7);
    lColorMaski(7,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);glDepthRange(0.,1.);
    const GLfloat zero[4]={0},one=1.f;
    lClearBufferfv(0x1800,7,zero);lClearBufferfv(0x1801,0,&one);
    lUniform1i(map_uniform,0);lUniform1i(probe,1);lUniform1i(fast,1);lUniform1i(surface,1);
    /* Same native raised roof helper and camera projection as main 0.9.21.
       Keep the native cull state. Floors are intentionally not replayed. */
    wall_replay=true;wall_render_roofs(false,2,shader);wall_replay=false;
    lUniformMatrix3x4fv(model,1,GL_FALSE,matrix);
    lUniform1i(surface,old_surface);lUniform1i(fast,old_fast);
    lUniform1i(probe,old_probe);lUniform1i(map_uniform,old_map);
    lBindFramebuffer(L_DRAW,(GLuint)fb);
    glDepthRange(range[0],range[1]);glDepthMask(write);glDepthFunc((GLenum)func);
    if(!depth)glDisable(GL_DEPTH_TEST);if(stencil)glEnable(GL_STENCIL_TEST);
    if(scissor)glEnable(GL_SCISSOR_TEST);if(blend)lEnablei(GL_BLEND,7);
    lColorMaski(7,mask[0],mask[1],mask[2],mask[3]);
    GLenum error=live_errors(&roof_surface.errors);
    roof_surface.valid=!error;
    if(roof_surface.reports<2&&api){
        roof_surface.reports++;
        api->Log("GIB native-height roof supplement: ready=%d size=%dx%d error=0x%x",roof_surface.valid,roof_surface.width,roof_surface.height,(unsigned)error);
    }
}
