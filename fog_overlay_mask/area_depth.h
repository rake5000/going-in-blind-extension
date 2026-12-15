#pragma once
/* Native linear depth producer -> scoped grenade consumer. No AA-mode
   assumptions, no texture allocation/copy/readback in ordinary frames. */
static struct {
    HGLRC context;
    GLuint texture,producer;
    GLint view[4];
    GLfloat clip[2];
    bool ready;
} area_depth;
static unsigned area_depth_reports;
static void area_depth_reset(void){memset(&area_depth,0,sizeof area_depth);}
static bool area_depth_conversion(const GLfloat v[4]){
    return isfinite(v[0])&&isfinite(v[1])&&isfinite(v[2])&&isfinite(v[3])&&
        v[0]<-1e-8f&&v[1]>0.f&&fabsf(v[2]-2.f*v[0])<1e-3f&&
        fabsf(v[3]-(v[1]-v[0]))<1e-3f;
}
static void area_depth_producer(void){
    if(!enable_setting.value||!separate_guarded_paths||!blend_scope||area_depth.ready||
       !live.loaded||live.context!=wglGetCurrentContext())return;
    GLint current=0;glGetIntegerv(0x8b8d,&current);if(!current)return;
    GLuint p=(GLuint)current;
    GLint loc=live_location(p,U_DEPTH_CONVERSION);
    if(loc<0||!native_depth_fragment(p,"data/shaders/linearize_depth.frag"))return;
    GLfloat conversion[4]={0};lGetUniformfv(p,loc,conversion);
    if(!area_depth_conversion(conversion))return;
    GLint fb=0,buffer=0,type=0,object=0,level=-1,view[4]={0};
    glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_DRAW_BUFFER,&buffer);
    glGetIntegerv(GL_VIEWPORT,view);
    if(!fb||buffer<L_COLOR||buffer>=L_COLOR+16||view[0]||view[1]||view[2]<=0||view[3]<=0)return;
    lGetFramebufferAttachmentParameteriv(L_DRAW,(GLenum)buffer,0x8cd0,&type);
    if(type!=GL_TEXTURE)return;
    lGetFramebufferAttachmentParameteriv(L_DRAW,(GLenum)buffer,0x8cd1,&object);
    lGetFramebufferAttachmentParameteriv(L_DRAW,(GLenum)buffer,0x8cd2,&level);
    if(!object||level!=0)return;
    TraceDepthTexture t=trace_depth_info((GLuint)object);
    if(t.id!=(GLuint)object||t.width!=view[2]||t.height!=view[3]||t.compare!=GL_NONE||
       (t.red_type!=GL_FLOAT&&t.red_type!=0x8c17))return;
    area_depth.context=live.context;area_depth.texture=t.id;area_depth.producer=(GLuint)fb;
    memcpy(area_depth.view,view,sizeof view);memcpy(area_depth.clip,conversion,sizeof area_depth.clip);
    area_depth.ready=true;
}
/* Do not read from a texture attached to the current draw framebuffer.
   This checks the actual render target, not a graphics setting. */
static bool area_depth_target_safe(GLint target,GLuint texture){
    if(!target)return true;
    if((GLuint)target==area_depth.producer)return false;
    GLint limit=0;glGetIntegerv(0x8cdf,&limit); /* MAX_COLOR_ATTACHMENTS */
    for(GLint i=0;i<limit;i++){
        GLint type=0,id=0;lGetFramebufferAttachmentParameteriv(L_DRAW,L_COLOR+i,0x8cd0,&type);
        if(type==GL_TEXTURE){
            lGetFramebufferAttachmentParameteriv(L_DRAW,L_COLOR+i,0x8cd1,&id);
            if((GLuint)id==texture)return false;
        }
    }
    return true;
}
static void area_depth_before(LiveConsumer *s){
    if(!s->changed||!s->map||!area_scope)return;
    GLuint p=s->map_program;GLint flag=live_location(p,U_AREA_DEPTH_ENABLED);
    if(flag<0)return; /* Only the patched area fragment declares this flag. */
    lUniform1i(flag,0);
    if(!area_depth.ready||area_depth.context!=live.context||!glIsTexture(area_depth.texture)||
       memcmp(area_depth.view,live.view,sizeof area_depth.view))return;
    GLint target=0;glGetIntegerv(L_DRAW_BINDING,&target);
    if(!area_depth_target_safe(target,area_depth.texture))return;
    GLint sampler=live_location(p,U_AREA_DEPTH),clip=live_location(p,U_AREA_DEPTH_CLIP);
    if(sampler<0||clip<0||!lUniform2f)return;
    /* Units 22/23 already belong to GIBe's wall/map mask. The loader
       requires >=24 fragment texture units; unit 21 is scoped and restored. */
    GLint active=0;glGetIntegerv(0x84e0,&active);lActiveTexture(0x84c0+21);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->depth_binding);
    lGetIntegeri_v(0x8919,21,&s->depth_sampler);
    lBindSampler(21,0);glBindTexture(GL_TEXTURE_2D,area_depth.texture);
    lActiveTexture((GLenum)active);
    lUniform1i(sampler,21);lUniform2f(clip,area_depth.clip[0],area_depth.clip[1]);
    lUniform1i(flag,1);s->depth_flag=flag;s->area_depth=true;
    GLint roof_flag=live_location(p,U_AREA_ROOF_ENABLED),roof_sampler=live_location(p,U_AREA_ROOF);
    if(roof_flag>=0)lUniform1i(roof_flag,0);
    if(roof_flag>=0&&roof_sampler>=0&&roof_surface.valid&&roof_surface.context==live.context&&
       roof_surface.width==live.width&&roof_surface.height==live.height&&
       (GLuint)target!=roof_surface.target&&glIsTexture(roof_surface.texture)){
        glGetIntegerv(0x84e0,&active);lActiveTexture(0x84c0+20);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&s->roof_binding);lGetIntegeri_v(0x8919,20,&s->roof_sampler);
        lBindSampler(20,0);glBindTexture(GL_TEXTURE_2D,roof_surface.texture);lActiveTexture((GLenum)active);
        lUniform1i(roof_sampler,20);lUniform1i(roof_flag,1);s->roof_flag=roof_flag;s->area_roof=true;
    }
    if(area_depth_reports<2&&api){
        area_depth_reports++;
        api->Log("GIB grenade surface depth active: native texture=%u %dx%d source-fbo=%u target-fbo=%d clip=%.7g,%.7g",
            area_depth.texture,area_depth.view[2],area_depth.view[3],area_depth.producer,target,
            (double)area_depth.clip[0],(double)area_depth.clip[1]);
    }
}
static void area_depth_after(LiveConsumer *s){
    if(!s->area_depth)return;
    lUniform1i(s->depth_flag,0);
    GLint active=0;glGetIntegerv(0x84e0,&active);
    if(s->area_roof){lUniform1i(s->roof_flag,0);lActiveTexture(0x84c0+20);glBindTexture(GL_TEXTURE_2D,(GLuint)s->roof_binding);lBindSampler(20,(GLuint)s->roof_sampler);s->area_roof=false;}
    lActiveTexture(0x84c0+21);glBindTexture(GL_TEXTURE_2D,(GLuint)s->depth_binding);
    lBindSampler(21,(GLuint)s->depth_sampler);lActiveTexture((GLenum)active);
    s->area_depth=false;
}
