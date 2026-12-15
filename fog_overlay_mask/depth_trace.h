#pragma once
/* Manual depth-resource attribution only. The existing pixel trace calls
   these routines exclusively on a requested frame. No production bindings,
   copies, shader modifications or additional ordinary-frame GL queries. */
typedef struct {GLuint id;GLint width,height,format,red_type,compare;} TraceDepthTexture;
static struct {
    bool linear_seen,fog_seen;
    GLuint output;
    TraceDepthTexture depth;
    GLfloat conversion[4],near_plane,far_plane;
    unsigned area_samples;
} depth_trace;

static TraceDepthTexture trace_depth_info(GLuint id){
    TraceDepthTexture t={0};
    if(!id||!glIsTexture(id))return t;
    /* Only names obtained from a native sampler2D binding reach here. */
    GLint prior=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&prior);
    glBindTexture(GL_TEXTURE_2D,id);
    GLint bound=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
    if((GLuint)bound!=id)return t;
    t.id=id;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&t.width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&t.height);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_INTERNAL_FORMAT,&t.format);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,0x8c10,&t.red_type); /* RED_TYPE */
    glGetTexParameteriv(GL_TEXTURE_2D,0x884c,&t.compare); /* COMPARE_MODE */
    glBindTexture(GL_TEXTURE_2D,(GLuint)prior);
    return t;
}
static TraceDepthTexture trace_depth_sampler(GLuint program,const char *name,GLint *unit,GLint *sampler){
    TraceDepthTexture t={0};
    *unit=-1;*sampler=-1;
    GLint loc=lGetUniformLocation(program,name),units=0,active=0,id=0;
    if(loc<0)return t;
    lGetUniformiv(program,loc,unit);
    glGetIntegerv(0x8b4d,&units); /* MAX_COMBINED_TEXTURE_IMAGE_UNITS */
    if(*unit<0||*unit>=units)return t;
    glGetIntegerv(0x84e0,&active);lActiveTexture(0x84c0+*unit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&id);
    lGetIntegeri_v(0x8919,(GLuint)*unit,sampler);
    t=trace_depth_info((GLuint)id);
    lActiveTexture((GLenum)active);return t;
}
static int trace_depth_coord(double f,int size){
    if(size<=0||!isfinite(f)||f<0.0||f>1.0)return -1;
    int x=(int)(f*size);return x<size?x:size-1;
}
/* Read a bounded color rectangle through a temporary READ framebuffer.
   Never write the native image or bind it to a new draw target. */
static bool trace_depth_rect_channels(TraceDepthTexture t,int x,int y,int w,int h,GLenum format,GLfloat *value,GLenum *status){
    *status=0;
    if((format!=GL_RED&&format!=0x8227)||!t.id||x<0||y<0||w<=0||h<=0||w>17||h>17||x>=t.width||y>=t.height||
       w>t.width-x||h>t.height-y||t.compare!=GL_NONE||
       (t.red_type!=GL_FLOAT&&t.red_type!=0x8c17&&t.red_type!=0x8f9c)||
       !capture_load())return false;
    void (APIENTRY *del)(GLsizei,const GLuint*)=(void*)wglGetProcAddress("glDeleteFramebuffers");
    if((uintptr_t)del<=3||(intptr_t)del==-1)return false;
    GLuint fb=0;lGenFramebuffers(1,&fb);if(!fb)return false;
    GLint draw=0,swap=0;glGetIntegerv(L_DRAW_BINDING,&draw);
    ReadState state;read_begin(&state,false);
    glGetIntegerv(GL_PACK_SWAP_BYTES,&swap);glPixelStorei(GL_PACK_SWAP_BYTES,GL_FALSE);
    lBindFramebuffer(L_READ,fb);
    lFramebufferTexture2D(L_READ,L_COLOR,GL_TEXTURE_2D,t.id,0);
    glReadBuffer(L_COLOR);*status=lCheckFramebufferStatus(L_READ);
    if(*status==0x8cd5)glReadPixels(x,y,w,h,format,GL_FLOAT,value);
    lBindFramebuffer(L_READ,(GLuint)draw); /* read_end restores this selector */
    glPixelStorei(GL_PACK_SWAP_BYTES,swap);read_end(&state);del(1,&fb);
    return *status==0x8cd5;
}
static bool trace_depth_rect(TraceDepthTexture t,int x,int y,int w,int h,GLfloat *value,GLenum *status){
    return trace_depth_rect_channels(t,x,y,w,h,GL_RED,value,status);
}
static bool trace_roof_sample(TraceDepthTexture t,int x,int y,GLfloat value[2],GLenum *status){
    value[0]=value[1]=-1.f;
    return trace_depth_rect_channels(t,x,y,1,1,0x8227,value,status)&&
        isfinite(value[0])&&isfinite(value[1])&&value[0]>=0.f&&value[0]<=1.f&&value[1]>=0.f&&value[1]<=1.f;
}
static bool trace_depth_sample(TraceDepthTexture t,int x,int y,GLfloat *value,GLenum *status){
    *value=-1.f;
    return trace_depth_rect(t,x,y,1,1,value,status)&&isfinite(*value)&&*value>=0.f&&*value<=1.f;
}
static GLfloat trace_depth_hardware(double u,double v){
    GLint fb=0,view[4]={0},samples=0,bits=0;
    glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,view);
    glGetIntegerv(GL_DEPTH_BITS,&bits);glGetIntegerv(0x80a9,&samples);
    int x=trace_depth_coord(u,view[2]),y=trace_depth_coord(1.-v,view[3]);
    if(!bits||(fb&&samples)||x<0||y<0||!capture_load())return -1.f;
    GLfloat z=-1.f;GLint swap=0;ReadState state;read_begin(&state,false);
    glGetIntegerv(GL_PACK_SWAP_BYTES,&swap);glPixelStorei(GL_PACK_SWAP_BYTES,GL_FALSE);
    glReadPixels(view[0]+x,view[1]+y,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&z);
    glPixelStorei(GL_PACK_SWAP_BYTES,swap);read_end(&state);return z;
}
static void trace_depth_report(const char *stage,double u,double v){
    TraceDepthTexture t=trace_depth_info(depth_trace.depth.id);
    if(!t.id){api->Log("GIB DEPTH stage=%s no verified native sampler2D resource",stage);return;}
    GLint fb=0,view[4]={0};glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,view);
    int x=trace_depth_coord(u,t.width),y=trace_depth_coord(1.-v,t.height);
    GLfloat depth=-1.f;GLenum status=0;
    bool ok=trace_depth_sample(t,x,y,&depth,&status);
    GLfloat hardware=trace_depth_hardware(u,v),expected=-1.f;
    if(depth_trace.linear_seen&&hardware>=0.f&&hardware<=1.f){
        float denominator=depth_trace.conversion[2]*hardware+depth_trace.conversion[3];
        if(isfinite(denominator)&&denominator>0.f)expected=1.f/denominator;
    }
    api->Log("GIB DEPTH stage=%s texture=%u size=%dx%d format=0x%x red-type=0x%x compare=0x%x producer=%u match=%d same-layout=%d draw-fbo=%d viewport=%d,%d,%d,%d texel=%d,%d linear=%.9g sample-ok=%d read-status=0x%x hardware=%.9g expected=%.9g",
        stage,t.id,t.width,t.height,(unsigned)t.format,(unsigned)t.red_type,(unsigned)t.compare,depth_trace.output,
        depth_trace.output!=0&&t.id==depth_trace.output,
        t.width==depth_trace.depth.width&&t.height==depth_trace.depth.height&&t.format==depth_trace.depth.format,
        fb,view[0],view[1],view[2],view[3],x,y,(double)depth,ok,(unsigned)status,(double)hardware,(double)expected);
}
/* Resolve the exact native fragment using the already guarded shader table.
   The uniform signatures are only a cheap filter on manual blend draws. */
static bool native_depth_fragment(GLuint program,const char *path){
    uintptr_t manager=0,table=0;uint32_t count=0;
    if(!batch_shader_manager_global||!batch_shader_read(batch_shader_manager_global,&manager,sizeof manager)||!manager||
       !batch_shader_read((const void*)(manager+0x20040),&table,sizeof table)||!table||
       !batch_shader_read((const void*)(manager+0x20048),&count,sizeof count)||count>4096)return false;
    for(uint32_t i=0;i<count;i++){
        if(strcmp(batch_shader_records[i].fragment,path))continue;
        uintptr_t obj=0;GLuint id=0;
        if(batch_shader_read((const void*)(table+(uintptr_t)i*sizeof obj),&obj,sizeof obj)&&obj&&
           batch_shader_read((const void*)obj,&id,sizeof id)&&id==program)return true;
    }
    return false;
}
static void trace_depth_draw(double u,double v,uintptr_t base,uintptr_t parent){
    if(!live.loaded||live.context!=wglGetCurrentContext())return;
    if(area_scope){
        /* Exact highlight wrapper return, before the actual color draw. */
        if(parent>=base&&parent-base==0x15a2f1&&depth_trace.area_samples<2){
            depth_trace.area_samples++;
            trace_depth_report("grenade-before-draw",u,v);
        }
        return;
    }
    if(!blend_scope||(depth_trace.linear_seen&&depth_trace.fog_seen))return;
    GLint current=0;glGetIntegerv(0x8b8d,&current);if(!current)return;
    GLuint p=(GLuint)current;
    GLint conversion=lGetUniformLocation(p,"zLinearConversion");
    if(!depth_trace.linear_seen&&conversion>=0&&native_depth_fragment(p,"data/shaders/linearize_depth.frag")){
        depth_trace.linear_seen=true;lGetUniformfv(p,conversion,depth_trace.conversion);
        GLint near_loc=lGetUniformLocation(p,"nearPlane"),far_loc=lGetUniformLocation(p,"farPlane");
        if(near_loc>=0)lGetUniformfv(p,near_loc,&depth_trace.near_plane);
        if(far_loc>=0)lGetUniformfv(p,far_loc,&depth_trace.far_plane);
        GLint unit,sampler,fb=0,buffer=0,type=0,object=0;
        TraceDepthTexture input=trace_depth_sampler(p,"inTex0",&unit,&sampler);
        glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_DRAW_BUFFER,&buffer);
        if(fb&&buffer>=L_COLOR&&buffer<L_COLOR+16){
            lGetFramebufferAttachmentParameteriv(L_DRAW,(GLenum)buffer,0x8cd0,&type);
            if(type==GL_TEXTURE)lGetFramebufferAttachmentParameteriv(L_DRAW,(GLenum)buffer,0x8cd1,&object);
        }
        depth_trace.output=(GLuint)object;
        api->Log("GIB DEPTH linearize program=%u inTex0-unit=%d sampler=%d input=%u size=%dx%d format=0x%x output-fbo=%d attachment=0x%x type=0x%x output-texture=%u conversion=%.9g,%.9g,%.9g,%.9g near=%.9g far=%.9g",
            p,unit,sampler,input.id,input.width,input.height,(unsigned)input.format,fb,(unsigned)buffer,(unsigned)type,depth_trace.output,
            (double)depth_trace.conversion[0],(double)depth_trace.conversion[1],(double)depth_trace.conversion[2],(double)depth_trace.conversion[3],
            (double)depth_trace.near_plane,(double)depth_trace.far_plane);
    }
    if(!depth_trace.fog_seen&&lGetUniformLocation(p,"inFrustumCorners[0]")>=0&&
       native_depth_fragment(p,"data/shaders/height_fog.frag")){
        depth_trace.fog_seen=true;GLint unit,sampler;
        depth_trace.depth=trace_depth_sampler(p,"inTex1",&unit,&sampler);
        api->Log("GIB DEPTH height-fog program=%u inTex1-unit=%d sampler=%d texture=%u",p,unit,sampler,depth_trace.depth.id);
        trace_depth_report("height-fog",u,v);
    }
}
