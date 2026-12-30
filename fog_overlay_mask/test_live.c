/* Exercise the exact native draw callback against a real window backbuffer.
   The window stays hidden; this test never opens or controls the game. */
#define FOG_MASK_TEST 1
#include "fog_mask.c"
#include "wall_probe.h"
#include <assert.h>
#include <math.h>
#define Q_PROC(ret,name,args) static ret (APIENTRY *q##name) args
Q_PROC(GLuint,CreateShader,(GLenum));Q_PROC(void,ShaderSource,(GLuint,GLsizei,const char*const*,const GLint*));
Q_PROC(void,CompileShader,(GLuint));Q_PROC(void,GetShaderiv,(GLuint,GLenum,GLint*));Q_PROC(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,char*));
Q_PROC(GLuint,CreateProgram,(void));Q_PROC(void,AttachShader,(GLuint,GLuint));Q_PROC(void,BindFragDataLocation,(GLuint,GLuint,const char*));
Q_PROC(void,LinkProgram,(GLuint));Q_PROC(void,GetProgramiv,(GLuint,GLenum,GLint*));Q_PROC(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,char*));
Q_PROC(void,UseProgram,(GLuint));Q_PROC(void,Uniform4f,(GLint,GLfloat,GLfloat,GLfloat,GLfloat));
Q_PROC(void,GetMultisamplefv,(GLenum,GLuint,GLfloat*));
Q_PROC(void,DrawElementsInstanced,(GLenum,GLsizei,GLenum,const void*,GLsizei));Q_PROC(void,DrawArraysInstanced,(GLenum,GLint,GLsizei,GLsizei));
Q_PROC(void,GenSamplers,(GLsizei,GLuint*));Q_PROC(void,SamplerParameteri,(GLuint,GLenum,GLint));
static GLuint compile(GLenum kind,const char *source){
    GLuint shader=qCreateShader(kind);qShaderSource(shader,1,&source,NULL);qCompileShader(shader);GLint ok;qGetShaderiv(shader,0x8b81,&ok);
    if(!ok){char log[8192];qGetShaderInfoLog(shader,sizeof log,NULL,log);puts(log);}assert(ok);return shader;
}
static GLuint program(const char *vertex,const char *fragment){
    GLuint p=qCreateProgram();qAttachShader(p,compile(0x8b31,vertex));qAttachShader(p,compile(0x8b30,fragment));qBindFragDataLocation(p,0,"outFragColor0");qLinkProgram(p);
    GLint ok;qGetProgramiv(p,0x8b82,&ok);if(!ok){char log[8192];qGetProgramInfoLog(p,sizeof log,NULL,log);puts(log);}assert(ok);return p;
}
/* Compile the map-instrumented versions of the same native fixtures.
   Shared fragments must still link without a new vertex varying. */
static GLuint map_program(const char *vertex,const char *fragment,bool unified){
    char v[65536],f[65536];assert(strlen(vertex)<sizeof v&&strlen(fragment)<sizeof f);
    strcpy(v,vertex);strcpy(f,fragment);
    if(unified)assert(patch_map_vertex(v,strlen(v),sizeof v)>0);
    assert(patch_map_fragment(f,strlen(f),sizeof f)>0);
    GLuint p=program(v,f);
    assert(lGetUniformLocation(p,"rakeMapSpace")>=0);
    return p;
}
static int64_t hover_test_state(void)
{
    return hover_running_state;
}

static float *hover_test_unproject(const void *client, float *point, float x, float y)
{
    assert(client == hover_mask.client);
    point[0] = x;
    point[1] = 0.0f;
    point[2] = y;
    return point;
}

static void hover_regression(void)
{
    enum { PACK_BUFFER = 0x88eb, PACK_BUFFER_BINDING = 0x88ed };
    const DK2ML_API *saved_api = api;
    DK2ML_API hover_api = {0};
    hover_api.GetGameState = hover_test_state;
    api = &hover_api;
    bool saved_enabled = enable_setting.value;
    GLuint texture, fb, pack_buffer;
    GLint read, draw, binding, original_pack;
    glGetIntegerv(L_READ_BINDING, &read);
    glGetIntegerv(L_DRAW_BINDING, &draw);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &binding);
    glGetIntegerv(PACK_BUFFER_BINDING, &original_pack);

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    GLint unpack_alignment;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const GLubyte mask[4] = {255, 0, 192, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, 0x8229, 2, 2, 0, GL_RED, GL_UNSIGNED_BYTE, mask);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);
    glBindTexture(GL_TEXTURE_2D, (GLuint)binding);
    lGenFramebuffers(1, &fb);
    lBindFramebuffer(L_DRAW, fb);
    lFramebufferTexture2D(L_DRAW, L_COLOR, GL_TEXTURE_2D, texture, 0);
    glDrawBuffer(L_COLOR);
    assert(lCheckFramebufferStatus(L_DRAW) == 0x8cd5);
    lBindFramebuffer(L_DRAW, (GLuint)draw);

    void (APIENTRY *gen_buffers)(GLsizei, GLuint *) = (void *)wglGetProcAddress("glGenBuffers");
    void (APIENTRY *delete_buffers)(GLsizei, const GLuint *) = (void *)wglGetProcAddress("glDeleteBuffers");
    void (APIENTRY *delete_framebuffers)(GLsizei, const GLuint *) = (void *)wglGetProcAddress("glDeleteFramebuffers");
    assert(gen_buffers && delete_buffers && delete_framebuffers);
    gen_buffers(1, &pack_buffer);
    lBindBuffer(PACK_BUFFER, pack_buffer);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 2);

    uint32_t input[4] = {0, 0, 17, 23};
    int32_t gui[0x180 / sizeof(int32_t)] = {0};
    int32_t *profile = &gui[0x17c / sizeof(int32_t)];
    float cursor[2] = {-4.0f, -4.0f};
    void *client = input, *input_ptr = input;
    hover_input = &input_ptr;
    hover_client = &client;
    hover_cursor = cursor;
    hover_unproject = hover_test_unproject;
    hover_ready = enable_setting.value = true;
    hover_mask.client = client;
    hover_mask.context = wglGetCurrentContext();
    hover_mask.framebuffer = fb;
    hover_mask.width = hover_mask.height = 2;
    hover_mask.map_width = hover_mask.map_height = 16;
    hover_mask.sampled_x = -1;

    DK2ML_Regs regs = {0};
    regs.rcx = (uintptr_t)gui;
    *profile = 4;
    assert(hover_render_pre(&regs, NULL) == DK2ML_CALL_ORIGINAL);
    assert(input[3] == 0 && input[2] == 17);
    hover_render_post(&regs, NULL);
    assert(input[3] == 23);
    assert(hover_tooltip_pre(&regs, NULL) == DK2ML_CALL_ORIGINAL);
    assert(input[3] == 0 && *profile == -1);
    hover_tooltip_post(&regs, NULL);
    assert(input[3] == 23 && *profile == 4);

    cursor[0] = 4.0f;
    hover_tooltip_pre(&regs, NULL);
    assert(input[3] == 23 && *profile == 4);
    hover_tooltip_post(&regs, NULL);
    /* The floor projects to a visible texel. The game's actual pick is
       over concealed geometry, as can happen with a tilted camera. */
    uintptr_t pick_stack[] = {native115_base + 0x144f27};
    uint32_t picked_entity[5] = {0, 0, 0, 0, 23};
    const float picked_world[] = {-4.0f, 2.0f, -4.0f};
    DK2ML_Regs pick = {0};
    pick.stack = pick_stack;
    pick.r9 = (uintptr_t)picked_world;
    pick.rax = (uintptr_t)picked_entity;
    assert(hover_pick_pre(&pick, NULL) == DK2ML_CALL_ORIGINAL);
    hover_pick_post(&pick, NULL);
    assert(hover_concealed(23) && !hover_concealed(24));
    hover_render_pre(&regs, NULL);
    assert(input[3] == 0);
    hover_render_post(&regs, NULL);
    hover_tooltip_pre(&regs, NULL);
    assert(input[3] == 0 && *profile == -1);
    hover_tooltip_post(&regs, NULL);
    assert(input[3] == 23 && *profile == 4);

    cursor[0] = -4.0f;
    cursor[1] = 4.0f;
    assert(!hover_concealed(23));
    cursor[0] = 4.0f;
    cursor[1] = -4.0f;
    pick_stack[0] = native115_base + 0x148a25;
    pick.rax = 0;
    hover_pick_pre(&pick, NULL);
    hover_pick_post(&pick, NULL);
    assert(hover_concealed(23));
    pick_stack[0] = native115_base + 0x144f27;
    hover_pick_pre(&pick, NULL);
    hover_pick_post(&pick, NULL);
    assert(!hover_concealed(23));
    cursor[0] = -4.0f;
    cursor[1] = -4.0f;
    enable_setting.value = false;
    assert(!hover_concealed(23));
    enable_setting.value = true;
    hover_reset(NULL, NULL);
    assert(!hover_concealed(23));

    GLint state;
    glGetIntegerv(L_READ_BINDING, &state);
    assert(state == read);
    glGetIntegerv(L_DRAW_BINDING, &state);
    assert(state == draw);
    glGetIntegerv(PACK_BUFFER_BINDING, &state);
    assert(state == (GLint)pack_buffer);
    glGetIntegerv(GL_PACK_SKIP_PIXELS, &state);
    assert(state == 2);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    lBindBuffer(PACK_BUFFER, (GLuint)original_pack);
    delete_buffers(1, &pack_buffer);
    delete_framebuffers(1, &fb);
    glDeleteTextures(1, &texture);
    hover_ready = false;
    hover_cursor = NULL;
    hover_client = hover_input = NULL;
    hover_unproject = NULL;
    enable_setting.value = saved_enabled;
    api = saved_api;
    assert(glGetError() == GL_NO_ERROR);
    puts("PASS world hover suppression: native picked surface, visible and partial coverage, preserved selection, tooltip and GL state");
}

/* Keep the pre-existing scene-copy fixture independent of the new shader
   links. Run these links after all legacy graphics checks. */
static void map_native_fixture_regression(void){
    static const struct {const char *vertex,*fragment;bool unified,optional;} pairs[]={
        {"fov-mask.vert","patched-0-fov_mask_falloff.frag",false,false},
        {"fov-mask.vert","patched-1-fov_mask_falloff.frag",false,false},
        {"path.vert","grenade-path.frag",false,false},
        {"unified.vert","patched-0-area_highlight.frag",true,false},
        {"unified.vert","area-ellipse.frag",true,false},
        {"suspicion-plain.vert","suspicion-plain.frag",true,true},
        {"suspicion-fog.vert","suspicion-fog.frag",true,true},
        {"batch-unified.vert","batch-unified.frag",true,false}
    };
    for(unsigned i=0;i<sizeof pairs/sizeof pairs[0];i++){
        char name[256],v[65536],f[65536];
        snprintf(name,sizeof name,"gl-fixtures/%s",pairs[i].vertex);
        FILE *vf=fopen(name,"rb");
        if(!vf&&pairs[i].optional)continue;
        assert(vf);
        size_t vn=fread(v,1,sizeof v-1,vf);v[vn]=0;fclose(vf);
        snprintf(name,sizeof name,"gl-fixtures/%s",pairs[i].fragment);
        FILE *ff=fopen(name,"rb");assert(ff);
        size_t fn=fread(f,1,sizeof f-1,ff);f[fn]=0;fclose(ff);
        map_program(v,f,pairs[i].unified);
    }
    puts("PASS native map-space shader pairs compile and link");
}
/* Preserve the assertion and report the exact existing rejection reason.
   Do not silently skip a failed MSAA scene-copy regression. */
static void require_surface_start(DK2ML_Regs *regs){
    int result=solid_pre(regs,NULL);
    if(result!=DK2ML_CALL_ORIGINAL||!regs->scratch[0]){
        GLint fb=0,viewport[4]={0};
        glGetIntegerv(L_DRAW_BINDING,&fb);glGetIntegerv(GL_VIEWPORT,viewport);
        printf("FAIL scene-copy initialization: reason=%d result=%d scratch=%llu observed=%d direct=%d enabled=%d broken=%d phase=%d samples=%d depth=%d stencil=%d format=0x%x fb=%d observed-fb=%d viewport=%d,%d,%d,%d ARB-sample-locations=%d checked=%d entry-error=0x%x allocation-error=0x%x copy-error=0x%x\n",
               live.failure,result,(unsigned long long)regs->scratch[0],live.observed,live.direct_mode,enable_setting.value,live.broken,live.phase,
               live.samples,live.depth,live.stencil,(unsigned)live.format,fb,live.observed_fb,viewport[0],viewport[1],viewport[2],viewport[3],
               live.sample_locations_supported,live.sample_locations_checked,(unsigned)live.entry_error,(unsigned)live.allocation_error,(unsigned)live.copy_error);
        if(live.failure==4&&live.sample_locations_supported){
            GLint programmed=0,grid=0;lGetFramebufferParameteriv(L_DRAW,0x9342,&programmed);lGetFramebufferParameteriv(L_DRAW,0x9343,&grid);
            printf("FAIL scene-copy sample locations: programmed=%d grid=%d GL-error=0x%x\n",programmed,grid,(unsigned)glGetError());
        }
    }
    assert(result==DK2ML_CALL_ORIGINAL&&regs->scratch[0]);
}
static bool recording;
static bool depth_scene;
static bool force_seen;
static float vertices[]={-1,-1,0,1,-1,0,-1,1,0,1,1,0};
static GLuint fog;
static const unsigned short indices[4]={0,1,2,3};
static GLuint mock_grenade_id;
static const unsigned char *mock_texture_get(void *device,unsigned handle){assert(device==render_device&&handle==123);return (const unsigned char*)&mock_grenade_id;}
static void probe_log(const char *fmt,...){(void)fmt;}
static void input(GLuint p,int inside,int seen,float alpha){
    if(force_seen)seen=1;
    lUniform1i(lGetUniformLocation(p,"ambient"),inside);lUniform1i(lGetUniformLocation(p,"seen"),seen);qUniform4f(lGetUniformLocation(p,"color"),.9f,.7f,.2f,alpha);
    unsigned char value=(unsigned char)(seen?255:0);glBindTexture(GL_TEXTURE_2D,fog);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RED,GL_UNSIGNED_BYTE,&value);
}
static uint64_t mock_draw_return;
static void draw(bool indexed,int instances){
    DK2ML_Regs r={0};uint64_t stack[6]={0};stack[0]=mock_draw_return;r.stack=stack;r.rcx=indexed;r.rdx=indexed?(uintptr_t)indices:0;r.r8=4;r.r9=5;stack[5]=(uint64_t)instances;
    if(recording){assert(draw_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);}
    if(indexed){if(instances>1)qDrawElementsInstanced(GL_TRIANGLE_STRIP,4,GL_UNSIGNED_SHORT,indices,instances);else glDrawElements(GL_TRIANGLE_STRIP,4,GL_UNSIGNED_SHORT,indices);}
    else {if(instances>1)qDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,instances);else glDrawArrays(GL_TRIANGLE_STRIP,0,4);}
    if(recording)draw_post(&r,NULL);
}
static GLuint mock_roof_program;
static unsigned mock_roof_calls;
static float mock_roof_step;
static int mock_roof_value=-1;
static void mock_roofs(bool floor,int selector,void *shader){
    assert((!floor||live.direct_mode)&&selector==2&&wall_replay);mock_roof_calls++;
    DK2ML_Regs nested={0};nested.rcx=1;nested.rdx=2;nested.r8=(uintptr_t)shader;roofs_pre(&nested,NULL);assert(!nested.scratch[0]);
    GLfloat matrix[12]={0};if(floor)matrix[3]=mock_roof_step*3;GLint model;memcpy(&model,(char*)shader+0x10,4);
    lUniformMatrix3x4fv(model,1,GL_FALSE,matrix);input(mock_roof_program,2,0,1);if(mock_roof_value>=0){unsigned char v=(unsigned char)mock_roof_value;glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RED,GL_UNSIGNED_BYTE,&v);}draw(false,1);
    input(mock_roof_program,2,1,1);draw(false,1);/* An overlapping explored roof must not erase the concealed one. */
    matrix[3]+=mock_roof_step;lUniformMatrix3x4fv(model,1,GL_FALSE,matrix);draw(false,1);roofs_post(&nested,NULL);
}
static void mock_map_roofs(bool floor,int selector,void *shader){
    assert(selector==2&&wall_replay&&live.direct_mode);
    mock_roof_calls++;
    GLfloat model[12]={0};model[7]=floor?0.f:1.f;
    GLint loc;memcpy(&loc,(const char*)shader+0x10,4);
    lUniformMatrix3x4fv(loc,1,GL_FALSE,model);
    input(mock_roof_program,2,0,1);draw(false,1);
}
static void map_camera(GLuint program,float tilt,bool perspective){
    /* Native row-vector convention, Y is vertical. The raised roof moves
       horizontally in the tilted screen view but not in map coordinates. */
    GLfloat view[16]={1,tilt,0,0, 0,0,1,0, 0,.25f,0,0, 0,0,0,1};
    GLfloat proj[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    if(perspective)proj[14]=.8f;
    lUniformMatrix4fv(lGetUniformLocation(program,"inViewMatrix"),1,GL_FALSE,view);
    lUniformMatrix4fv(lGetUniformLocation(program,"inProjMatrix"),1,GL_FALSE,proj);
}
static void map_regression(const char *roof_fragment,int width,int height,const DK2ML_API *test_api){
    assert(live_map_api_ready());
    const char *roof_vertex=
        "#version 140\n#extension GL_ARB_compatibility : enable\n"
        "#define highp\n#define mediump\n#define lowp\n" RAKE_UNIFORM_BLOCK
        "uniform mat3x4 inModelMatrix;uniform mat4 inViewMatrix,inProjMatrix;"
        "out vec4 pxMapTexCoords;\n"
        "void main(){vec4 wsPosition=vec4(gl_Vertex.x*.375-.375,inModelMatrix[1].w,gl_Vertex.y*.75,1);"
        "vec4 viewSpacePosition=wsPosition * inViewMatrix;"
        "pxMapTexCoords=vec4(wsPosition.xz * inMapSize.zw+.5,0,0);"
        "gl_Position = viewSpacePosition * inProjMatrix;}";
    char v[65536];strcpy(v,roof_vertex);assert(patch_map_vertex(v,strlen(v),sizeof v)>0);
    mock_roof_program=program(v,roof_fragment);
    GLint model=lGetUniformLocation(mock_roof_program,"inModelMatrix");
    assert(model>=0&&lGetUniformLocation(mock_roof_program,"rakeMapCapture")>=0);
    unsigned char shader[0x14]={0};memcpy(shader,&mock_roof_program,4);memcpy(shader+0x10,&model,4);
    const char *consumer_vertex=
        "#version 140\n#extension GL_ARB_compatibility : enable\n"
        "uniform mat4 inViewMatrix,inProjMatrix;uniform vec4 marker;"
        "void main(){vec4 ws=vec4(gl_Vertex.x*.9,marker.x,gl_Vertex.y*.9,1);gl_Position=ws * inViewMatrix * inProjMatrix;}";
    char consumer_fragment[65536]="#version 140\n#define highp\n#define mediump\n#define lowp\nout vec4 outFragColor0;void main(){outFragColor0=vec4(1);}";
    assert(patch_source(consumer_fragment,strlen(consumer_fragment),sizeof consumer_fragment,2)>0);
    GLuint consumer=map_program(consumer_vertex,consumer_fragment,false);
    const char *other_vertex="#version 140\n#extension GL_ARB_compatibility : enable\nvoid main(){gl_Position=gl_Vertex;}";
    GLuint other=map_program(other_vertex,consumer_fragment,false);
    /* Native area projection can differ from the rasterized proxy depth.
       Use the same guarded local coordinate expression as the actual shader,
       with a uniform X offset to isolate the two lookups. */
    char area_fragment[65536]=
        "#version 140\n#define highp\n#define mediump\n#define lowp\n" RAKE_UNIFORM_BLOCK
        "uniform vec2 projectedFloor;out vec4 outFragColor0;"
        "void main(){vec2 wsPlaneIntersection=projectedFloor;"
        "vec2 planeMapCoords = wsPlaneIntersection * inMapSize.zw + 0.5;"
        "outFragColor0=vec4(1);}";
    assert(patch_source(area_fragment,strlen(area_fragment),sizeof area_fragment,2)>0);
    GLuint projected_area=map_program(consumer_vertex,area_fragment,false);
    assert(lGetUniformLocation(projected_area,"projectedFloor")>=0);
    GLuint roof_block=lGetUniformBlockIndex(mock_roof_program,"uniforms");
    GLuint consumer_block=lGetUniformBlockIndex(consumer,"uniforms"),other_block=lGetUniformBlockIndex(other,"uniforms");
    GLuint projected_block=lGetUniformBlockIndex(projected_area,"uniforms");
    assert(roof_block!=0xffffffffu&&consumer_block!=0xffffffffu&&other_block!=0xffffffffu&&projected_block!=0xffffffffu);
    GLint block_size=0;lGetActiveUniformBlockiv(mock_roof_program,roof_block,0x8a40,&block_size);
    assert(block_size>=16);
    GLfloat *data=calloc(1,(size_t)block_size);assert(data);
    data[0]=data[1]=2.f;data[2]=data[3]=.5f;
    void (APIENTRY *gen)(GLsizei,GLuint*)=(void*)wglGetProcAddress("glGenBuffers");
    void (APIENTRY *upload)(GLenum,intptr_t,const void*,GLenum)=(void*)wglGetProcAddress("glBufferData");
    void (APIENTRY *bind_base)(GLenum,GLuint,GLuint)=(void*)wglGetProcAddress("glBindBufferBase");
    assert(gen&&upload&&bind_base);
    GLuint ubo;gen(1,&ubo);lBindBuffer(0x8a11,ubo);upload(0x8a11,block_size,data,0x88e4);free(data);
    bind_base(0x8a11,3,ubo);bind_base(0x8a11,4,ubo);
    lUniformBlockBinding(mock_roof_program,roof_block,3);
    lUniformBlockBinding(consumer,consumer_block,4);
    lUniformBlockBinding(other,other_block,4);
    lUniformBlockBinding(projected_area,projected_block,4);
    lBindBuffer(0x8a11,0);
    /* A singular camera must never be treated as a valid transform. */
    GLfloat zero[16]={0},identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},inverse[16];
    assert(!map_clip_inverse(zero,identity,inverse)&&map_clip_inverse(identity,identity,inverse));
    assert(!memcmp(identity,inverse,sizeof identity));

    api=test_api;enable_setting.value=true;performance.direct_roofs=true;
    separate_guarded_paths=true;wall_render_roofs=mock_map_roofs;force_seen=false;
    recording=true;glViewport(0,0,width,height);lBindFramebuffer(L_DRAW,0);lBindFramebuffer(L_READ,0);
    lActiveTexture(0x84c0);lBindSampler(0,0);
    glDepthRange(.2,.8);
    DK2ML_Regs solid={0},roof={0};roof.rcx=1;roof.rdx=2;roof.r8=(uintptr_t)shader;
    for(int variant=0;variant<3;variant++){
        float tilt=variant?.5f:0.f;
        bool perspective=variant==2;
        qUseProgram(mock_roof_program);map_camera(mock_roof_program,tilt,perspective);
        lUniformMatrix3x4fv(model,1,GL_FALSE,(const GLfloat[12]){0});
        lUniform1i(lGetUniformLocation(mock_roof_program,"inTex5"),0);
        glEnable(GL_SCISSOR_TEST);glScissor(0,0,1,1);
        glEnable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glEnable(GL_STENCIL_TEST);
        unsigned prior_calls=mock_roof_calls;
        assert(solid_pre(&solid,NULL)==DK2ML_CALL_ORIGINAL);
        roofs_pre(&roof,NULL);assert(roof.scratch[0]);roofs_post(&roof,NULL);solid_post(&solid,NULL);
        assert(wall_roofs.valid&&wall_roofs.map_mode&&wall_roofs.samples==0&&mock_roof_calls==prior_calls+2);
        assert(wall_roofs.width==FOM_MAP_SIZE&&wall_roofs.height==FOM_MAP_SIZE);
        assert(roof_direct_finish()&&live.map_ready&&live.copies==0&&live.map_binding==3);
        GLint restored[4],map_flag=-1,restored_fb;
        glGetIntegerv(GL_VIEWPORT,restored);glGetIntegerv(L_DRAW_BINDING,&restored_fb);
        lGetUniformiv(mock_roof_program,lGetUniformLocation(mock_roof_program,"rakeMapCapture"),&map_flag);
        assert(restored[0]==0&&restored[1]==0&&restored[2]==width&&restored[3]==height&&restored_fb==0&&map_flag==0);
        assert(glIsEnabled(GL_SCISSOR_TEST)&&glIsEnabled(GL_CULL_FACE)&&glIsEnabled(GL_DEPTH_TEST)&&glIsEnabled(GL_STENCIL_TEST));
        unsigned char hidden=0,seen=255;
        lBindFramebuffer(L_READ,wall_roofs.resolve);glReadBuffer(L_COLOR);
        glReadPixels(FOM_MAP_SIZE/4,FOM_MAP_SIZE/2,1,1,GL_RED,GL_UNSIGNED_BYTE,&hidden);
        glReadPixels(3*FOM_MAP_SIZE/4,FOM_MAP_SIZE/2,1,1,GL_RED,GL_UNSIGNED_BYTE,&seen);
        lBindFramebuffer(L_READ,0);assert(hidden>250&&seen<5);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);
        live_observe_ui();
        qUseProgram(consumer);map_camera(consumer,tilt,perspective);
        qUniform4f(lGetUniformLocation(consumer,"marker"),variant==2?.25f:0.f,0,0,0);
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        area_scope=1;draw(false,1);area_scope=0;
        unsigned char left[4],right[4];
        glReadPixels(width*3/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,left);
        glReadPixels(width*5/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,right);
        assert(left[0]<5&&right[0]>245&&live.map_rejected==0);
        GLint binding=-1,enabled=-1;
        lGetActiveUniformBlockiv(consumer,consumer_block,0x8a3f,&binding);
        lGetUniformiv(consumer,lGetUniformLocation(consumer,"rakeMapSpace"),&enabled);
        assert(binding==4&&enabled==0);
        /* A proxy drawn over a visible screen/geometry point must still
           conceal an undiscovered native floor projection, and vice versa. */
        qUseProgram(projected_area);map_camera(projected_area,tilt,perspective);
        qUniform4f(lGetUniformLocation(projected_area,"marker"),variant==2?.25f:0.f,0,0,0);
        GLint floor_loc=lGetUniformLocation(projected_area,"projectedFloor");
        for(int revealed=0;revealed<2;revealed++){
            lUniform2f(floor_loc,revealed?.5f:-.5f,0.f);
            glClear(GL_COLOR_BUFFER_BIT);area_scope=1;draw(false,1);area_scope=0;
            glReadPixels(width*3/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,left);
            glReadPixels(width*5/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,right);
            assert(revealed?(left[0]>245&&right[0]>245):(left[0]<5&&right[0]<5));
        }
        assert(live.map_rejected==0);
        if(variant==1){
            /* Tilt .5, clipZ=.25*y. The same screen pixel can hit a
               hidden or revealed surface depending on actual scene depth.
               The native Y=0 proxy deliberately says the opposite. */
            assert(area_depth_conversion((const GLfloat[4]){-5.32825184f,6.32825184f,-10.6565037f,11.6565037f}));
            assert(!area_depth_conversion((const GLfloat[4]){0,1,0,1}));
            GLuint depth=0,producer=0;GLint original_tex=0,old_unpack=0,active=0,prior_tex21=0,prior_sampler21=0;
            glGetIntegerv(0x84e0,&active);lActiveTexture(0x84c0+21);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&prior_tex21);lGetIntegeri_v(0x8919,21,&prior_sampler21);
            lActiveTexture((GLenum)active);glGetIntegerv(GL_TEXTURE_BINDING_2D,&original_tex);
            glGetIntegerv(0x88ef,&old_unpack);lBindBuffer(0x88ec,0);
            glGenTextures(1,&depth);glBindTexture(GL_TEXTURE_2D,depth);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            GLfloat *pixels=malloc((size_t)width*height*sizeof *pixels);assert(pixels);
            lGenFramebuffers(1,&producer);lBindFramebuffer(L_DRAW,producer);
            glTexImage2D(GL_TEXTURE_2D,0,0x822a,width,height,0,GL_RED,GL_FLOAT,NULL);
            lFramebufferTexture2D(L_DRAW,L_COLOR,GL_TEXTURE_2D,depth,0);glDrawBuffer(L_COLOR);
            assert(lCheckFramebufferStatus(L_DRAW)==0x8cd5);
            /* Feedback rejection is a resource guard, not an AA guard. */
            area_depth_reset();area_depth.producer=producer;
            assert(!area_depth_target_safe((GLint)producer,depth));
            lBindFramebuffer(L_DRAW,0);
            area_depth.context=live.context;area_depth.texture=depth;
            memcpy(area_depth.view,live.view,sizeof area_depth.view);
            area_depth.clip[0]=-1.f;area_depth.clip[1]=2.f;area_depth.ready=true;
            for(int hidden_surface=0;hidden_surface<2;hidden_surface++){
                float clip_z=hidden_surface?.25f:-.25f;
                for(size_t j=0;j<(size_t)width*height;j++)pixels[j]=1.f/(2.f-clip_z);
                glBindTexture(GL_TEXTURE_2D,depth);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_RED,GL_FLOAT,pixels);
                glBindTexture(GL_TEXTURE_2D,(GLuint)original_tex);
                lUniform2f(floor_loc,hidden_surface?.5f:-.5f,0.f);
                glClear(GL_COLOR_BUFFER_BIT);area_scope=1;draw(false,1);area_scope=0;
                glReadPixels(width*5/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,right);
                assert(hidden_surface?right[0]<5:right[0]>245);
                GLint flag=-1,tex21=-1,sampler21=-1,after_active=-1;
                lGetUniformiv(projected_area,lGetUniformLocation(projected_area,"rakeAreaDepthEnabled"),&flag);
                glGetIntegerv(0x84e0,&after_active);lActiveTexture(0x84c0+21);
                glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex21);lGetIntegeri_v(0x8919,21,&sampler21);
                lActiveTexture((GLenum)after_active);
                assert(flag==0&&tex21==prior_tex21&&sampler21==prior_sampler21&&after_active==active);
            }
            /* No blanket boundary expansion: a reconstructed surface on
               either side of the same straight map edge retains its own
               concealment, even for adjacent discovered surfaces. */
            void (APIENTRY *update)(GLenum,intptr_t,intptr_t,const void*)=(void*)wglGetProcAddress("glBufferSubData");
            assert(update);
            const GLfloat sizes[2][4]={{2.f,2.f,.5f,.5f},{32.f,20.f,1.f/32.f,1.f/20.f}};
            const float surface_x[]={-.04f,.04f,.066f};
            for(unsigned m=0;m<2;m++){
                lBindBuffer(0x8a11,ubo);update(0x8a11,0,16,sizes[m]);lBindBuffer(0x8a11,0);
                for(unsigned j=0;j<sizeof surface_x/sizeof surface_x[0];j++){
                    const GLfloat fixed_surface[16]={0,0,0,surface_x[j], 0,0,0,2.f, 0,0,0,0, 0,0,0,1};
                    LiveConsumer edge={0};
                    glClear(GL_COLOR_BUFFER_BIT);area_scope=1;
                    live_consumer_before(&edge,true);area_depth_before(&edge);
                    assert(edge.changed&&edge.map&&edge.area_depth);
                    lUniformMatrix4fv(lGetUniformLocation(projected_area,"rakeWorldFromClip"),1,GL_FALSE,fixed_surface);
                    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
                    area_depth_after(&edge);live_consumer_after(&edge);area_scope=0;
                    glReadPixels(width*5/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,right);
                    assert(j==0?right[0]<5:right[0]>245);
                }
            }
            lBindBuffer(0x8a11,ubo);update(0x8a11,0,16,sizes[0]);lBindBuffer(0x8a11,0);
            live_map_transforms_reset();
            puts("PASS grenade world-space edge: concealed and adjacent discovered surfaces without expansion on two map scales");
            area_depth_reset(); /* Missing producer must restore the plane fallback. */
            lUniform2f(floor_loc,.5f,0.f);glClear(GL_COLOR_BUFFER_BIT);
            area_scope=1;draw(false,1);area_scope=0;
            glReadPixels(width*5/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,right);assert(right[0]>245);
            free(pixels);lBindBuffer(0x88ec,(GLuint)old_unpack);
            void (APIENTRY *del)(GLsizei,const GLuint*)=(void*)wglGetProcAddress("glDeleteFramebuffers");
            assert(del);del(1,&producer);glDeleteTextures(1,&depth);
            assert(glGetError()==GL_NO_ERROR);
            puts("PASS actual grenade surface depth: concealed/revealed inverse projection, producer feedback guard, absent-depth fallback and restored texture/sampler state");
        }
        qUseProgram(consumer);
        /* Disabled or unscoped draws and unknown projections remain vanilla. */
        glClear(GL_COLOR_BUFFER_BIT);area_scope=1;enable_setting.value=false;draw(false,1);enable_setting.value=true;area_scope=0;
        glReadPixels(width*3/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,left);assert(left[0]>245);
        qUseProgram(other);glClear(GL_COLOR_BUFFER_BIT);area_scope=1;draw(false,1);area_scope=0;
        glReadPixels(width*3/8,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,left);assert(left[0]>245&&live.map_rejected==1);
        glDisable(GL_BLEND);assert(glGetError()==GL_NO_ERROR);
    }
    glDepthRange(0,1);wall_reset();live.ready=false;separate_guarded_paths=false;performance.direct_roofs=false;recording=false;api=NULL;
    puts("PASS map-space floor/roof union: top-down, tilted and projective raised overlays; native grenade floor projection, native depth range, no MSAA resolve, hidden/revealed pixels, shared-fragment fallback and restored GL state");
}
static int not_focused(void){return 0;}
static unsigned perf_result_reads;
static void (APIENTRY *real_perf_get)(GLuint,GLenum,uint64_t*);
static void APIENTRY perf_unavailable(GLuint q,GLenum name,GLint *value){(void)q;assert(name==0x8867);*value=0;}
static void APIENTRY perf_count_read(GLuint q,GLenum name,uint64_t *value){perf_result_reads++;real_perf_get(q,name,value);}
static void scene(GLuint p){
    glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glStencilMask(255);
    glClearColor(.1f,.2f,.3f,1);glClearStencil(0);glClearDepth(1);glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glEnable(GL_SCISSOR_TEST);
    for(int x=0;x<8;x++){
        for(int i=0;i<4;i++)vertices[i*3+2]=0;
        glScissor(x,0,1,4);input(p,2,0,1);
        if(x==1)input(p,0,0,1);if(x==2)input(p,2,1,1);
        if(x==3){glClearStencil(1);glClear(GL_STENCIL_BUFFER_BIT);glEnable(GL_STENCIL_TEST);glStencilFunc(GL_EQUAL,0,255);}
        if(x==4)input(p,2,0,-1);
        if(x==5){
            input(p,0,0,1);
            if(depth_scene){glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);for(int i=0;i<4;i++)vertices[i*3+2]=.5f;}
            draw(false,1);
            if(depth_scene){glClearDepth(.25);glClear(GL_DEPTH_BUFFER_BIT);glClearDepth(1);for(int i=0;i<4;i++)vertices[i*3+2]=0;}
            else {glClearStencil(1);glClear(GL_STENCIL_BUFFER_BIT);glEnable(GL_STENCIL_TEST);glStencilFunc(GL_EQUAL,0,255);}
            input(p,2,0,1);
        }
        if(x==7){
            glEnable(GL_STENCIL_TEST);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);glStencilFunc(GL_ALWAYS,3,255);input(p,0,0,1);draw(true,1);
            glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);glStencilFunc(GL_EQUAL,0,255);input(p,2,0,1);
        }
        draw((x&1)!=0,x==0?2:1);
        if(x==6){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);input(p,0,0,.5f);draw(true,2);glDisable(GL_BLEND);}
        glDisable(GL_STENCIL_TEST);glDisable(GL_DEPTH_TEST);glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
    }
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_SCISSOR_TEST);glScissor(0,0,1,4);input(p,2,0,1);for(int i=0;i<100;i++)draw(false,1);glDisable(GL_SCISSOR_TEST);
}
int main(int argc,char **argv){
    setvbuf(stdout,NULL,_IONBF,0);
    bool srgb=argc>1&&!strcmp(argv[1],"--srgb");bool msaa=srgb||(argc>1&&!strcmp(argv[1],"--msaa"));int width=msaa?3840:8,height=msaa?2160:4;
    WNDCLASSA wc={0};wc.style=CS_OWNDC;wc.lpfnWndProc=DefWindowProcA;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="Rake5000BackbufferProbeOffline";assert(RegisterClassA(&wc));
    HWND window=CreateWindowExA(0,wc.lpszClassName,"Offline backbuffer probe",WS_POPUP,0,0,16,16,NULL,NULL,wc.hInstance,NULL);assert(window);
    HDC dc=GetDC(window);PIXELFORMATDESCRIPTOR pf={0};pf.nSize=sizeof pf;pf.nVersion=1;pf.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pf.iPixelType=PFD_TYPE_RGBA;pf.cColorBits=32;pf.cStencilBits=8;
    int format=0,total=DescribePixelFormat(dc,1,sizeof pf,&pf);
    for(int i=1;i<=total;i++){PIXELFORMATDESCRIPTOR candidate;DescribePixelFormat(dc,i,sizeof candidate,&candidate);if((candidate.dwFlags&(PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL))==(PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL)&&candidate.iPixelType==PFD_TYPE_RGBA&&candidate.cColorBits==32&&candidate.cDepthBits==0&&candidate.cStencilBits==8){format=i;pf=candidate;break;}}
    assert(format&&SetPixelFormat(dc,format,&pf));HGLRC ctx=wglCreateContext(dc);assert(ctx&&wglMakeCurrent(dc,ctx));
    if(msaa){
        BOOL (WINAPI *choose)(HDC,const int*,const FLOAT*,UINT,int*,UINT*)=(void*)wglGetProcAddress("wglChoosePixelFormatARB");assert(choose);
        /* WGL matches minimum channel sizes; asking for 32 color bits alone
           can select a format the historical scene-copy fixture cannot mirror.
           Ask for RGB8 + alpha8 explicitly, and verify exact channel sizes. */
        BOOL (WINAPI *query)(HDC,int,int,UINT,const int*,int*)=(void*)wglGetProcAddress("wglGetPixelFormatAttribivARB");assert(query);
        const int attributes[]={0x2001,1,0x2010,1,0x2011,1,0x2013,0x202b,
            0x2014,24,0x2015,8,0x2017,8,0x2019,8,0x201b,8,
            0x2022,24,0x2023,8,0x2041,1,0x2042,4,0x20a9,srgb?1:0,0};
        int candidates[256],chosen=0;UINT count=0;
        assert(choose(dc,attributes,NULL,256,candidates,&count)&&count);
        const int channels[]={0x2015,0x2017,0x2019,0x201b,0x2022,0x2023,0x2042,0x20a9};
        for(UINT i=0;i<count&&i<256;i++){
            int values[8]={0};
            if(!query(dc,candidates[i],0,8,channels,values))continue;
            if(values[0]==8&&values[1]==8&&values[2]==8&&values[3]==8&&
               values[4]==24&&values[5]==8&&values[6]==4&&(!srgb||values[7])){
                chosen=candidates[i];break;
            }
        }
        if(!chosen)printf("FAIL no exact RGBA8/depth24/stencil8/MSAA4 WGL format among %u candidates (sRGB requested=%d)\n",count,srgb);
        assert(chosen);
        HWND old_window=window;HDC old_dc=dc;HGLRC old_ctx=ctx;
        window=CreateWindowExA(0,wc.lpszClassName,"Offline 4K MSAA backbuffer probe",WS_POPUP,0,0,width,height,NULL,NULL,wc.hInstance,NULL);assert(window);dc=GetDC(window);
        assert(DescribePixelFormat(dc,chosen,sizeof pf,&pf)&&SetPixelFormat(dc,chosen,&pf));ctx=wglCreateContext(dc);assert(ctx&&wglMakeCurrent(dc,ctx));
        wglDeleteContext(old_ctx);ReleaseDC(old_window,old_dc);DestroyWindow(old_window);
    }
    assert(live_load());GLint actual_samples;glGetIntegerv(0x80a9,&actual_samples);assert(actual_samples==(msaa?4:0));
    GLint red=0,green=0,blue=0,alpha=0;
    glGetIntegerv(GL_RED_BITS,&red);glGetIntegerv(GL_GREEN_BITS,&green);glGetIntegerv(GL_BLUE_BITS,&blue);glGetIntegerv(GL_ALPHA_BITS,&alpha);
    printf("Actual backbuffer channel bits: R=%d G=%d B=%d A=%d (WGL descriptor %u/%u/%u/%u)\n",
           red,green,blue,alpha,pf.cRedBits,pf.cGreenBits,pf.cBlueBits,pf.cAlphaBits);
    if(msaa)assert(red==8&&green==8&&blue==8&&alpha==8);
    printf("Real %dx%d window backbuffer, samples=%d depth=%u stencil=%u, hidden context: %s\n",width,height,actual_samples,pf.cDepthBits,pf.cStencilBits,glGetString(GL_VERSION));
#define LOAD(name) q##name=(void*)wglGetProcAddress("gl" #name);assert(q##name)
    LOAD(CreateShader);LOAD(ShaderSource);LOAD(CompileShader);LOAD(GetShaderiv);LOAD(GetShaderInfoLog);LOAD(CreateProgram);LOAD(AttachShader);LOAD(BindFragDataLocation);LOAD(LinkProgram);LOAD(GetProgramiv);LOAD(GetProgramInfoLog);LOAD(UseProgram);LOAD(Uniform4f);LOAD(GetMultisamplefv);LOAD(DrawElementsInstanced);LOAD(DrawArraysInstanced);LOAD(GenSamplers);LOAD(SamplerParameteri);
    const char *fixtures[]={"gl-fixtures/patched-1-unified.frag","gl-fixtures/patched-0-fov_mask_falloff.frag","gl-fixtures/patched-1-fov_mask_falloff.frag","gl-fixtures/fov-mask.vert"};
    for(int i=0;i<4;i++){char source[65536];FILE *f=fopen(fixtures[i],"rb");assert(f);size_t n=fread(source,1,sizeof source-1,f);source[n]=0;fclose(f);compile(i==3?0x8b31:0x8b30,source);}puts("PASS actual GIB branch shader and actual original/GIB FOV shaders compile on driver");
    char path_vertex[65536],path_fragment[65536],area_vertex[65536],area_fragment[65536];const char *more[]={"path.vert","grenade-path.frag","unified.vert","patched-0-area_highlight.frag"};char *buffers[]={path_vertex,path_fragment,area_vertex,area_fragment};
    for(int i=0;i<4;i++){char name[200];snprintf(name,sizeof name,"gl-fixtures/%s",more[i]);FILE *f=fopen(name,"rb");assert(f);size_t n=fread(buffers[i],1,65535,f);buffers[i][n]=0;fclose(f);}
    program(path_vertex,path_fragment);program(area_vertex,area_fragment);FILE *ellipse=fopen("gl-fixtures/area-ellipse.frag","rb");assert(ellipse);size_t en=fread(area_fragment,1,65535,ellipse);area_fragment[en]=0;fclose(ellipse);program(area_vertex,area_fragment);
    puts("PASS actual grenade path and circular/elliptical area shader pairs compile and link without vertex modifications");
    const char *sus_variants[]={"plain","fog"};
    for(int i=0;i<2;i++){
        char name[200],sv[65536],sf[65536];snprintf(name,sizeof name,"gl-fixtures/suspicion-%s.vert",sus_variants[i]);FILE *vf=fopen(name,"rb");
        if(!vf){puts("NOTE native suspicion shader fixture unavailable");break;}
        size_t vn=fread(sv,1,sizeof sv-1,vf);sv[vn]=0;fclose(vf);
        snprintf(name,sizeof name,"gl-fixtures/suspicion-%s.frag",sus_variants[i]);FILE *ff=fopen(name,"rb");assert(ff);
        size_t fn=fread(sf,1,sizeof sf-1,ff);sf[fn]=0;fclose(ff);
        program(sv,sf);printf("PASS actual suspicion shader pair (%s) compiles and links\n",sus_variants[i]);
    }
    {
        char bv[65536],bf[65536];FILE *v=fopen("gl-fixtures/batch-unified.vert","rb"),*f=fopen("gl-fixtures/batch-unified.frag","rb");assert(v&&f);
        size_t vn=fread(bv,1,sizeof bv-1,v),fn=fread(bf,1,sizeof bf-1,f);bv[vn]=0;bf[fn]=0;fclose(v);fclose(f);
        GLuint bp=program(bv,bf);assert(lGetUniformLocation(bp,"rakeBatchSuspicion")>=0);
        f=fopen("gl-fixtures/batch-unified-unrelated.frag","rb");assert(f);fn=fread(bf,1,sizeof bf-1,f);bf[fn]=0;fclose(f);compile(0x8b30,bf);
        puts("PASS real unified batch variant compiles and links; unrelated lit variant compiles");
    }
    const char *vertex="#version 140\n#extension GL_ARB_compatibility : enable\nout vec4 pxMapTexCoords;void main(){gl_Position=gl_Vertex;pxMapTexCoords=vec4(.5);}";
    const char *fragment="#version 140\n#define FOG_OF_WAR\n#define LIGHTING_ENABLED\nuniform int ambient;uniform int seen;uniform vec4 color;uniform sampler2D inTex5;in vec4 pxMapTexCoords;out vec4 outFragColor0;\n#define inAmbientColorIdx ambient\nvec4 doFogOfWar(vec4 c,sampler2D t,vec4 uv,vec3 fog){return vec4(mix(fog,c.rgb,float(seen)),c.a);}\nvoid main(){vec4 diffuseColor=color;if(color.a<0.0)discard;vec4 fogged_color;if(inAmbientColorIdx == 0){fogged_color=doFogOfWar(diffuseColor,inTex5,pxMapTexCoords,vec3(.5));}else{fogged_color = doFogOfWar(diffuseColor, inTex5, pxMapTexCoords, vec3(0.0, 0.0, 0.0));}diffuseColor=fogged_color;outFragColor0 = diffuseColor;}";
    GLuint plain=program(vertex,fragment);char patched[65536];strcpy(patched,fragment);assert(patch_source(patched,strlen(patched),sizeof patched,3)>0);GLuint p=program(vertex,patched);
    glGenTextures(1,&fog);glBindTexture(GL_TEXTURE_2D,fog);unsigned char zero=0;glTexImage2D(GL_TEXTURE_2D,0,0x8229,1,1,0,GL_RED,GL_UNSIGNED_BYTE,&zero);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glEnableClientState(GL_VERTEX_ARRAY);glVertexPointer(3,GL_FLOAT,0,vertices);glViewport(0,0,width,height);depth_scene=msaa;if(srgb)glEnable(0x8db9);

    enable_setting.value=true;
    size_t pixels=(size_t)width*height;
    unsigned char *reference=malloc(pixels*4),*actual=malloc(pixels*4),*reference_stencil=malloc(pixels),*actual_stencil=malloc(pixels);
    float *reference_depth=malloc(pixels*4),*actual_depth=malloc(pixels*4);assert(reference&&actual&&reference_stencil&&actual_stencil&&reference_depth&&actual_depth);
    qUseProgram(plain);recording=false;scene(plain);
    /* A normal transparent object pass, after unrelated scene work. */
    glEnable(GL_SCISSOR_TEST);glScissor(6,0,1,4);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);input(plain,0,0,.5f);draw(true,1);glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,reference);glReadPixels(0,0,width,height,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,reference_stencil);if(msaa)glReadPixels(0,0,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,reference_depth);
    qUseProgram(p);live_observe();if(srgb){GLint enc,buf,cap;glGetIntegerv(GL_DRAW_BUFFER,&buf);glGetIntegerv(0x8dba,&cap);lGetFramebufferAttachmentParameteriv(L_DRAW,GL_BACK_LEFT,0x8210,&enc);printf("sRGB source: draw=0x%x encoding=0x%x capable=%d enabled=%d\n",buf,enc,cap,glIsEnabled(0x8db9));}
    DK2ML_Regs solid={0};require_surface_start(&solid);recording=true;scene(p);solid_post(&solid,NULL);assert(!live.phase&&live.valid);
    DK2ML_Regs blend={0},batch={0};assert(blend_pre(&blend,NULL)==DK2ML_CALL_ORIGINAL);assert(batch_pre(&batch,NULL)==DK2ML_CALL_ORIGINAL&&batch.scratch[0]);
    glEnable(GL_SCISSOR_TEST);glScissor(6,0,1,4);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);input(p,0,0,.5f);draw(true,1);glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);
    batch_post(&batch,NULL);blend_post(&blend,NULL);assert(live_finish());
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,actual);glReadPixels(0,0,width,height,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,actual_stencil);if(msaa)glReadPixels(0,0,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,actual_depth);
    if(memcmp(reference,actual,pixels*4)){unsigned errors=0;for(size_t i=0;i<pixels*4;i++)if(reference[i]!=actual[i]){if(errors<8)printf("colour mismatch %zu: %u vs %u\n",i,reference[i],actual[i]);errors++;}printf("colour mismatches=%u format=0x%x\n",errors,live.format);}
    assert(!memcmp(reference,actual,pixels*4));assert(!memcmp(reference_stencil,actual_stencil,pixels));if(msaa)assert(!memcmp(reference_depth,actual_depth,pixels*4));
    assert(location_queries==1&&location_hits>=111);unsigned prior_queries=location_queries;assert(live_location(p,U_TRAJECTORY)==-1&&live_location(p,U_TRAJECTORY)==-1&&location_queries==prior_queries+1);puts("PASS per-frame location cache: 112 coverage draws require one driver uniform lookup; negative locations cached too");
    assert(live.copy_errors==0&&live.allocation_errors==0&&live.unexpected==0&&live.phases==2&&live.copies==(msaa?5u:4u));
    unsigned char mask[32];GLint read;glGetIntegerv(L_READ_BINDING,&read);lBindFramebuffer(L_READ,live.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,mask);lBindFramebuffer(L_READ,(GLuint)read);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++){int value=mask[y*8+x];if(x==0||x==7)assert(value==255);else if(x==6)assert(value>=30&&value<=33);else assert(value==0);}
    printf("PASS simultaneous live coverage: %u normal GIB draws, %u phases, %u GPU copies; no per-object replay/readback; original full-frame colour/depth/stencil byte-identical (format 0x%x)\n",live.draws,live.phases,live.copies,live.format);
    /* Native FOV consumer: a GPU sample from the resolved mask. */
    char fov[8192]="#version 140\nout vec4 outFragColor0;void main(){outFragColor0=vec4(.1,.6,.9,1);}";assert(patch_source(fov,strlen(fov),sizeof fov,1)>0);GLuint fov_program=program(vertex,fov);qUseProgram(fov_program);
    GLuint inherited_sampler,inherited_texture;qGenSamplers(1,&inherited_sampler);qSamplerParameteri(inherited_sampler,GL_TEXTURE_MIN_FILTER,GL_LINEAR);qSamplerParameteri(inherited_sampler,GL_TEXTURE_MAG_FILTER,GL_LINEAR);lBindSampler(23,inherited_sampler);lActiveTexture(0x84c0+23);glGenTextures(1,&inherited_texture);glBindTexture(GL_TEXTURE_2D,inherited_texture);lActiveTexture(0x84c0+3);
    glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);glViewport(0,0,width,height);fov_scope=1;
    draw(false,1);fov_scope=0;unsigned char output[128];glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
    GLint sampler,active,bound;lGetIntegeri_v(0x8919,23,&sampler);glGetIntegerv(0x84e0,&active);assert((GLuint)sampler==inherited_sampler&&active==0x84c0+3);lActiveTexture(0x84c0+23);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);assert((GLuint)bound==inherited_texture);lActiveTexture(0x84c0+3);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++){float expected=.9f*(1.f-(float)mask[y*8+x]/255.f);if(srgb&&(live.format==0x8c43||live.format==0x8c41))expected=expected<=.0031308f?12.92f*expected:1.055f*powf(expected,1.f/2.4f)-.055f;assert(fabsf(output[(y*8+x)*4+2]-expected*255.f)<3);}
    /* Area shader preserves the user's colours; only its alpha is masked. */
    unsigned copies_before_grenades=live.copies;
    char area_source[8192]="#version 140\nuniform vec4 tint;out vec4 outFragColor0;void main(){outFragColor0=tint;}";assert(patch_source(area_source,strlen(area_source),sizeof area_source,2)>0);GLuint area_program=program(vertex,area_source);qUseProgram(area_program);
    const GLfloat colours[3][3]={{1,.1f,.1f},{1,1,.1f},{.1f,.5f,1}};
    for(int colour=0;colour<3;colour++){
        qUniform4f(lGetUniformLocation(area_program,"tint"),colours[colour][0],colours[colour][1],colours[colour][2],1);glClear(GL_COLOR_BUFFER_BIT);DK2ML_Regs a={0};areas_pre(&a,NULL);draw(false,1);areas_post(&a,NULL);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
        for(int y=0;y<4;y++)for(int x=0;x<8;x++)for(int c=0;c<3;c++){float e=colours[colour][c]*(1.f-mask[y*8+x]/255.f);if(srgb&&(live.format==0x8c43||live.format==0x8c41))e=e<=.0031308f?12.92f*e:1.055f*powf(e,1.f/2.4f)-.055f;assert(fabsf(output[(y*8+x)*4+c]-e*255.f)<3);}
    }
    /* Suspicion draws must consume the mask only in the dedicated scope and
       only while enabled. Use the same pixel oracle as area/FOV tests. */
    char sus_source[8192]="#version 140\nout vec4 outFragColor0;void main(){outFragColor0=vec4(1,1,1,1);}";
    assert(patch_source(sus_source,strlen(sus_source),sizeof sus_source,5)>0);
    GLuint sus_program=program(vertex,sus_source);qUseProgram(sus_program);
    for(int active_scope=0;active_scope<2;active_scope++){
        for(int enabled=0;enabled<2;enabled++){
            enable_setting.value=enabled!=0;glClear(GL_COLOR_BUFFER_BIT);DK2ML_Regs s={0};
            if(active_scope)suspicion_pre(&s,NULL);
            draw(false,1);
            if(active_scope)suspicion_post(&s,NULL);
            assert(!suspicion_scope);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
            for(int i=0;i<32;i++){
                float e=active_scope&&enabled?1.f-mask[i]/255.f:1.f;
                if(srgb&&(live.format==0x8c43||live.format==0x8c41))e=e<=.0031308f?12.92f*e:1.055f*powf(e,1.f/2.4f)-.055f;
                assert(fabsf(output[i*4]-e*255.f)<3);
            }
        }
    }
    enable_setting.value=true;
    puts("PASS suspicion zone GPU masking, scope isolation and disabled rendering");
    /* Same shared path program: texture identity selects throws, not walking. */
    lActiveTexture(0x84c0);GLuint grenade;glGenTextures(1,&grenade);glBindTexture(GL_TEXTURE_2D,grenade);unsigned char white[4]={255,255,255,255};glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);grenade_texture=grenade;
    unsigned char fake_renderer[0x8dc]={0};void *fake_table[6]={0};fake_table[5]=(void*)mock_texture_get;void **fake_device=fake_table;render_device=&fake_device;grenade_texture_offset=0x8d8;unsigned fake_handle=123;memcpy(fake_renderer+0x8d8,&fake_handle,4);mock_grenade_id=grenade;DK2ML_Regs paths={0};paths.rcx=(uintptr_t)fake_renderer;grenade_texture=0;paths_pre(&paths,NULL);assert(grenade_texture==grenade&&fov_scope==1);paths_post(&paths,NULL);assert(!grenade_texture&&!fov_scope);grenade_texture=grenade;
    const char *throw_vertex="#version 140\n#extension GL_ARB_compatibility : enable\nuniform vec4 lineColor;out vec2 pxTexCoord1;out vec4 pxColor;void main(){gl_Position=gl_Vertex;pxTexCoord1=gl_Vertex.xy*.5+.5;pxColor=lineColor;}";
    GLuint throw_program=program(throw_vertex,path_fragment);qUseProgram(throw_program);qUniform4f(lGetUniformLocation(throw_program,"lineColor"),.9f,.7f,.2f,1);glBindTexture(GL_TEXTURE_2D,grenade);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++){float e=.9f*(1.f-mask[y*8+x]/255.f);if(srgb&&(live.format==0x8c43||live.format==0x8c41))e=e<=.0031308f?12.92f*e:1.055f*powf(e,1.f/2.4f)-.055f;assert(fabsf(output[(y*8+x)*4]-e*255.f)<3);}
    GLuint walking_texture;glGenTextures(1,&walking_texture);glBindTexture(GL_TEXTURE_2D,walking_texture);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);float walking=.9f;if(srgb&&(live.format==0x8c43||live.format==0x8c41))walking=1.055f*powf(walking,1.f/2.4f)-.055f;for(int i=0;i<32;i++)assert(fabsf(output[i*4]-walking*255.f)<3);
    /* 113/114 use both the inlined native return address and texture identity.
       Matching texture alone must not mask other draws in RenderSceneUI. */
    inlined_paths=true;trajectory_return=0x12345678;
    for(int matching=0;matching<2;matching++){
        mock_draw_return=matching?trajectory_return:trajectory_return+1;
        glBindTexture(GL_TEXTURE_2D,grenade);glClear(GL_COLOR_BUFFER_BIT);
        fov_scope=1;draw(false,1);fov_scope=0;
        glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
        for(int i=0;i<32;i++){
            float e=.9f*(matching?1.f-mask[i]/255.f:1.f);
            if(srgb&&(live.format==0x8c43||live.format==0x8c41))e=e<=.0031308f?12.92f*e:1.055f*powf(e,1.f/2.4f)-.055f;
            assert(fabsf(output[i*4]-e*255.f)<3);
        }
    }
    glBindTexture(GL_TEXTURE_2D,walking_texture);glClear(GL_COLOR_BUFFER_BIT);
    fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
    for(int i=0;i<32;i++)assert(fabsf(output[i*4]-walking*255.f)<3);
    inlined_paths=false;mock_draw_return=0;trajectory_return=0;
    puts("PASS inlined path discrimination: native caller AND texture required; unrelated draws remain unmasked");
    /* The current build routes through ActualDrawCall. Carry caller identity
       from DrawVertexArray, and exercise both positive and negative GPU cases. */
    separate_guarded_paths=true;trajectory_return=0x12345678;
    for(int matching=0;matching<2;matching++){
        for(int correct_texture=0;correct_texture<2;correct_texture++){
            DK2ML_Regs wrapper={0};uint64_t stack[1]={matching?trajectory_return:trajectory_return+1};wrapper.stack=stack;
            glBindTexture(GL_TEXTURE_2D,correct_texture?grenade:walking_texture);glClear(GL_COLOR_BUFFER_BIT);
            fov_scope=1;trajectory_pre(&wrapper,NULL);draw(false,1);trajectory_post(&wrapper,NULL);fov_scope=0;
            assert(!trajectory_caller);
            glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
            for(int i=0;i<32;i++){
                float e=.9f*(matching&&correct_texture?1.f-mask[i]/255.f:1.f);
                if(srgb&&(live.format==0x8c43||live.format==0x8c41))e=e<=.0031308f?12.92f*e:1.055f*powf(e,1.f/2.4f)-.055f;
                assert(fabsf(output[i*4]-e*255.f)<3);
            }
        }
    }
    separate_guarded_paths=false;trajectory_return=0;
    puts("PASS separated path discrimination: wrapper caller AND texture required at ActualDrawCall");
    /* 115 direct GL dispatch: the actual shader/texture/caller combination
       selects a path, while a wrapper's nested GL callback is a no-op. */
    modern_115=true;native115_base=0x140000000ull;
    for(int matching=0;matching<2;matching++){
        for(int correct_texture=0;correct_texture<2;correct_texture++){
            DK2ML_Regs direct={0};uint64_t stack[1]={native115_base+(matching?0x18bc5b:0x18bc5c)};direct.stack=stack;
            glBindTexture(GL_TEXTURE_2D,correct_texture?grenade:walking_texture);glClear(GL_COLOR_BUFFER_BIT);
            fov_scope=1;assert(modern_direct_pre(&direct,NULL)==DK2ML_CALL_ORIGINAL);
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);modern_direct_post(&direct,NULL);fov_scope=0;
            assert(!call_depth);
            glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
            for(int i=0;i<32;i++){
                float e=.9f*(matching&&correct_texture?1.f-mask[i]/255.f:1.f);
                if(srgb&&(live.format==0x8c43||live.format==0x8c41))e=e<=.0031308f?12.92f*e:1.055f*powf(e,1.f/2.4f)-.055f;
                assert(fabsf(output[i*4]-e*255.f)<3);
            }
        }
    }
    {
        DK2ML_Regs direct={0};uint64_t stack[1]={native115_base+0x18bc5b};direct.stack=stack;
        modern_wrapper_depth=1;fov_scope=1;
        assert(modern_direct_pre(&direct,NULL)==DK2ML_CALL_ORIGINAL&&!direct.scratch[0]);
        modern_direct_post(&direct,NULL);assert(modern_wrapper_depth==1&&!call_depth);
        modern_wrapper_depth=0;fov_scope=0;
    }
    modern_115=false;native115_base=0;
    puts("PASS 115 direct GL path discrimination and nested wrapper suppression");
    enable_setting.value=false;glBindTexture(GL_TEXTURE_2D,grenade);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);for(int i=0;i<32;i++)assert(fabsf(output[i*4]-walking*255.f)<3);
    qUseProgram(area_program);qUniform4f(lGetUniformLocation(area_program,"tint"),.9f,.1f,.1f,1);glClear(GL_COLOR_BUFFER_BIT);area_scope=1;draw(false,1);area_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);for(int i=0;i<32;i++)assert(fabsf(output[i*4]-walking*255.f)<3);
    assert(live.copies==copies_before_grenades);enable_setting.value=true;grenade_texture=0;qUseProgram(fov_program);
    puts("PASS red/yellow/blue area alpha, grenade-texture throw path, exterior retention and unchanged walking paths; shared capture/copy count retained");
    /* Official-helper supplement bracket, with a mock native roof iterator.
       Its raised footprint covers x=1,y=1; x=2,y=1 is explored. */
    const char *roof_vertex="#version 140\n#extension GL_ARB_compatibility : enable\nuniform mat3x4 inModelMatrix;uniform vec4 rect;out vec4 pxMapTexCoords;void main(){gl_Position=vec4(gl_Vertex.xy*rect.zw+rect.xy+vec2(inModelMatrix[0].w,0),0,1);pxMapTexCoords=vec4(.5);}";
    mock_roof_program=program(roof_vertex,patched);qUseProgram(mock_roof_program);mock_roof_step=2.f/width;qUniform4f(lGetUniformLocation(mock_roof_program,"rect"),3.f/width-1,3.f/height-1,1.f/width,1.f/height);GLint model=lGetUniformLocation(mock_roof_program,"inModelMatrix");assert(model>=0);
    GLfloat original_matrix[12]={1,2,3,.75f,4,5,6,7,8,9,10,11},restored_matrix[12];lUniformMatrix3x4fv(model,1,GL_FALSE,original_matrix);
    unsigned char shader_record[0x14]={0};memcpy(shader_record,&mock_roof_program,4);memcpy(shader_record+0x10,&model,4);wall_render_roofs=mock_roofs;
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,reference);glReadPixels(0,0,width,height,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,reference_stencil);if(msaa)glReadPixels(0,0,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,reference_depth);
    assert(live_phase_begin(false));glEnable(GL_DEPTH_TEST);glEnable(GL_STENCIL_TEST);glEnable(GL_SCISSOR_TEST);glScissor(0,0,width,height);
    DK2ML_Regs roof_regs={0};roof_regs.rcx=1;roof_regs.rdx=2;roof_regs.r8=(uintptr_t)shader_record;roofs_pre(&roof_regs,NULL);assert(roof_regs.scratch[0]);roofs_post(&roof_regs,NULL);
    assert(wall_roofs.valid&&!wall_replay&&mock_roof_calls==1);assert(glIsEnabled(GL_DEPTH_TEST)&&glIsEnabled(GL_STENCIL_TEST)&&glIsEnabled(GL_SCISSOR_TEST));
    lGetUniformfv(mock_roof_program,model,restored_matrix);assert(!memcmp(original_matrix,restored_matrix,sizeof original_matrix));
    glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);live_phase_end();assert(live_finish());wall_finish();assert(live_wall_ready);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,actual);glReadPixels(0,0,width,height,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,actual_stencil);if(msaa)glReadPixels(0,0,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,actual_depth);
    assert(!memcmp(reference,actual,pixels*4)&&!memcmp(reference_stencil,actual_stencil,pixels));if(msaa)assert(!memcmp(reference_depth,actual_depth,pixels*4));
    unsigned char wall_pixels[32];lBindFramebuffer(L_READ,wall_roofs.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,wall_pixels);lBindFramebuffer(L_READ,(GLuint)read);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++)assert(wall_pixels[y*8+x]==(x==1&&y==1?255:0));
    /* Fast/legacy parity, including the soft exploration boundary. */
    const int fog_values[]={0,32,64,76,128,255};
    for(unsigned v=0;v<sizeof fog_values/sizeof fog_values[0];v++){
        unsigned char variants[2][32];mock_roof_value=fog_values[v];
        for(int fast=0;fast<2;fast++){
            performance.fast_roof=fast!=0;wall_roofs.attempted=false;qUseProgram(mock_roof_program);assert(live_phase_begin(false));wall_capture(shader_record);assert(wall_roofs.valid&&wall_roofs.fast_used==(fast!=0));live_phase_end();assert(live_finish());wall_finish();
            lBindFramebuffer(L_READ,wall_roofs.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,variants[fast]);lBindFramebuffer(L_READ,(GLuint)read);
            GLint reset_fast=-1;lGetUniformiv(mock_roof_program,lGetUniformLocation(mock_roof_program,"rakeRoofOnly"),&reset_fast);assert(reset_fast==0);
        }
        assert(!memcmp(variants[0],variants[1],32));
    }
    mock_roof_value=-1;performance.fast_roof=true;wall_roofs.attempted=false;qUseProgram(mock_roof_program);assert(live_phase_begin(false));wall_capture(shader_record);live_phase_end();assert(live_finish());wall_finish();
    puts("PASS fast roof/legacy mask byte parity at six exploration values, same MSAA edges and union; original shader uniform restored");
    lActiveTexture(0x84c0+22);glBindTexture(GL_TEXTURE_2D,inherited_texture);lBindSampler(22,inherited_sampler);lActiveTexture(0x84c0+3);
    qUseProgram(area_program);qUniform4f(lGetUniformLocation(area_program,"tint"),.9f,.1f,.1f,1);glClear(GL_COLOR_BUFFER_BIT);area_scope=1;draw(false,1);area_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(output[(1*8+1)*4]==0&&output[(1*8+2)*4]>200);
    lGetIntegeri_v(0x8919,22,&sampler);assert((GLuint)sampler==inherited_sampler);lActiveTexture(0x84c0+22);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);assert((GLuint)bound==inherited_texture);lActiveTexture(0x84c0+3);
    qUseProgram(throw_program);grenade_texture=grenade;lActiveTexture(0x84c0);glBindTexture(GL_TEXTURE_2D,grenade);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(output[(1*8+1)*4]==0&&output[(1*8+2)*4]>200);grenade_texture=0;
    qUseProgram(fov_program);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(output[(1*8+1)*4+2]>200);
    assert(glGetError()==GL_NO_ERROR);puts("PASS roof-only supplement: normal full-frame colour/depth/stencil and model uniform unchanged; recursion guarded; concealed roof union, explored/outdoor retention, area/throw only, FOV unchanged, unit22 restored");
    CreateDirectoryW(L"offline-wall-probe",NULL);DK2ML_API probe_api={0};probe_api.Log=probe_log;api=&probe_api;
    glPixelStorei(GL_PACK_ALIGNMENT,8);glPixelStorei(GL_PACK_ROW_LENGTH,width+9);glPixelStorei(GL_PACK_SKIP_ROWS,1);glPixelStorei(GL_PACK_SKIP_PIXELS,2);
    assert(wall_probe_save(L"offline-wall-probe\\"));GLint packed;glGetIntegerv(GL_PACK_ROW_LENGTH,&packed);assert(packed==width+9);glGetIntegerv(GL_PACK_SKIP_PIXELS,&packed);assert(packed==2);
    glPixelStorei(GL_PACK_ALIGNMENT,4);glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    wchar_t output_path[32768];swprintf(output_path,32768,L"%lsconcealment.pgm",wall_probe_directory);FILE *probe_file=_wfopen(output_path,L"rb");assert(probe_file);char magic[16];int pw,ph,maxval;assert(fgets(magic,sizeof magic,probe_file)&&fscanf(probe_file,"%d %d %d",&pw,&ph,&maxval)==3&&pw==width&&ph==height&&maxval==255);assert(fseek(probe_file,-width,SEEK_END)==0);unsigned char bottom[8];assert(fread(bottom,1,8,probe_file)==8&&!memcmp(bottom,mask,8));fclose(probe_file);
    DeleteFileW(output_path);swprintf(output_path,32768,L"%lswall-supplement.pgm",wall_probe_directory);DeleteFileW(output_path);swprintf(output_path,32768,L"%lsscene.bmp",wall_probe_directory);DeleteFileW(output_path);swprintf(output_path,32768,L"%lsdraws.csv",wall_probe_directory);DeleteFileW(output_path);RemoveDirectoryW(wall_probe_directory);RemoveDirectoryW(L"offline-wall-probe");api=NULL;
    assert(glGetError()==GL_NO_ERROR);puts("PASS manual wall mask/scene export at current sample count; upright PGM rows and inherited pack state restored");
    enable_setting.value=false;glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);float full=.9f;if(srgb&&(live.format==0x8c43||live.format==0x8c41))full=1.055f*powf(full,1.f/2.4f)-.055f;for(int i=0;i<32;i++)assert(fabsf(output[i*4+2]-full*255.f)<3);
    assert(glGetError()==GL_NO_ERROR);
    puts("PASS actual native FOV consumer: hidden interior suppressed, outdoor/revealed areas retained, fractional alpha respected; disable immediately restores original FOV");
    GLuint mirror=live.mirror,mask_name=live.mask;enable_setting.value=true;force_seen=true;qUseProgram(p);require_surface_start(&solid);scene(p);solid_post(&solid,NULL);assert(live_finish());wall_finish();assert(!live_wall_ready);assert(live.mirror==mirror&&live.mask==mask_name&&live.phases==1&&live.copies==(msaa?3u:2u));
    lBindFramebuffer(L_READ,live.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,mask);lBindFramebuffer(L_READ,(GLuint)read);for(int i=0;i<32;i++)assert(mask[i]==0);
    qUseProgram(fov_program);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);for(int i=0;i<32;i++)assert(fabsf(output[i*4+2]-full*255.f)<3);
    assert(glGetError()==GL_NO_ERROR);puts("PASS next-frame exploration clears old coverage, GPU resources reused, re-enable uses fresh mask; inherited sampler/texture/active unit restored");
    /* Optional direct mode: ordinary scene stays in the window framebuffer;
       native floor and raised footprints form one mask, with only an R8 resolve. */
    performance.direct_roofs=true;force_seen=false;api=&probe_api;probe_api.IsGameFocused=not_focused;qUseProgram(p);live_observe();
    assert(solid_pre(&solid,NULL)==DK2ML_CALL_ORIGINAL&&!solid.scratch[0]&&!live.phase&&live.direct_mode);scene(p);solid_post(&solid,NULL);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,reference);glReadPixels(0,0,width,height,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,reference_stencil);if(msaa)glReadPixels(0,0,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,reference_depth);
    qUseProgram(mock_roof_program);unsigned roof_calls_before=mock_roof_calls;roofs_pre(&roof_regs,NULL);assert(roof_regs.scratch[0]);roofs_post(&roof_regs,NULL);assert(mock_roof_calls==roof_calls_before+2&&wall_roofs.valid);
    assert(blend_pre(&blend,NULL)==DK2ML_CALL_ORIGINAL);assert(batch_pre(&batch,NULL)==DK2ML_CALL_ORIGINAL&&!batch.scratch[0]&&!live.phase);
    // Resolve the freshly captured roof mask in the blend pass, but keep the
    // reference framebuffer untouched while testing the actual consumer path.
    char batch_src[8192]="#version 140\n#define VERTEX_MULTIPLY_COLOR\n#define PIXEL_TEXTURE_DIFFUSE\nout vec4 outFragColor0;void main(){outFragColor0=vec4(1,0,0,1);}";
    assert(patch_batch_suspicion(batch_src,strlen(batch_src),sizeof batch_src)>0);
    GLuint batch_program=program(vertex,batch_src);qUseProgram(batch_program);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    LiveConsumer batch_consumer={0};assert(!live.ready);batch_suspicion_consumer(&batch_consumer);
    assert(batch_consumer.changed&&live.ready&&live.copies==(msaa?1u:0u));live_consumer_after(&batch_consumer);
    glDisable(GL_BLEND);qUseProgram(mock_roof_program);
    batch_post(&batch,NULL);blend_post(&blend,NULL);
    assert(ui_pre(&solid,NULL)==DK2ML_CALL_ORIGINAL);ui_post(&solid,NULL);assert(live.ready&&live_primary_mask==wall_roofs.texture&&!live_wall_ready&&live.phases==0&&live.draws==0&&live.copies==(msaa?1u:0u));
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,actual);glReadPixels(0,0,width,height,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,actual_stencil);if(msaa)glReadPixels(0,0,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,actual_depth);
    assert(!memcmp(reference,actual,pixels*4)&&!memcmp(reference_stencil,actual_stencil,pixels));if(msaa)assert(!memcmp(reference_depth,actual_depth,pixels*4));
    lBindFramebuffer(L_READ,wall_roofs.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,wall_pixels);lBindFramebuffer(L_READ,(GLuint)read);
    for(int y=0;y<4;y++)for(int x=0;x<8;x++)assert(wall_pixels[y*8+x]==((x==1||x==4)&&y==1?255:0));
    glClearColor(0,0,0,1);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    qUseProgram(batch_program);
    for(int mode=0;mode<2;mode++)for(int scope=0;scope<2;scope++)for(int enabled=0;enabled<2;enabled++){
        glBlendFunc(mode?GL_ONE:GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        enable_setting.value=enabled!=0;batch_suspicion_caller=scope!=0;glClear(GL_COLOR_BUFFER_BIT);draw(false,1);
        batch_suspicion_caller=false;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);
        for(int i=0;i<32;i++)assert(output[i*4]==((scope&&enabled&&wall_pixels[i]==255)?0:255));
        GLint flag=-1;lGetUniformiv(batch_program,lGetUniformLocation(batch_program,"rakeBatchSuspicion"),&flag);assert(flag==0);
    }
    assert(live.copies==(msaa?1u:0u));enable_setting.value=true;glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    puts("PASS batch masking in blend phase, straight/premultiplied alpha, unrelated scope and disabled parity, one resolve reused by UI");
    qUseProgram(fov_program);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(!output[(1*8+1)*4+2]&&!output[(1*8+4)*4+2]&&output[(1*8+2)*4+2]>200);
    qUseProgram(area_program);qUniform4f(lGetUniformLocation(area_program,"tint"),.9f,.1f,.1f,1);glClear(GL_COLOR_BUFFER_BIT);area_scope=1;draw(false,1);area_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(!output[(1*8+1)*4]&&!output[(1*8+4)*4]&&output[(1*8+2)*4]>200);
    qUseProgram(throw_program);grenade_texture=grenade;lActiveTexture(0x84c0);glBindTexture(GL_TEXTURE_2D,grenade);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(!output[(1*8+1)*4]&&!output[(1*8+4)*4]&&output[(1*8+2)*4]>200);
    glBindTexture(GL_TEXTURE_2D,walking_texture);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(output[(1*8+1)*4]>200&&output[(1*8+4)*4]>200);grenade_texture=0;
    enable_setting.value=false;qUseProgram(fov_program);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(output[(1*8+1)*4+2]>200);enable_setting.value=true;
    CreateDirectoryW(L"offline-direct-probe",NULL);assert(wall_probe_save(L"offline-direct-probe\\"));swprintf(output_path,32768,L"%lsconcealment.pgm",wall_probe_directory);probe_file=_wfopen(output_path,L"rb");assert(probe_file);assert(fseek(probe_file,-(long)((size_t)(1+1)*width)+1,SEEK_END)==0);assert(fgetc(probe_file)==255);fclose(probe_file);DeleteFileW(output_path);swprintf(output_path,32768,L"%lsscene.bmp",wall_probe_directory);DeleteFileW(output_path);swprintf(output_path,32768,L"%lsdraws.csv",wall_probe_directory);DeleteFileW(output_path);RemoveDirectoryW(wall_probe_directory);RemoveDirectoryW(L"offline-direct-probe");
    force_seen=true;qUseProgram(p);solid_pre(&solid,NULL);scene(p);solid_post(&solid,NULL);qUseProgram(mock_roof_program);roofs_pre(&roof_regs,NULL);roofs_post(&roof_regs,NULL);assert(roof_direct_finish());
    lBindFramebuffer(L_READ,wall_roofs.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,wall_pixels);lBindFramebuffer(L_READ,(GLuint)read);for(int i=0;i<32;i++)assert(!wall_pixels[i]);
    solid_pre(&solid,NULL);assert(!live.ready&&!live_primary_mask&&!wall_roofs.valid);assert(!roof_direct_finish()&&!live.ready);/* Missing fresh geometry never reuses the old mask. */
    glViewport(0,0,width/2,height/2);live_observe();solid_pre(&solid,NULL);qUseProgram(mock_roof_program);roofs_pre(&roof_regs,NULL);roofs_post(&roof_regs,NULL);assert(roof_direct_finish()&&wall_roofs.width==width/2&&wall_roofs.height==height/2);assert(live.allocated_width==width&&live.allocated_height==height);
    performance.direct_roofs=false;qUseProgram(p);require_surface_start(&solid);scene(p);solid_post(&solid,NULL);assert(live_finish()&&!live_primary_mask&&live.allocated_width==width/2&&live.allocated_height==height/2);
    glViewport(0,0,width,height);live_observe();qUseProgram(p);require_surface_start(&solid);scene(p);solid_post(&solid,NULL);assert(live_finish()&&live.allocated_width==width&&live.allocated_height==height);api=NULL;force_seen=false;
    assert(glGetError()==GL_NO_ERROR);puts("PASS direct roof mode: floor/roof union, zero scene transfers, one MSAA mask resolve, unchanged full-frame color/depth/stencil, all consumers/walking/disable/exploration/export, fresh-mask guard and resized return to surface mode");
    /* On the same MSAA context force the standard route, including the
       transition from the existing aligned framebuffer at the same size. */
    if(msaa){
        api=&probe_api;performance.direct_roofs=true;enable_setting.value=true;force_seen=false;
        for(int mode=0;mode<3;mode++){
            roof_force_standard_samples=mode==1;
            solid_pre(&solid,NULL);qUseProgram(mock_roof_program);roofs_pre(&roof_regs,NULL);roofs_post(&roof_regs,NULL);solid_post(&solid,NULL);
            assert(wall_roofs.valid&&live.roof_aligned==(mode!=1)&&wall_roofs.programmed==(mode!=1));
            assert(roof_direct_finish()&&live.copies==1);
            GLint bound;glGetIntegerv(L_DRAW_BINDING,&bound);assert(bound==0);
            lBindFramebuffer(L_DRAW,wall_roofs.target);GLint programmed=0;lGetFramebufferParameteriv(L_DRAW,0x9342,&programmed);assert((programmed!=0)==(mode!=1));lBindFramebuffer(L_DRAW,0);
            lBindFramebuffer(L_READ,wall_roofs.resolve);glReadBuffer(L_COLOR);glReadPixels(0,0,8,4,GL_RED,GL_UNSIGNED_BYTE,wall_pixels);lBindFramebuffer(L_READ,(GLuint)read);
            for(int y=0;y<4;y++)for(int x=0;x<8;x++)assert(wall_pixels[y*8+x]==((x==1||x==4)&&y==1?255:0));
            qUseProgram(fov_program);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            ui_pre(&solid,NULL);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;ui_post(&solid,NULL);
            glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(!output[(1*8+1)*4+2]&&!output[(1*8+4)*4+2]&&output[(1*8+2)*4+2]>200);
            assert(glGetError()==GL_NO_ERROR);
        }
        roof_force_standard_samples=false;performance.direct_roofs=false;api=NULL;live_observe();
        puts("PASS MSAA standard sample fallback, same-size aligned/standard/aligned transitions, resolve and FOV masking");
    }
    /* Non-MSAA offscreen scene and postprocess/UI targets. Exercise the
       production roof hook without a previous UI observation, then verify
       same-target and distinct-target consumers and rejection of other FBOs. */
    if(!msaa){
        GLuint targets[3],textures[3];GLint original_read,original_draw,original_texture;
        glGetIntegerv(L_READ_BINDING,&original_read);glGetIntegerv(L_DRAW_BINDING,&original_draw);glGetIntegerv(GL_TEXTURE_BINDING_2D,&original_texture);
        lGenFramebuffers(3,targets);glGenTextures(3,textures);
        for(int i=0;i<3;i++){
            glBindTexture(GL_TEXTURE_2D,textures[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            lBindFramebuffer(L_DRAW,targets[i]);lFramebufferTexture2D(L_DRAW,L_COLOR,GL_TEXTURE_2D,textures[i],0);glDrawBuffer(L_COLOR);assert(lCheckFramebufferStatus(L_DRAW)==0x8cd5);
        }
        glBindTexture(GL_TEXTURE_2D,(GLuint)original_texture);
        lBindFramebuffer(L_DRAW,targets[0]);lBindFramebuffer(L_READ,targets[0]);glReadBuffer(L_COLOR);
        glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);
        glClearColor(.2f,.3f,.4f,1);glClear(GL_COLOR_BUFFER_BIT);glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,reference);
        performance.direct_roofs=true;api=&probe_api;force_seen=false;enable_setting.value=true;
        solid_pre(&solid,NULL);assert(!live.observed&&!live.ready&&!live.ui_observed);
        qUseProgram(mock_roof_program);roofs_pre(&roof_regs,NULL);roofs_post(&roof_regs,NULL);solid_post(&solid,NULL);
        assert(wall_roofs.valid&&live.observed_fb==(GLint)targets[0]&&live.samples==0);
        GLint bound;glGetIntegerv(L_DRAW_BINDING,&bound);assert(bound==(GLint)targets[0]);glGetIntegerv(L_READ_BINDING,&bound);assert(bound==(GLint)targets[0]);
        glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,actual);assert(!memcmp(reference,actual,8*4*4));
        qUseProgram(batch_program);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        LiveConsumer consumer={0};batch_suspicion_consumer(&consumer);assert(consumer.changed&&live.ready&&live.copies==0);live_consumer_after(&consumer);
        qUseProgram(fov_program);
        for(int i=0;i<2;i++){
            lBindFramebuffer(L_DRAW,targets[i]);lBindFramebuffer(L_READ,targets[i]);glReadBuffer(L_COLOR);
            ui_pre(&solid,NULL);assert(live.ready&&live.ui_observed&&live.ui_fb==(GLint)targets[i]);
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);fov_scope=1;draw(false,1);fov_scope=0;
            glReadPixels(0,0,8,4,GL_RGBA,GL_UNSIGNED_BYTE,output);assert(!output[(1*8+1)*4+2]&&!output[(1*8+4)*4+2]&&output[(1*8+2)*4+2]>200);
            ui_post(&solid,NULL);
        }
        lBindFramebuffer(L_DRAW,targets[2]);live_consumer_before(&consumer,true);assert(!consumer.changed);
        lBindFramebuffer(L_DRAW,targets[1]);glViewport(0,0,width/2,height);live_consumer_before(&consumer,true);assert(!consumer.changed);
        glViewport(0,0,width,height);qUseProgram(batch_program);batch_suspicion_consumer(&consumer);assert(!consumer.changed);
        lBindFramebuffer(L_DRAW,targets[0]);solid_pre(&solid,NULL);assert(!live.ready&&!live.ui_observed&&!live.observed&&!wall_roofs.valid);
        qUseProgram(mock_roof_program);roofs_pre(&roof_regs,NULL);lBindFramebuffer(L_DRAW,targets[1]);roofs_post(&roof_regs,NULL);assert(!wall_roofs.valid&&!roof_direct_finish());
        lBindFramebuffer(L_READ,(GLuint)original_read);lBindFramebuffer(L_DRAW,(GLuint)original_draw);
        performance.direct_roofs=false;api=NULL;live_observe();
        assert(glGetError()==GL_NO_ERROR);puts("PASS offscreen non-MSAA scene/UI targets, native FBO restoration, hidden/revealed pixels, unexpected target and viewport guards, fresh-mask reset");
    }
    performance.enabled=true;performance.frames=0;perf_frame(true);assert(performance.active>=0);int perf_slot=performance.active;
    int token=perf_begin(P_ROOF);assert(token>=0);draw(false,1);perf_end(token);perf_submit();
    void (APIENTRY *saved_available)(GLuint,GLenum,GLint*)=pGetQueryObjectiv;real_perf_get=pGetQueryObjectui64v;pGetQueryObjectiv=perf_unavailable;pGetQueryObjectui64v=perf_count_read;
    perf_poll();assert(performance.ring[perf_slot].pending&&perf_result_reads==0);pGetQueryObjectiv=saved_available;
    glFinish();/* Offline fixture only: the live profiler never waits. */
    perf_poll();assert(!performance.ring[perf_slot].pending&&perf_result_reads==2);pGetQueryObjectui64v=real_perf_get;performance.frames=30;perf_frame(true);assert(performance.active>=0);int abandoned=performance.active;assert(perf_begin(P_ROOF)>=0);perf_submit();assert(!performance.ring[abandoned].pending);performance.enabled=false;perf_frame(true);assert(performance.active<0&&perf_begin(P_ROOF)<0);assert(glGetError()==GL_NO_ERROR);
    puts("PASS optional timestamp profiler: unavailable results never read, completed results consumed, abandoned samples discarded, no queries when disabled");
    hover_regression();
    map_native_fixture_regression();
    map_regression(patched,width,height,&probe_api);
    /* Production native depth texture lookup preserves texture binding. */
    {
        GLuint image=0;GLint old_tex=0,old_unpack=0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&old_tex);glGetIntegerv(0x88ef,&old_unpack);
        glGenTextures(1,&image);glBindTexture(GL_TEXTURE_2D,image);lBindBuffer(0x88ec,0);
        const GLfloat samples[]={.125f,.25f,.5f,.75f};
        glTexImage2D(GL_TEXTURE_2D,0,0x822e,2,2,0,GL_RED,GL_FLOAT,samples);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D,(GLuint)old_tex);lBindBuffer(0x88ec,(GLuint)old_unpack);
        NativeDepthTexture info=native_depth_info(image);
        assert(info.id==image&&info.width==2&&info.height==2&&info.format==0x822e&&info.red_type==GL_FLOAT);
        GLint bound=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);assert(bound==old_tex);
        glDeleteTextures(1,&image);assert(glGetError()==GL_NO_ERROR);
        puts("PASS native depth texture metadata and restored texture binding");
    }
    free(reference);free(actual);free(reference_stencil);free(actual_stencil);free(reference_depth);free(actual_depth);
    wglMakeCurrent(NULL,NULL);wglDeleteContext(ctx);ReleaseDC(window,dc);DestroyWindow(window);puts("No game launched or controlled.");return 0;
}

