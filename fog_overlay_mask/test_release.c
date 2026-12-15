/* Shipping configuration: old comparison settings cannot re-enable the slow
   route or timing instrumentation; the master checkbox remains persistent. */
#include "fog_mask.c"
#include <assert.h>
static unsigned options;
static DK2ML_Option saved_option;
static unsigned char renderer_storage[0x2000+0x6cb00]={[0x2000]=0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x05};
#define renderer_code (renderer_storage+0x2000)
static uint32_t version=112;
static unsigned draw_hooks,shader_hooks,shader_enables;
static bool in_shader_event,fail_shader_create;
static DK2ML_EventFn loaded_callback;
static DK2ML_Status subscribe_loaded(DK2ML_EventType type,DK2ML_EventFn fn,void *user){assert(type==DK2ML_EVENT_PLUGINS_LOADED&&fn&&!user);loaded_callback=fn;return DK2ML_OK;}
static bool bad_texture_offset,new_114,missing_actual;
static unsigned trajectory_hooks,suspicion_hooks;
static const unsigned char *existing_hook;
static unsigned probe_count;
static bool original_ok;
static DK2ML_Status probe_existing(void *p){probe_count++;return p==existing_hook?DK2ML_OK:DK2ML_ERROR;}
static bool mock_original(const unsigned char *entry,uintptr_t rva,const unsigned char *prefix,size_t n){(void)entry;(void)prefix;return original_ok&&((n==11&&(rva==0x16fa50||rva==0x13c680))||(n==15&&rva==0x1a9950)||(n==16&&rva==0x1b21b0));}
static const wchar_t *config_dir(void){return L"offline-release-config\\";}
static uint32_t game_version(void){return version;}
static void silent_log(const char *fmt,...){(void)fmt;}
static void *resolve(const char *name){
    if(new_114){
        if(!strcmp(name,"GameRenderer::RenderPaths"))return renderer_code+0x326d0;
        if(!strcmp(name,"Render::ActualDrawCall"))return missing_actual?NULL:renderer_code+0x6c5d0;
        if(!strcmp(name,"Render::DrawVertexArray"))return renderer_code+0x6c690;
        if(!strcmp(name,"GameRenderer::RenderSceneUI"))return renderer_code+0xec90;
        if(!strcmp(name,"GameRenderer::RenderSuspiciousAreas"))return renderer_code-0x1c90;
        if(!strcmp(name,"Render::DrawClientSideBuffer"))return renderer_code+0x6c8f0;
    }
    if(!strcmp(name,"Render::DrawVertexArray"))return renderer_code+0x100;
    if(version>=113&&(!strcmp(name,"Render::ActualDrawCall")||!strcmp(name,"GameRenderer::RenderPaths")))return NULL;
    return renderer_code;
}
static int32_t field(const char *type,const char *name){
    if(!strcmp(type,"GameRenderer")&&!strcmp(name,"m_grenadePathTexture"))return bad_texture_offset?-1:(version>=114?0x924:(version==113?0x920:0x8d8));
    if(!strcmp(type,"Texture")&&!strcmp(name,"id"))return 0;
    if(!strcmp(type,"sShaderProgram")&&!strcmp(name,"inModelMatrix"))return 0x10;
    return -1;
}
static DK2ML_Status create(void *p,DK2ML_PreFn pre,DK2ML_PostFn post,void *u){(void)p;(void)post;(void)u;if(pre==source_pre){assert(in_shader_event&&post==source_post&&p==shader_source_target);shader_hooks++;if(fail_shader_create)return DK2ML_ERROR;}if(pre==draw_pre)draw_hooks++;if(pre==trajectory_pre)trajectory_hooks++;if(pre==suspicion_pre)suspicion_hooks++;return DK2ML_OK;}
static DK2ML_Status enable(void *p){if(in_shader_event){assert(p==shader_source_target);shader_enables++;}return DK2ML_OK;}
static DK2ML_Status option(const DK2ML_Option *o){assert(o->type==DK2ML_OPTION_BOOL&&!strcmp(o->label,"Enable Going In Blind Extension"));saved_option=*o;options++;return DK2ML_OK;}
int main(void){
    /* All eight stencil bits, unavailable and texture ID survive independently. */
    for(int s=-1;s<=255;s++){
        uint64_t packed=trace_pack_texture_stencil(0xfedcba98u,s);
        assert((GLuint)packed==0xfedcba98u&&trace_unpack_stencil(packed)==s);
    }
    puts("PASS manual stencil trace scratch encoding");
    {
        const GLfloat inverse[16]={2,0,0,1, 0,3,0,-2, 0,0,4,.5f, 0,0,0,2};
        double world[3]={0};
        assert(trace_surface_world(inverse,.25,-.5,.75,world));
        assert(fabs(world[0]-.75)<1e-9&&fabs(world[1]+1.75)<1e-9&&fabs(world[2]-1.75)<1e-9);
        assert(!trace_surface_world((const GLfloat[16]){0},0,0,0,world));
        assert(fabs(trace_surface_mix(0.,1.,.5,.25,.5,.5)-.4375)<1e-9);
        assert(trace_surface_clamp(-1,8)==0&&trace_surface_clamp(8,8)==7);
        puts("PASS manual surface reconstruction, bilinear lookup and edge clamp");
        const double scene[3]={0.,2.,0.},near_roof[3]={.06,2.,.06},far_roof[3]={0.,1.8,0.};
        double nd=trace_roof_distance(scene,near_roof),fd=trace_roof_distance(scene,far_roof);
        assert(nd<.1&&fd>.1);
        assert(!strcmp(trace_roof_decision(1,0.,1.,nd),"accepted"));
        assert(!strcmp(trace_roof_decision(1,0.,1.,fd),"depth-mismatch"));
        assert(!strcmp(trace_roof_decision(1,0.,0.,-1.),"no-roof-concealment"));
        assert(!strcmp(trace_roof_decision(1,1.,1.,fd),"map-already-concealed"));
        assert(!strcmp(trace_roof_decision(1,.5,.25,nd),"no-additional-concealment"));
        assert(!strcmp(trace_roof_decision(0,0.,1.,nd),"disabled"));
        assert(!strcmp(trace_roof_decision(1,0.,1.,-1.),"invalid-reconstruction"));
        puts("PASS manual roof trace depth matching and decision attribution");
    }
    assert(FOM_DIRECT_MODE&&FOM_FAST_ROOF);assert(perf_begin(P_ROOF)==-1&&perf_cpu_begin()==0);
    CreateDirectoryW(config_dir(),NULL);const wchar_t *path=L"offline-release-config\\settings.ini";
    assert(WritePrivateProfileStringW(L"Performance",L"DirectRoofMask",L"0",path));assert(WritePrivateProfileStringW(L"Performance",L"FastWallMask",L"0",path));assert(WritePrivateProfileStringW(L"Performance",L"RecordTimings",L"1",path));assert(WritePrivateProfileStringW(L"Module",L"Enabled",L"0",path));
    DK2ML_API a={0};a.GetConfigDir=config_dir;a.GetGameVersion=game_version;a.Log=silent_log;a.ResolveSymbol=resolve;a.GetFieldOffset=field;a.CreateSafeHook=create;a.EnableHook=enable;a.DisableHook=probe_existing;a.AddOption=option;a.Subscribe=subscribe_loaded;
    assert(DK2ML_PluginInit(&a,NULL)==0&&options==1&&draw_hooks==1&&!enable_setting.value&&FOM_DIRECT_MODE&&FOM_FAST_ROOF);
    assert(loaded_callback&&!shader_source_registered&&shader_hooks==0);
    DK2ML_Event loaded={0};loaded.type=DK2ML_EVENT_PLUGINS_LOADED;
    in_shader_event=true;fail_shader_create=true;loaded_callback(&loaded,NULL);
    assert(!shader_source_registered&&shader_hooks==1&&shader_enables==0);
    fail_shader_create=false;loaded_callback(&loaded,NULL);
    assert(shader_source_registered&&shader_hooks==2&&shader_enables==1);
    loaded_callback(&loaded,NULL);assert(shader_hooks==2&&shader_enables==1);in_shader_event=false;
    puts("PASS deferred shader hook registration, failure and idempotence");
    *(bool*)saved_option.value=true;saved_option.onChange(&saved_option,saved_option.user);assert(GetPrivateProfileIntW(L"Module",L"Enabled",0,path)==1);
    *(bool*)saved_option.value=false;saved_option.onChange(&saved_option,saved_option.user);assert(GetPrivateProfileIntW(L"Module",L"Enabled",1,path)==0);
    version=113;
    options=draw_hooks=0;
    unsigned char *call=renderer_code+(0x159736-0x145380);
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    call[0]=0xe8;
    int32_t rel=(int32_t)((renderer_code+0x100)-(call+5));
    memcpy(call+1,&rel,sizeof rel);
    assert(DK2ML_PluginInit(&a,NULL)==0&&options==1&&draw_hooks==2&&!enable_setting.value);
    assert(trajectory_return==(uintptr_t)(call+5));
    version=114;
    options=draw_hooks=0;
    call=renderer_code+(0x159866-0x1454a0);
    const unsigned char args[]={0x0f,0x95,0xc2,0x45,0x33,0xc0,0xc7,0x44,0x24,0x28,0x01,0x00,0x00,0x00,0xc7,0x44,0x24,0x20,0x05,0x00,0x00,0x00};
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    memcpy(call-sizeof args,args,sizeof args);
    call[0]=0xe8;
    rel=(int32_t)((renderer_code+0x100)-(call+5));
    memcpy(call+1,&rel,sizeof rel);
    bad_texture_offset=true;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    bad_texture_offset=false;
    call[-1]^=1;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    call[-1]^=1;
    call[1]^=1;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    call[1]^=1;
    assert(DK2ML_PluginInit(&a,NULL)==0&&options==1&&draw_hooks==2&&!enable_setting.value);
    assert(trajectory_return==(uintptr_t)(call+5));
    // Steam build 27084057: distinct paths and low-level draw functions.
    options=draw_hooks=trajectory_hooks=0;new_114=true;
    unsigned char *paths=renderer_code+0x326d0,*actual=renderer_code+0x6c5d0;
    unsigned char *draw=renderer_code+0x6c690,*ui=renderer_code+0xec90;
    const unsigned char pp[]={0x48,0x8b,0xc4,0x55,0x48,0x81,0xec,0x30,0x01,0x00,0x00};
    const unsigned char ap[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x30};
    const unsigned char bind[]={0xba,0x28,0x09,0x00,0x00,0x49,0x0f,0x45,0xd4,0x45,0x33,0xc0,0x8b,0x14,0x2a,0xff,0x90,0x88,0x00,0x00,0x00};
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0&&trajectory_hooks==0);
    memcpy(paths,pp,sizeof pp);memcpy(actual,ap,sizeof ap);
    memcpy(paths+0xc89,(const unsigned char[]){0x41,0xbc,0x24,0x09,0x00,0x00},6);
    memcpy(paths+0xe0f,bind,sizeof bind);
    call=paths+0xe4e;memcpy(call-sizeof args,args,sizeof args);
    call[0]=0xe8;rel=(int32_t)(draw-(call+5));memcpy(call+1,&rel,4);
    ui[0x1ee]=0xe8;rel=(int32_t)(paths-(ui+0x1ee + 5));memcpy(ui+0x1ee + 1,&rel,4);
    draw[0x7b]=0xe8;rel=(int32_t)(actual-(draw+0x7b+5));memcpy(draw+0x7b+1,&rel,4);
    missing_actual=true;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0&&trajectory_hooks==0);
    missing_actual=false;paths[0xe0f]^=1;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0&&trajectory_hooks==0);
    paths[0xe0f]^=1;draw[0x7c]^=1;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0&&trajectory_hooks==0);
    draw[0x7c]^=1;ui[0x1ef]^=1;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0&&trajectory_hooks==0);
    ui[0x1ef]^=1;
    // Existing safe hook accepted only with original entry and live suffix.
    original_prefix_matches=mock_original;original_ok=true;
    unsigned char jump[]={0xe9,0x11,0x22,0x33,0x44};
    memcpy(paths,jump,sizeof jump);
    assert(!configure_renderer(114)&&probe_count==1);
    existing_hook=paths;original_ok=false;
    assert(!configure_renderer(114)&&probe_count==1);
    original_ok=true;paths[5]^=1;
    assert(!configure_renderer(114)&&probe_count==1);paths[5]^=1;
    assert(configure_renderer(114)&&probe_count==2);
    paths[0xe0f]^=1;assert(!configure_renderer(114));paths[0xe0f]^=1;
    memcpy(paths,pp,sizeof pp);existing_hook=NULL;
    // TOC's manual diagnostic already hooks ActualDrawCall before GIBe.
    // Accept only the audited entry and a known safe-hook record, keeping
    // the actual draw wrapper and all native call-site checks intact.
    memcpy(actual,jump,sizeof jump);
    assert(!configure_renderer(114));
    existing_hook=actual;original_ok=false;
    assert(!configure_renderer(114));
    original_ok=true;actual[5]^=1;assert(!configure_renderer(114));actual[5]^=1;
    assert(configure_renderer(114));
    draw[0x7c]^=1;assert(!configure_renderer(114));draw[0x7c]^=1;
    memcpy(actual,ap,sizeof ap);existing_hook=NULL;
    // Shader attribution must likewise coexist with TOC's RequestShader hook.
    unsigned char request_entry[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57};
    unsigned char request_live[sizeof request_entry];memcpy(request_live,request_entry,sizeof request_entry);
    assert(entry_prefix_matches("CShaderManager::RequestShader",request_live,0x1b21b0,request_entry,sizeof request_entry));
    memcpy(request_live,jump,sizeof jump);
    assert(!entry_prefix_matches("CShaderManager::RequestShader",request_live,0x1b21b0,request_entry,sizeof request_entry));
    existing_hook=request_live;original_ok=false;
    assert(!entry_prefix_matches("CShaderManager::RequestShader",request_live,0x1b21b0,request_entry,sizeof request_entry));
    original_ok=true;request_live[5]^=1;
    assert(!entry_prefix_matches("CShaderManager::RequestShader",request_live,0x1b21b0,request_entry,sizeof request_entry));
    request_live[5]^=1;
    assert(entry_prefix_matches("CShaderManager::RequestShader",request_live,0x1b21b0,request_entry,sizeof request_entry));
    existing_hook=NULL;
    puts("PASS existing ActualDrawCall and RequestShader safe hooks, strict suffix, original image and caller guards");
    unsigned char *sus=renderer_code-0x1c90,*client=renderer_code+0x6c8f0;
    const unsigned char sp[]={0x48,0x8b,0xc4,0x57,0x48,0x81,0xec,0xc0,0x01,0x00,0x00};
    memcpy(sus,sp,sizeof sp);
    ui[0x13a]=0xe8;rel=(int32_t)(sus-(ui+0x13a+5));memcpy(ui+0x13b,&rel,4);
    sus[0x419]=0xe8;rel=(int32_t)(client-(sus+0x419+5));memcpy(sus+0x41a,&rel,4);
    client[0x16e]=0xe8;rel=(int32_t)(actual-(client+0x16e + 5));memcpy(client+0x16f,&rel,4);
    sus[0x41a]^=1;
    assert(DK2ML_PluginInit(&a,NULL)==0&&!suspicion_supported&&suspicion_hooks==0);
    options=draw_hooks=trajectory_hooks=0;sus[0x41a]^=1;
    client[0x16f]^=1;
    assert(DK2ML_PluginInit(&a,NULL)==0&&!suspicion_supported&&suspicion_hooks==0);
    options=draw_hooks=trajectory_hooks=0;client[0x16f]^=1;
    client[0x16e]=0xe9;
    assert(DK2ML_PluginInit(&a,NULL)==0&&options==1&&draw_hooks==1&&trajectory_hooks==1&&suspicion_supported&&suspicion_hooks==1);
    DK2ML_Regs s0={0},s1={0};
    assert(suspicion_scope==0);
    assert(suspicion_pre(&s0,NULL)==DK2ML_CALL_ORIGINAL&&suspicion_scope==1);
    assert(suspicion_pre(&s1,NULL)==DK2ML_CALL_ORIGINAL&&suspicion_scope==2);
    suspicion_post(&s1,NULL);assert(suspicion_scope==1);
    suspicion_post(&s0,NULL);assert(suspicion_scope==0);
    puts("PASS suspicion renderer guard, optional fallback and nested scope");
    assert(separate_guarded_paths&&!inlined_paths&&trajectory_return==(uintptr_t)(call+5));
    DK2ML_Regs outer={0},inner={0};uint64_t stack[1]={trajectory_return},other[1]={trajectory_return+1};
    outer.stack=stack;inner.stack=other;fov_scope=1;
    assert(trajectory_pre(&outer,NULL)==DK2ML_CALL_ORIGINAL&&trajectory_caller);
    assert(trajectory_pre(&inner,NULL)==DK2ML_CALL_ORIGINAL&&!trajectory_caller);
    trajectory_post(&inner,NULL);assert(trajectory_caller);
    trajectory_post(&outer,NULL);assert(!trajectory_caller);
    fov_scope=0;trajectory_pre(&outer,NULL);assert(!trajectory_caller);trajectory_post(&outer,NULL);
    puts("PASS 27084057 separated draw chain and nested caller-scope guard");
    // The ring guard is optional: absent call bytes leave the shared shader untouched.
    assert(!grenade_ring_return);
    unsigned char *ring_call=renderer_code+0x1d225;
    ring_call[0]=0xe8;rel=(int32_t)(draw-(ring_call+5));memcpy(ring_call+1,&rel,4);
    assert(configure_renderer(114)&&grenade_ring_return==(uintptr_t)(ring_call+5));
    ring_call[1]^=1;assert(configure_renderer(114)&&!grenade_ring_return);ring_call[1]^=1;
    assert(configure_renderer(114)&&grenade_ring_return==(uintptr_t)(ring_call+5));
    uint64_t ring_stack[]={grenade_ring_return},sound_stack[]={(uintptr_t)renderer_code+0x2b44d};
    DK2ML_Regs ring_outer={0},ring_inner={0};ring_outer.stack=ring_stack;ring_inner.stack=sound_stack;
    area_scope=1;trajectory_pre(&ring_outer,NULL);assert(grenade_ring_caller);
    trajectory_pre(&ring_inner,NULL);assert(!grenade_ring_caller);trajectory_post(&ring_inner,NULL);assert(grenade_ring_caller);
    trajectory_post(&ring_outer,NULL);assert(!grenade_ring_caller);
    area_scope=0;trajectory_pre(&ring_outer,NULL);assert(!grenade_ring_caller);trajectory_post(&ring_outer,NULL);
    puts("PASS grenade ring requires exact parent caller and area scope; nested sound draw excluded");
    // Real 114-B batch contract, shader-handle discrimination and scope restoration.
    unsigned char *batch_code=renderer_code-0xd00,*blend_code=renderer_code+0xded0;
    memcpy(batch_code,(const unsigned char[]){0x89,0x54,0x24,0x10,0x48,0x81,0xec,0x88,0,0,0},11);
    memcpy(batch_code+0x19d,(const unsigned char[]){0x41,0x0f,0xb7,0x4f,0x08},5);
    const unsigned char batch_context[]={0x41,0x83,0x7f,0x18,0x00,0x45,0x8b,0x4f,0x1c,0x41,0x8b,0x4f,0x14,0x0f,0x95,0xc2,0x89,0x44,0x24,0x28,0x44,0x89,0x44,0x24,0x20,0x45,0x33,0xc0};
    memcpy(batch_code+0x47c-sizeof batch_context,batch_context,sizeof batch_context);
    batch_code[0x47c]=0xe8;rel=(int32_t)(draw-(batch_code+0x481));memcpy(batch_code+0x47d,&rel,4);
    memcpy(blend_code+0x78a,(const unsigned char[]){0xba,1,0,0,0},5);
    blend_code[0x78f]=0xe8;rel=(int32_t)(batch_code-(blend_code+0x794));memcpy(blend_code+0x790,&rel,4);
    assert(batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));
    unsigned char bp[11];memcpy(bp,batch_code,sizeof bp);
    memcpy(batch_code,jump,sizeof jump);existing_hook=NULL;
    assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));
    existing_hook=batch_code;original_ok=false;
    assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));
    original_ok=true;batch_code[5]^=1;
    assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));batch_code[5]^=1;
    assert(batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));
    batch_code[0x19d]^=1;assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));batch_code[0x19d]^=1;
    memcpy(batch_code,bp,sizeof bp);existing_hook=NULL;
    original_prefix_matches=pristine_image_prefix_matches;
    // Exercise the real read-only image mapping on this test executable.
    const unsigned char *self=(const unsigned char*)GetModuleHandleW(NULL);
    unsigned char mz[2]={0x4d,0x5a};
    assert(pristine_image_prefix_matches(self,0,mz,sizeof mz));
    mz[1]^=1;assert(!pristine_image_prefix_matches(self,0,mz,sizeof mz));
    puts("PASS existing safe-hook entry fallback and rejection of unknown/mismatched code");
    batch_code[0x1a1]^=1;assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));batch_code[0x1a1]^=1;
    blend_code[0x78b]^=1;assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));blend_code[0x78b]^=1;
    batch_code[0x47d]^=1;assert(!batch_suspicion_contract(renderer_code,batch_code,blend_code,draw));batch_code[0x47d]^=1;
    batch_suspicion_return=(uintptr_t)(batch_code+0x481);batch_suspicion_supported=true;enable_setting.value=true;
    strcpy(batch_shader_records[3].vertex,"data/shaders/unified.vert");strcpy(batch_shader_records[3].fragment,"data/shaders/unified.frag");batch_shader_records[3].flags=0x1400000ull;
    assert(batch_shader_matches(3)&&!batch_shader_matches(4)&&!batch_shader_matches(65535));
    uint16_t material[8]={0};material[4]=3;
    DK2ML_Regs batch_outer={0},batch_inner={0},vertex_draw={0},vertex_nested={0};
    uint64_t ret[]={batch_suspicion_return},wrong[]={batch_suspicion_return+1};
    vertex_draw.stack=ret;vertex_draw.r15=(uintptr_t)material;vertex_nested.stack=wrong;
    blend_scope=1;batch_outer.rdx=1;batch_pre(&batch_outer,NULL);assert(batch_blend_scope);
    trajectory_pre(&vertex_draw,NULL);assert(batch_suspicion_caller);
    trajectory_pre(&vertex_nested,NULL);assert(!batch_suspicion_caller);trajectory_post(&vertex_nested,NULL);assert(batch_suspicion_caller);
    trajectory_post(&vertex_draw,NULL);assert(!batch_suspicion_caller);
    batch_shader_records[3].flags^=1;trajectory_pre(&vertex_draw,NULL);assert(!batch_suspicion_caller);trajectory_post(&vertex_draw,NULL);batch_shader_records[3].flags^=1;
    batch_inner.rdx=0;batch_pre(&batch_inner,NULL);assert(!batch_blend_scope);trajectory_pre(&vertex_draw,NULL);assert(!batch_suspicion_caller);trajectory_post(&vertex_draw,NULL);batch_post(&batch_inner,NULL);assert(batch_blend_scope);
    enable_setting.value=false;trajectory_pre(&vertex_draw,NULL);assert(!batch_suspicion_caller);trajectory_post(&vertex_draw,NULL);
    batch_post(&batch_outer,NULL);assert(!batch_blend_scope);blend_scope=0;batch_suspicion_supported=false;
    puts("PASS batch suspicion exact call/handle/variant/pass/enable guards and nested restoration");
    new_114=false;
    version=115;
    options=draw_hooks=0;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    /* Preserve the installer-facing historical marker and its unsupported
       version check independently of the new 115 executable identity check. */
    version=116;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    puts("PASS 114 renderer guards: reject wrong texture offset, call context, target and unsupported version before hooking");
    version=115;
    puts("PASS 115 renderer guard: reject unreviewed executable before hooking");
    {
        unsigned char image[4096]={0};
        IMAGE_DOS_HEADER dos={0};dos.e_magic=IMAGE_DOS_SIGNATURE;dos.e_lfanew=0x100;
        IMAGE_NT_HEADERS64 nt={0};nt.Signature=IMAGE_NT_SIGNATURE;nt.FileHeader.Machine=IMAGE_FILE_MACHINE_AMD64;
        nt.FileHeader.SizeOfOptionalHeader=sizeof(IMAGE_OPTIONAL_HEADER64);nt.OptionalHeader.Magic=IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        nt.FileHeader.TimeDateStamp=0x6b212e63;nt.OptionalHeader.SizeOfImage=0x155d000;
        memcpy(image,&dos,sizeof dos);memcpy(image+dos.e_lfanew,&nt,sizeof nt);
        assert(image_identity_115(image));
        nt.FileHeader.TimeDateStamp++;memcpy(image+dos.e_lfanew,&nt,sizeof nt);
        assert(!image_identity_115(image));
        nt.FileHeader.TimeDateStamp--;nt.OptionalHeader.SizeOfImage--;memcpy(image+dos.e_lfanew,&nt,sizeof nt);
        assert(!image_identity_115(image));
        unsigned char elements[]={0xff,0x15,0x11,0x31,0x5e,0},arrays[]={0xff,0x15,0x0c,0x31,0x5e,0};
        assert(direct115_slot_matches(elements,0x185661,0x768778));
        assert(direct115_slot_matches(arrays,0x18566e,0x768780));
        assert(!direct115_slot_matches(elements,0x185661,0x768780));
        arrays[2]^=1;assert(!direct115_slot_matches(arrays,0x18566e,0x768780));
        puts("PASS 115 mapped PE identity and exact unbound OpenGL import slot guards");
    }
    {
    /* Exact 115 caller classification; the Camera final quad and ordinary
       sound draw callers do not become trajectory/ring candidates. */
    modern_115=true;native115_base=0x140000000ull;
    assert(direct115_kind(native115_base+0x185667)==1&&direct115_kind(native115_base+0x185674)==1);
    assert(direct115_kind(native115_base+0x16e1f1)==2&&direct115_kind(native115_base+0x16e1fe)==2);
    assert(!direct115_kind(native115_base+0x15aec9)&&!direct115_kind(native115_base+0x185668));
    unsigned char program[784]={0},inner_program[784]={0};
    const char *vertex_name="data/shaders/unified.vert",*fragment_name="data/shaders/area_highlight.frag";
    memcpy(program+0x2e0,&vertex_name,sizeof vertex_name);memcpy(program+0x2f8,&fragment_name,sizeof fragment_name);
    DK2ML_Regs outer={0},inner={0};outer.rcx=(uintptr_t)program;inner.rcx=(uintptr_t)inner_program;
    build115_pre(&outer,NULL);build115_pre(&inner,NULL);assert(build115_program==(uintptr_t)inner_program);
    build115_post(&inner,NULL);assert(build115_program==(uintptr_t)program);
    assert(shader115_kind(native115_base+0x1c902f,(uintptr_t)program)==7);
    assert(shader115_kind(native115_base+0x1c9250,(uintptr_t)program)==2);
    assert(shader115_kind(native115_base+0x1c9251,(uintptr_t)program)<0);
    char *source=calloc(1,65536);assert(source);int length=0;
    uint64_t stack[]={native115_base+0x1c9250};
    DK2ML_Regs append={0};append.rcx=(uintptr_t)source;append.rdx=(uintptr_t)&length;append.stack=stack;append.r8=1;
    append115_pre(&append,NULL);assert(append.scratch[0]==3);
    const char *fixture="#version 140\nout vec4 outFragColor0;\nvoid main(){outFragColor0=vec4(1.0);}\n";
    length=(int)strlen(fixture);memcpy(source,fixture,(size_t)length);append.rax=0;
    append115_post(&append,NULL);assert(length>(int)strlen(fixture)&&strstr(source,"RAKE_LIVE_AREA_V1")&&append.rax==0);
    int patched_length=length;append115_post(&append,NULL);assert(length==patched_length);
    stack[0]=native115_base+0x1c9251;append115_pre(&append,NULL);assert(!append.scratch[0]);
    stack[0]=native115_base+0x1c9250;length=0;append115_pre(&append,NULL);length=65536;
    append115_post(&append,NULL);assert(length==65536);
    length=0;append115_pre(&append,NULL);memcpy(source,"#version 140",12);length=12;
    append115_post(&append,NULL);assert(length==12);
    build115_post(&outer,NULL);assert(!build115_program);free(source);
    modern_115=false;native115_base=0;
    puts("PASS 115 draw caller and nested shader Build/append contracts, length pointer, recursion, duplicate, overflow and incomplete source");
    }
    WritePrivateProfileStringW(NULL,NULL,NULL,path);DeleteFileW(path);RemoveDirectoryW(config_dir());
    puts("PASS shipping configuration: only master setting, persisted enable/disable, old performance settings ignored, roof/fast paths built in, no live profiler");return 0;
}
