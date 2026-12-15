#pragma once
/* Manual scene-surface / map and native-height roof coverage comparison.
   These reads only run on Ctrl+Alt+F9. */
static bool trace_surface_world(const GLfloat inverse[16],double ndcx,double ndcy,double clipz,double out[3]){
    double in[4]={ndcx,ndcy,clipz,1.0},ws[4]={0};
    for(int c=0;c<4;c++)for(int r=0;r<4;r++)ws[c]+=in[r]*inverse[c*4+r];
    if(!isfinite(ws[3])||fabs(ws[3])<1e-8)return false;
    for(int c=0;c<3;c++){out[c]=ws[c]/ws[3];if(!isfinite(out[c]))return false;}
    return true;
}
/* inMapSize is the first vec4 of the verified native std140 uniforms block.
   Read the actual indexed binding/range selected by live_map_consumer. */
static bool trace_surface_map_size(GLuint program,GLuint block,GLfloat size[4]){
    GLint binding=-1,buffer=0,old=0,total=0;
    lGetActiveUniformBlockiv(program,block,0x8a3f,&binding);
    if(binding<0)return false;
    lGetIntegeri_v(0x8a28,(GLuint)binding,&buffer);
    if(!buffer)return false;
    void (APIENTRY *get_range)(GLenum,GLuint,int64_t*)=(void*)wglGetProcAddress("glGetInteger64i_v");
    void (APIENTRY *get_param)(GLenum,GLenum,GLint*)=(void*)wglGetProcAddress("glGetBufferParameteriv");
    void (APIENTRY *get_data)(GLenum,intptr_t,intptr_t,void*)=(void*)wglGetProcAddress("glGetBufferSubData");
    if((uintptr_t)get_range<=3||(intptr_t)get_range==-1||
       (uintptr_t)get_param<=3||(intptr_t)get_param==-1||
       (uintptr_t)get_data<=3||(intptr_t)get_data==-1)return false;
    int64_t start=0,range=0;
    get_range(0x8a29,(GLuint)binding,&start); /* UNIFORM_BUFFER_START */
    get_range(0x8a2a,(GLuint)binding,&range); /* UNIFORM_BUFFER_SIZE */
    glGetIntegerv(0x8a28,&old);lBindBuffer(0x8a11,(GLuint)buffer);
    get_param(0x8a11,0x8764,&total);
    bool ok=start>=0&&total>=16&&start<=total-16&&(range==0||range>=16);
    if(ok)get_data(0x8a11,(intptr_t)start,16,size);
    lBindBuffer(0x8a11,(GLuint)old);
    return ok&&isfinite(size[2])&&isfinite(size[3])&&size[2]>0.f&&size[3]>0.f;
}
static int trace_surface_clamp(int n,int size){return n<0?0:(n>=size?size-1:n);}
static double trace_surface_mix(double a,double b,double c,double d,double x,double y){
    return (a+(b-a)*x)*(1.-y)+(c+(d-c)*x)*y;
}
static double trace_surface_mask(TraceDepthTexture t,double u,double v){
    if(!t.id||t.width<=0||t.height<=0||!isfinite(u)||!isfinite(v)||
       u<0.||u>=1.||v<0.||v>=1.){
        api->Log("GIB SURFACE mask unavailable/outside: id=%u uv=%.9g,%.9g",t.id,u,v);
        return isfinite(u)&&isfinite(v)&&(u<0.||u>=1.||v<0.||v>=1.)?0.:-1.;
    }
    const int radius=8;
    double sx=u*t.width-.5,sy=v*t.height-.5;
    int cx=(int)floor(u*t.width),cy=(int)floor(v*t.height);
    int x0=trace_surface_clamp(cx-radius,t.width),y0=trace_surface_clamp(cy-radius,t.height);
    int x1=trace_surface_clamp(cx+radius,t.width),y1=trace_surface_clamp(cy+radius,t.height);
    int w=x1-x0+1,h=y1-y0+1;
    GLfloat grid[17*17]={0};GLenum status=0;
    if(!trace_depth_rect(t,x0,y0,w,h,grid,&status)){
        api->Log("GIB SURFACE mask read unavailable: id=%u status=0x%x",t.id,(unsigned)status);return -1.;
    }
    int a=trace_surface_clamp((int)floor(sx),t.width)-x0,b=trace_surface_clamp((int)floor(sx)+1,t.width)-x0;
    int c=trace_surface_clamp((int)floor(sy),t.height)-y0,d=trace_surface_clamp((int)floor(sy)+1,t.height)-y0;
    double linear=trace_surface_mix(grid[c*w+a],grid[c*w+b],grid[d*w+a],grid[d*w+b],sx-floor(sx),sy-floor(sy));
    double nearest_any=-1.,nearest_full=-1.,maximum=0.;
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        double val=grid[j*w+i],dx=x0+i-sx,dy=y0+j-sy,dist=sqrt(dx*dx+dy*dy);
        if(val>maximum)maximum=val;
        if(val>0.&&(nearest_any<0.||dist<nearest_any))nearest_any=dist;
        if(val>=.99&&(nearest_full<0.||dist<nearest_full))nearest_full=dist;
    }
    api->Log("GIB SURFACE mask=%u size=%dx%d uv=%.9g,%.9g texel=%.6f,%.6f center=%d,%d bilinear=%.7g max=%.7g nearest-nonzero=%.5g nearest-full=%.5g neighborhood=%d,%d %dx%d (distances in texels; -1=none within region)",
        t.id,t.width,t.height,u,v,sx,sy,cx,cy,linear,maximum,nearest_any,nearest_full,x0,y0,w,h);
    for(int j=0;j<h;j++){
        char row[35];static const char hex[]="0123456789abcdef";
        for(int i=0;i<w;i++){double f=grid[j*w+i];unsigned q=isfinite(f)?(unsigned)(fmin(1.,fmax(0.,f))*255.+.5):0;row[2*i]=hex[q>>4];row[2*i+1]=hex[q&15];}
        row[2*w]=0;api->Log("GIB SURFACE mask-row y=%d x=%d values=%s",y0+j,x0,row);
    }
    return linear;
}
/* Mirror the area fragment's world-distance comparison using the actual
   bound RG roof texel. This is a CPU estimate, not GPU branch instrumentation. */
static double trace_roof_distance(const double scene[3],const double roof[3]){
    double dx=roof[0]-scene[0],dy=roof[1]-scene[1],dz=roof[2]-scene[2];
    return sqrt(dx*dx+dy*dy+dz*dz);
}
static const char *trace_roof_decision(int enabled,double hide,double coverage,double distance){
    if(!enabled)return "disabled";
    if(hide>=1.)return "map-already-concealed";
    if(coverage<=0.)return "no-roof-concealment";
    if(hide>=0.&&coverage<=hide)return "no-additional-concealment";
    if(!isfinite(distance)||distance<0.)return "invalid-reconstruction";
    if(distance*distance>0.01)return "depth-mismatch";
    if(hide<0.)return "depth-match-map-unavailable";
    return "accepted";
}
static void trace_surface_roof(const LiveConsumer *s,const GLfloat inverse[16],double ndcx,double ndcy,
                               int x,int y,const double world[3],double hide){
    GLuint program=s->map_program;
    GLint loc=live_location(program,U_AREA_ROOF_ENABLED),enabled=0,unit=-1,sampler=-1;
    if(loc>=0)lGetUniformiv(program,loc,&enabled);
    if(!enabled||!s->area_roof){
        api->Log("GIB ROOF decision=disabled uniform=%d scoped=%d captured=%d texture=%u map-hide=%.7g",
            enabled,s->area_roof,roof_surface.valid,roof_surface.texture,hide);return;
    }
    TraceDepthTexture t=trace_depth_sampler(program,"rakeAreaRoof",&unit,&sampler);
    GLfloat rg[2];GLenum status=0;
    if(!trace_roof_sample(t,x,y,rg,&status)){
        api->Log("GIB ROOF decision=sample-unavailable uniform=%d unit=%d texture=%u size=%dx%d format=0x%x pixel=%d,%d status=0x%x",
            enabled,unit,t.id,t.width,t.height,(unsigned)t.format,x,y,(unsigned)status);return;
    }
    double roof[3]={0},distance=-1.;
    if(rg[0]>0.f&&trace_surface_world(inverse,ndcx,ndcy,2.*rg[1]-1.,roof))distance=trace_roof_distance(world,roof);
    const char *decision=trace_roof_decision(enabled,hide,rg[0],distance);
    api->Log("GIB ROOF texture=%u unit=%d pixel=%d,%d map-hide=%.7g roof-hide=%.7g roof-depth=%.9g roof-world=%.9g,%.9g,%.9g distance-m=%.9g tolerance-m=0.10 decision=%s (CPU estimate; distance=-1 means unavailable)",
        t.id,unit,x,y,hide,(double)rg[0],(double)rg[1],roof[0],roof[1],roof[2],distance,decision);
}
static void trace_surface_draw(const LiveConsumer *s){
    if(!suspicion_trace.active||!area_scope||!s->changed||!s->map||
       suspicion_trace.surface_reports>=2)return;
    GLuint program=s->map_program;
    GLint flag=live_location(program,U_AREA_DEPTH_ENABLED);
    if(flag<0)return;
    suspicion_trace.surface_reports++;
    GLint current=0;glGetIntegerv(0x8b8d,&current);
    if((GLuint)current!=program||!s->area_depth){
        api->Log("GIB SURFACE unavailable: active-program=%d expected=%u surface-depth=%d",current,program,s->area_depth);return;
    }
    GLfloat inverse[16],clip[2],inv_view[2],map[4]={0};
    GLint il=live_location(program,U_MAP_INVERSE),cl=live_location(program,U_AREA_DEPTH_CLIP),vl=live_location(program,U_MAP_VIEWPORT);
    if(il<0||cl<0||vl<0||!trace_surface_map_size(program,s->map_block,map)){
        api->Log("GIB SURFACE unavailable: camera/map uniforms");return;
    }
    lGetUniformfv(program,il,inverse);lGetUniformfv(program,cl,clip);lGetUniformfv(program,vl,inv_view);
    GLint unit,sampler,view[4]={0};
    TraceDepthTexture depth=trace_depth_sampler(program,"rakeAreaDepth",&unit,&sampler);
    TraceDepthTexture mask=trace_depth_sampler(program,"rakeLiveMask",&unit,&sampler);
    glGetIntegerv(GL_VIEWPORT,view);
    int x=trace_depth_coord(suspicion_trace.u,view[2]),y=trace_depth_coord(1.-suspicion_trace.v,view[3]);
    GLfloat linear=-1.f;GLenum status=0;
    if(x<0||y<0||!trace_depth_sample(depth,view[0]+x,view[1]+y,&linear,&status)||
       linear<=0.f||!isfinite(clip[0])||fabsf(clip[0])<=1e-8f){
        api->Log("GIB SURFACE unavailable: depth=%u pixel=%d,%d linear=%.9g status=0x%x",depth.id,x,y,(double)linear,(unsigned)status);return;
    }
    double ndcx=(view[0]+x+.5)*inv_view[0]*2.-1.,ndcy=(view[1]+y+.5)*inv_view[1]*2.-1.;
    double clipz=fmin(1.,fmax(-1.,(1./linear-clip[1])/clip[0])),world[3];
    if(!trace_surface_world(inverse,ndcx,ndcy,clipz,world)){api->Log("GIB SURFACE unavailable: inverse transform");return;}
    double u=world[0]*map[2]+.5,v=world[2]*map[3]+.5;
    api->Log("GIB SURFACE program=%u pixel=%d,%d depth=%u linear=%.9g clip-z=%.9g world=%.9g,%.9g,%.9g map-size=%.9g,%.9g,%.9g,%.9g",
        program,view[0]+x,view[1]+y,depth.id,(double)linear,clipz,world[0],world[1],world[2],
        (double)map[0],(double)map[1],(double)map[2],(double)map[3]);
    GLfloat hardware=trace_depth_hardware(suspicion_trace.u,suspicion_trace.v);
    double hw[3];
    if(hardware>=0.f&&hardware<=1.f&&trace_surface_world(inverse,ndcx,ndcy,2.*hardware-1.,hw)){
        api->Log("GIB SURFACE hardware=%.9g world=%.9g,%.9g,%.9g delta-world=%.9g,%.9g,%.9g delta-map-texels=%.6g,%.6g",
            (double)hardware,hw[0],hw[1],hw[2],world[0]-hw[0],world[1]-hw[1],world[2]-hw[2],
            (world[0]-hw[0])*map[2]*mask.width,(world[2]-hw[2])*map[3]*mask.height);
    }else api->Log("GIB SURFACE hardware comparison unavailable");
    double hide=trace_surface_mask(mask,u,v);
    trace_surface_roof(s,inverse,ndcx,ndcy,view[0]+x,view[1]+y,world,hide);
}
