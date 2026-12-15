#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include "../enemy_autopause/sdk/include/dk2ml.h"
#include "../native/module_enable.h"
#include "shader_patch.h"
#include "live_gpu.h"
DK2ML_PLUGIN_MANIFEST(3,"Going In Blind Rake5000 Extension","0.9.45-dev","Rake5000","",115);
static const DK2ML_API *api;
static ModuleEnable enable_setting;
static _Thread_local unsigned fov_scope,area_scope,blend_scope,suspicion_scope;
static _Thread_local GLuint grenade_texture;
static void *render_device;
static int grenade_texture_offset;
static bool inlined_paths,separate_guarded_paths,suspicion_supported,batch_suspicion_supported;
/* 115 has a standalone paths scope but inlined low-level submissions. */
static bool modern_115,native115_offline;
static uintptr_t native115_base;
static void *shader_build_target,*direct_draw_targets[2];
static _Thread_local unsigned modern_wrapper_depth;
static bool map_space_renderer(void){return separate_guarded_paths||modern_115;}
static unsigned direct115_kind(uintptr_t caller){
    if(!modern_115||caller<native115_base)return 0;
    switch(caller-native115_base){
        case 0x185667:case 0x185674:return 1; /* trajectory */
        case 0x16e1f1:case 0x16e1fe:return 2; /* area direct draw / ring candidate */
        default:return 0;
    }
}
static _Thread_local bool batch_blend_scope,batch_suspicion_caller;
static uintptr_t batch_suspicion_return;
static _Thread_local bool trajectory_caller;
static uintptr_t trajectory_return,grenade_ring_return;
static _Thread_local bool grenade_ring_caller;
static unsigned patched[8],reports,map_reports;
static GLenum reported_errors[4];
static int last_failure;
static int perf_ui=-1;
static _Thread_local struct {LiveDraw record;LiveConsumer consumer;} calls[32];
static _Thread_local unsigned call_depth;
#include "wall_roofs.h"
#include "batch_shader.h"
#include "ring_trace.h"
#include "edge_debug.h"
#include "area_depth.h"
#include "surface_trace.h"
static void changed(void){area_depth_reset();area_depth_reports=0;wall_reset();live_locations_reset();live.valid=live.ready=false;if(!live.phase)live.broken=false;live.failure=0;last_failure=0;reports=map_reports=0;}
static int source_pre(DK2ML_Regs *r,void *u){(void)u;r->scratch[0]=r->rcx;r->scratch[1]=r->r9;return DK2ML_CALL_ORIGINAL;}
static int patch_shader_text(char *source,size_t original,size_t capacity,int kind){
    if(kind<0||(kind==5&&!suspicion_supported)||(kind==6&&!grenade_ring_return)||(kind==7&&!map_space_renderer()))return -1;
    int n=kind==7?patch_map_vertex(source,original,capacity):patch_source(source,original,capacity,kind);
    if(kind==3&&batch_suspicion_supported){
        int m=patch_batch_suspicion(source,n>0?(size_t)n:original,capacity);
        if(m>0)n=m;
    }
    if(map_space_renderer()&&kind!=7){
        int m=patch_map_fragment(source,n>0?(size_t)n:original,capacity);
        if(m>0)n=m;
    }
    return n;
}
static void source_post(DK2ML_Regs *r,void *u){
    (void)u;int kind=patch_kind((const char*)(uintptr_t)r->scratch[0]);if(kind<0||(int)r->rax<=0)return;
    char *source=(char*)(uintptr_t)r->scratch[1];
    int n=patch_shader_text(source,(size_t)r->rax,65536,kind);
    if(n>0){live_locations_reset();r->rax=(unsigned)n;if(!patched[kind]++)api->Log("GIB live coverage: patched %s before shader source CRC",(const char*)(uintptr_t)r->scratch[0]);}
}
#include "shader_source_115.h"
static int solid_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=0;area_depth_reset();suspicion_trace_phase("solid-entry");perf_frame(enable_setting.value);live_locations_reset();wall_reset();live.valid=live.ready=false;live.ui_observed=false;
    if(FOM_DIRECT_MODE&&enable_setting.value){if(live_load()){live.direct_mode=true;live.observed=false;live.phases=live.copies=live.draws=live.skipped=live.unexpected=0;live.failure=0;}}
    else {live.direct_mode=false;if(enable_setting.value&&live_phase_begin(true))r->scratch[0]=1;}
    return DK2ML_CALL_ORIGINAL;
}
static void solid_post(DK2ML_Regs *r,void *u){(void)u;if(r->scratch[0])live_phase_end();suspicion_trace_phase("solid-exit");}
static int blend_pre(DK2ML_Regs *r,void *u){(void)u;if(!blend_scope)area_depth_reset();suspicion_trace_phase("blend-entry");r->scratch[0]=blend_scope;blend_scope++;return DK2ML_CALL_ORIGINAL;}
static void blend_post(DK2ML_Regs *r,void *u){(void)u;blend_scope=(unsigned)r->scratch[0];suspicion_trace_phase("blend-exit");}
static int batch_pre(DK2ML_Regs *r,void *u){(void)u;r->scratch[0]=0;r->scratch[1]=batch_blend_scope;batch_blend_scope=blend_scope&&(uint32_t)r->rdx==1;if(!live.direct_mode&&enable_setting.value&&blend_scope&&live.valid&&!live.phase&&live_phase_begin(false))r->scratch[0]=1;return DK2ML_CALL_ORIGINAL;}
static void batch_post(DK2ML_Regs *r,void *u){(void)u;if(r->scratch[0])live_phase_end();batch_blend_scope=r->scratch[1]!=0;}
static int paths_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=fov_scope;r->scratch[1]=grenade_texture;fov_scope++;grenade_texture=0;
    if(enable_setting.value&&render_device&&r->rcx){
        unsigned handle;memcpy(&handle,(const void*)(uintptr_t)(r->rcx+grenade_texture_offset),4);
        void **table=*(void***)render_device;const unsigned char *(*get)(void*,unsigned)=(void*)table[0x28/8];const unsigned char *texture=get(render_device,handle);if(texture)memcpy(&grenade_texture,texture,4);
    }
    return DK2ML_CALL_ORIGINAL;
}
static void paths_post(DK2ML_Regs *r,void *u){(void)u;fov_scope=(unsigned)r->scratch[0];grenade_texture=(GLuint)r->scratch[1];}
static int areas_pre(DK2ML_Regs *r,void *u){(void)u;r->scratch[0]=area_scope;area_scope++;suspicion_trace_phase("area-entry");return DK2ML_CALL_ORIGINAL;}
static void areas_post(DK2ML_Regs *r,void *u){(void)u;suspicion_trace_phase("area-exit");area_scope=(unsigned)r->scratch[0];}
/* Dedicated suspicion UI shader still needs its own scoped consumer. */
static int suspicion_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=suspicion_scope;suspicion_scope++;return DK2ML_CALL_ORIGINAL;
}
static void suspicion_post(DK2ML_Regs *r,void *u){(void)u;suspicion_scope=(unsigned)r->scratch[0];}
static bool grenade_path_selected(void){
    if(!fov_scope||!grenade_texture||!live.loaded)return false;
    GLint active,texture;glGetIntegerv(0x84e0,&active);lActiveTexture(0x84c0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);lActiveTexture((GLenum)active);
    return (GLuint)texture==grenade_texture;
}
// Build 27084057 restores ActualDrawCall and RenderPaths. Record the exact
// RenderPaths caller at the vertex-array wrapper; consume it at ActualDrawCall,
// where the native draw state is finalized. Restore the scope on every return.
static int trajectory_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=trajectory_caller;r->scratch[1]=grenade_ring_caller;r->scratch[2]=batch_suspicion_caller;
    uintptr_t vertex_return=r->stack?(uintptr_t)r->stack[0]:0;
    r->scratch[3]=trace_vertex_return;trace_vertex_return=vertex_return;
    grenade_ring_caller=area_scope&&grenade_ring_return&&vertex_return==grenade_ring_return;
    trajectory_caller=fov_scope&&r->stack&&(uintptr_t)r->stack[0]==trajectory_return;
    batch_suspicion_caller=false;
    // Exact 114-B RenderObjectsBatches call site: R15 points to the live batch
    // whose uint16 shader handle was read by the native code at +0x19d.
    if(batch_suspicion_supported&&enable_setting.value&&batch_blend_scope&&vertex_return==batch_suspicion_return&&r->r15&&!wall_replay){
        uint16_t handle;memcpy(&handle,(const void*)(uintptr_t)(r->r15+8),sizeof handle);
        batch_suspicion_caller=batch_shader_matches(handle);
    }
    return DK2ML_CALL_ORIGINAL;
}
static void trajectory_post(DK2ML_Regs *r,void *u){(void)u;trajectory_caller=r->scratch[0]!=0;grenade_ring_caller=r->scratch[1]!=0;batch_suspicion_caller=r->scratch[2]!=0;trace_vertex_return=(uintptr_t)r->scratch[3];}
static void batch_suspicion_consumer(LiveConsumer *s){
    if(!enable_setting.value||!live.direct_mode||!live.loaded)return;
    // Native roof capture is in RenderSceneSolid, before this blend batch.
    // Reuse the resolved texture in RenderSceneUI; never resolve twice.
    if(!live.ready&&wall_roofs.valid&&!live.phase)(void)roof_direct_finish();
    GLint src=0,dst=0,eq=0;glGetIntegerv(0x80c9,&src);glGetIntegerv(0x80c8,&dst);glGetIntegerv(0x8009,&eq);
    bool compatible=glIsEnabled(GL_BLEND)&&dst==GL_ONE_MINUS_SRC_ALPHA&&eq==0x8006&&(src==GL_SRC_ALPHA||src==GL_ONE);
    if(compatible)live_sample_before(s,true,"rakeBatchSuspicion");
    if(s->changed&&src==GL_ONE)lUniform1i(s->uniform,2);
}
static int draw_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=0;suspicion_trace_draw_pre(r);if(wall_replay)return DK2ML_CALL_ORIGINAL;if(blend_scope)area_depth_producer();
    uintptr_t caller=r->stack?(uintptr_t)r->stack[0]:0;
    unsigned direct=direct115_kind(caller);
    bool batch=batch_suspicion_caller;
    if(modern_115&&batch_suspicion_supported&&batch_blend_scope&&enable_setting.value&&caller==batch_suspicion_return&&live.loaded){
        GLint program=0;glGetIntegerv(0x8b8d,&program);
        batch=program>0&&live_location((GLuint)program,U_BATCH_SUSPICION)>=0&&batch_shader_program_matches((GLuint)program);
    }
    if(!live.phase&&!fov_scope&&!area_scope&&!suspicion_scope&&!batch)return DK2ML_CALL_ORIGINAL;
    if(call_depth>=32){live.valid=false;return DK2ML_CALL_ORIGINAL;}
    LONGLONG cpu=perf_cpu_begin();unsigned i=call_depth++;r->scratch[0]=i+1;memset(&calls[i],0,sizeof calls[i]);
    if(live.phase)live_draw_before(&calls[i].record);
    if(batch)batch_suspicion_consumer(&calls[i].consumer);
    else if(fov_scope||area_scope||suspicion_scope)live_consumer_before(&calls[i].consumer,enable_setting.value);
    bool standard=calls[i].consumer.changed;
    if(standard&&area_scope)area_depth_before(&calls[i].consumer);
    bool path_draw=modern_115?direct==1:(separate_guarded_paths?trajectory_caller:(!inlined_paths||caller==trajectory_return));
    // The shared sound shader has an independent opt-in flag; normal sound circles never use it.
    if(!standard&&area_scope&&(grenade_ring_caller||(modern_115&&grenade_ring_return&&direct==2)))live_sample_before(&calls[i].consumer,enable_setting.value,"rakeGrenadeRing");
    else if(fov_scope&&path_draw&&!standard&&enable_setting.value&&grenade_path_selected())live_sample_before(&calls[i].consumer,true,"rakeLiveTrajectory");
    perf_cpu_add(cpu,P_UI);
    return DK2ML_CALL_ORIGINAL;
}
static void draw_post(DK2ML_Regs *r,void *u){(void)u;/* Capture active mask uniforms before restoring the draw. */suspicion_trace_draw_post(r);if(r->scratch[0]){LONGLONG cpu=perf_cpu_begin();unsigned i=(unsigned)r->scratch[0]-1;if(suspicion_trace.active)trace_surface_draw(&calls[i].consumer);area_depth_after(&calls[i].consumer);live_consumer_after(&calls[i].consumer);live_draw_after(&calls[i].record);call_depth--;perf_cpu_add(cpu,P_UI);}}
/* On 115 the native wrappers still submit FOV/area/batches. Direct
   OpenGL submissions are additional coverage, not a second wrapper pass.
   A wrapper's own draw must never acquire/reset the consumer twice. */
static int modern_wrapper_pre(DK2ML_Regs *r,void *u){
    modern_wrapper_depth++;
    return draw_pre(r,u);
}
static void modern_wrapper_post(DK2ML_Regs *r,void *u){
    draw_post(r,u);modern_wrapper_depth--;
}
static int modern_direct_pre(DK2ML_Regs *r,void *u){
    r->scratch[0]=0;
    uintptr_t caller=r->stack?(uintptr_t)r->stack[0]:0;
    if(!modern_115||modern_wrapper_depth||caller<native115_base||caller-native115_base>=0x155d000||
       (!fov_scope&&!area_scope&&!suspicion_scope&&!live.phase&&!suspicion_trace.active))return DK2ML_CALL_ORIGINAL;
    int result=draw_pre(r,u);
    r->scratch[0]|=UINT64_C(0x8000000000000000);
    return result;
}
static void modern_direct_post(DK2ML_Regs *r,void *u){
    if(r->scratch[0]&UINT64_C(0x8000000000000000)){
        r->scratch[0]&=~UINT64_C(0x8000000000000000);
        draw_post(r,u);
    }
}
static int ui_pre(DK2ML_Regs *r,void *u){
    suspicion_trace_phase("ui-entry");
    if(inlined_paths)paths_pre(r,u);
    if(live.direct_mode)live_observe_ui();else live_observe();if(!enable_setting.value){live.ready=false;perf_ui=perf_begin(P_UI);return DK2ML_CALL_ORIGINAL;}
    if(live.direct_mode?(live.ready||roof_direct_finish()):live_finish()){
        if(!live.direct_mode)wall_finish();
        if(reports<2)api->Log("Official roof mask: mode=%s ready=%d fast-used=%d captures=%u errors=%u last=0x%x",live.map_ready?"map-space":(live.direct_mode?"floor-plus-roof":"wall-supplement"),live.direct_mode?live.ready:live_wall_ready,wall_roofs.fast_used,wall_roofs.passes,wall_roofs.errors,wall_roofs.error);
        if(reports++<2)api->Log("GIB mask ready: mode=%s %dx%d samples=%d sample-locations=%s scene-fbo=%d ui-fbo=%d phases=%u copies=%u GIB surface draws=%u skipped-blend=%u; no CPU image readback",live.map_ready?"map-space":(live.direct_mode?"roof-direct":"surface"),live.map_ready?wall_roofs.width:live.width,live.map_ready?wall_roofs.height:live.height,live.map_ready?0:live.samples,(live.map_ready||!live.samples)?"single":((!live.direct_mode||live.roof_aligned)?"aligned":"standard"),live.observed_fb,live.direct_mode?live.ui_fb:live.observed_fb,live.phases,live.copies,live.draws,live.skipped);
    }else if(live.failure&&live.failure!=last_failure){last_failure=live.failure;api->Log("Live GIB mask unavailable: reason=%d broken=%d samples=%d scene-fbo=%d ui-fbo=%d depth=%d stencil=%d format=0x%x entry-error=0x%x scene-error=0x%x copy-error=0x%x alloc-error=0x%x unexpected=%u. Original FOV retained.",live.failure,live.broken,live.samples,live.observed_fb,live.direct_mode?live.ui_fb:live.observed_fb,live.depth,live.stencil,live.format,live.entry_error,live.scene_error,live.copy_error,live.allocation_error,live.unexpected);}
    const GLenum errors[]={live.entry_error,live.scene_error,live.copy_error,live.allocation_error};
    if(memcmp(errors,reported_errors,sizeof errors)!=0){
        memcpy(reported_errors,errors,sizeof errors);
        api->Log("Live GIB graphics diagnostics: pre-existing=0x%x, scene=0x%x, copy=0x%x, allocation=0x%x",
                errors[0],errors[1],errors[2],errors[3]);
    }
    perf_ui=perf_begin(P_UI);
    return DK2ML_CALL_ORIGINAL;
}
static void ui_post(DK2ML_Regs *r,void *u){suspicion_trace_phase("ui-exit");if(inlined_paths)paths_post(r,u);if(live.map_rejected&&map_reports<3){map_reports++;api->Log("GIB map consumer unavailable: draws=%u last program=%u; original overlays retained",live.map_rejected,live.map_rejected_program);}perf_end(perf_ui);perf_ui=-1;perf_submit();}
static bool hook(const char *name,DK2ML_PreFn pre,DK2ML_PostFn post){
    void *p=api->ResolveSymbol(name);
    if(p&&api->CreateSafeHook(p,pre,post,NULL)==DK2ML_OK&&api->EnableHook(p)==DK2ML_OK)return true;
    api->Log("Going In Blind Extension could not hook %s",name);
    return false;
}
/* Shader composition must precede other mods' init-registered post callbacks.
   Safe-hook posts run in reverse registration order. PLUGINS_LOADED runs
   after every init and before any game code (API 3). */
static void *shader_source_target;
static bool shader_source_registered;
static void log_ready(uint32_t version){
    api->Log("Ready 0.9.45-dev Going In Blind Rake5000 Extension on %u: FOV, grenade area and throw trajectory masking; suspicion zone masking %s.",version,suspicion_supported&&batch_suspicion_supported?"enabled":(suspicion_supported?"UI only":"unsupported"));
}
static void shader_plugins_loaded(const DK2ML_Event *event,void *user){
    (void)event;(void)user;
    if(shader_source_registered)return;
    if(modern_115&&
       (api->CreateSafeHook(shader_build_target,build115_pre,build115_post,NULL)!=DK2ML_OK||
        api->EnableHook(shader_build_target)!=DK2ML_OK)){
        api->Log("GIB 115 shader Build scope unavailable; not ready");return;
    }
    if(api->CreateSafeHook(shader_source_target,modern_115?append115_pre:source_pre,modern_115?append115_post:source_post,NULL)!=DK2ML_OK||
       api->EnableHook(shader_source_target)!=DK2ML_OK){
        if(modern_115&&api->DisableHook)(void)api->DisableHook(shader_build_target);
        api->Log("GIB shader source hook unavailable after plugin initialization; original rendering retained");
        return;
    }
    shader_source_registered=true;
    api->Log("GIB shader source hook registered after plugin initialization");
    if(modern_115)log_ready(115);
}
static bool direct_call(const unsigned char *call,const void *target){
    int32_t displacement;
    if(!target||call[0]!=0xe8)return false;
    memcpy(&displacement,call+1,sizeof displacement);
    return call+5+displacement==target;
}
/* A loader-owned MinHook entry jump replaces five bytes. Only use this
   fallback for audited 114-B entries, before registering our callbacks.
   Keep every interior/caller guard on the live image. Never unhook a mod. */
static bool gib_read_exact(const void *src,void *dst,size_t n){
    SIZE_T got=0;
    return ReadProcessMemory(GetCurrentProcess(),src,dst,n,&got)&&got==n;
}
static bool gib_image_header(const unsigned char *base,IMAGE_NT_HEADERS64 *nt){
    IMAGE_DOS_HEADER dos;
    return gib_read_exact(base,&dos,sizeof dos)&&dos.e_magic==IMAGE_DOS_SIGNATURE&&
        dos.e_lfanew>0&&dos.e_lfanew<0x100000&&
        gib_read_exact(base+dos.e_lfanew,nt,sizeof *nt)&&nt->Signature==IMAGE_NT_SIGNATURE&&
        nt->FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64&&
        nt->FileHeader.SizeOfOptionalHeader==sizeof(IMAGE_OPTIONAL_HEADER64)&&
        nt->OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC;
}
static bool pristine_image_prefix_matches(const unsigned char *entry,uintptr_t rva,const unsigned char *expected,size_t n){
    HMODULE exe=GetModuleHandleW(NULL);
    const unsigned char *base=(const unsigned char*)exe;
    IMAGE_NT_HEADERS64 live,disk;
    unsigned char bytes[32];
    if(!base||n>sizeof bytes||(uintptr_t)entry<(uintptr_t)base||
       (uintptr_t)entry-(uintptr_t)base!=rva||!gib_image_header(base,&live)||
       rva>=live.OptionalHeader.SizeOfImage||n>live.OptionalHeader.SizeOfImage-rva)return false;
    wchar_t path[32768];
    DWORD len=GetModuleFileNameW(exe,path,(DWORD)(sizeof path/sizeof *path));
    if(!len||len>=sizeof path/sizeof *path)return false;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
#ifdef SEC_IMAGE_NO_EXECUTE
    HANDLE mapping=CreateFileMappingW(file,NULL,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,NULL);
#else
    HANDLE mapping=CreateFileMappingW(file,NULL,PAGE_READONLY|SEC_IMAGE,0,0,NULL);
#endif
    const unsigned char *view=mapping?MapViewOfFile(mapping,FILE_MAP_READ,0,0,0):NULL;
    bool ok=view&&gib_image_header(view,&disk)&&!memcmp(&live,&disk,sizeof live)&&
        gib_read_exact(view+rva,bytes,n)&&!memcmp(bytes,expected,n);
    if(view)UnmapViewOfFile(view);
    if(mapping)CloseHandle(mapping);
    CloseHandle(file);
    return ok;
}
static bool (*original_prefix_matches)(const unsigned char*,uintptr_t,const unsigned char*,size_t)=pristine_image_prefix_matches;
static bool entry_prefix_matches(const char *name,const unsigned char *entry,uintptr_t rva,const unsigned char *expected,size_t n){
    if(!entry)return false;
    if(!memcmp(entry,expected,n))return true;
    if(n<=5||entry[0]!=0xe9||memcmp(entry+5,expected+5,n-5)||
       !api->DisableHook||!original_prefix_matches(entry,rva,expected,n))return false;
    /* API 3 returns an error for an unknown safe-hook target. At this point
       GIBe has no callbacks on it, so DisableHook leaves other owners alone.
       Verified against Modloader v2.0.2 SafeHook_SetEnabled. */
    if(api->DisableHook((void*)entry)!=DK2ML_OK)return false;
    api->Log("GIB native guard: verified original entry and existing safe hook on %s",name);
    return true;
}
static bool batch_suspicion_contract(const unsigned char *unified,const unsigned char *batch,const unsigned char *blend,const unsigned char *draw){
    const unsigned char prefix[]={0x89,0x54,0x24,0x10,0x48,0x81,0xec,0x88,0,0,0};
    const unsigned char handle[]={0x41,0x0f,0xb7,0x4f,0x08};
    const unsigned char context[]={0x41,0x83,0x7f,0x18,0x00,0x45,0x8b,0x4f,0x1c,0x41,0x8b,0x4f,0x14,0x0f,0x95,0xc2,0x89,0x44,0x24,0x28,0x44,0x89,0x44,0x24,0x20,0x45,0x33,0xc0};
    const unsigned char pass[]={0xba,0x01,0,0,0};
    return unified&&batch&&blend&&draw&&(uintptr_t)batch+0xd00==(uintptr_t)unified&&
        (uintptr_t)blend-(uintptr_t)unified==0xded0&&entry_prefix_matches("RenderObjectsBatches",batch,0x13c680,prefix,sizeof prefix)&&
        !memcmp(batch+0x19d,handle,sizeof handle)&&!memcmp(batch+0x47c-sizeof context,context,sizeof context)&&
        !memcmp(blend+0x78f-sizeof pass,pass,sizeof pass)&&direct_call(blend+0x78f,batch)&&direct_call(batch+0x47c,draw);
}
#include "renderer_115.h"
static bool configure_renderer(uint32_t version){
    modern_115=false;native115_offline=false;native115_base=0;shader_build_target=NULL;direct_draw_targets[0]=direct_draw_targets[1]=NULL;
    grenade_ring_return=0;grenade_ring_caller=false;
    trajectory_return=0;trajectory_caller=false;separate_guarded_paths=false;suspicion_supported=false;
    batch_suspicion_return=0;batch_suspicion_supported=false;batch_suspicion_caller=batch_blend_scope=false;
    inlined_paths=version>=113;
    if(version==115)return configure_renderer_115();
    const unsigned char *unified=api->ResolveSymbol("GameRenderer::SetUnifiedTextures");
    const unsigned char prefix[]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x05};
    grenade_texture_offset=api->GetFieldOffset("GameRenderer","m_grenadePathTexture");
    const int expected_texture=version==114?0x924:(version==113?0x920:0x8d8);
    if(grenade_texture_offset!=expected_texture||api->GetFieldOffset("Texture","id")!=0||
       !unified||memcmp(unified,prefix,sizeof prefix))return false;
    int32_t displacement;
    memcpy(&displacement,unified+sizeof prefix,sizeof displacement);
    render_device=(void*)(unified+sizeof prefix+sizeof displacement+displacement);
    if(version==114){
        const unsigned char *paths=api->ResolveSymbol("GameRenderer::RenderPaths");
        const unsigned char *actual=api->ResolveSymbol("Render::ActualDrawCall");
        if(paths||actual){
            // Exact Steam build 27084057: non-inlined renderer, verified PDB
            // symbols and caller chain. Refuse incomplete or unknown layouts.
            const unsigned char *draw=api->ResolveSymbol("Render::DrawVertexArray");
            const unsigned char *ui=api->ResolveSymbol("GameRenderer::RenderSceneUI");
            const unsigned char paths_prefix[]={0x48,0x8b,0xc4,0x55,0x48,0x81,0xec,0x30,0x01,0x00,0x00};
            const unsigned char actual_prefix[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x30};
            const unsigned char args[]={0x0f,0x95,0xc2,0x45,0x33,0xc0,0xc7,0x44,0x24,0x28,0x01,0x00,0x00,0x00,0xc7,0x44,0x24,0x20,0x05,0x00,0x00,0x00};
            const unsigned char bind[]={0xba,0x28,0x09,0x00,0x00,0x49,0x0f,0x45,0xd4,0x45,0x33,0xc0,0x8b,0x14,0x2a,0xff,0x90,0x88,0x00,0x00,0x00};
            if(!paths||!actual||!draw||!ui||
               (uintptr_t)paths-(uintptr_t)unified!=0x326d0||
               (uintptr_t)actual-(uintptr_t)unified!=0x6c5d0||
               (uintptr_t)draw-(uintptr_t)unified!=0x6c690||
               (uintptr_t)ui-(uintptr_t)unified!=0xec90||
               !entry_prefix_matches("GameRenderer::RenderPaths",paths,0x16fa50,paths_prefix,sizeof paths_prefix)||
               !entry_prefix_matches("Render::ActualDrawCall",actual,0x1a9950,actual_prefix,sizeof actual_prefix)||
               !direct_call(ui+0x1ee,paths)||
               !direct_call(draw+0x7b,actual))return false;
            const unsigned char *call=paths+0xe4e;
            if(memcmp(paths+0xc89,(const unsigned char[]){0x41,0xbc,0x24,0x09,0x00,0x00},6)||
               memcmp(paths+0xe0f,bind,sizeof bind)||
               memcmp(call-sizeof args,args,sizeof args)||!direct_call(call,draw))return false;
            trajectory_return=(uintptr_t)(call+5);
            inlined_paths=false;separate_guarded_paths=true;
            // Two grenade traces: wrapper return RVA 0x15a5aa, inside RenderAreaHighlights.
            // Sound trace: RVA 0x1687cd, outside that scope. Only opt in at the former.
            // 114-B SetUnifiedTextures RVA 0x13d380; verify the rel32 call before use.
            const unsigned char *ring_call=unified+0x1d225;
            if(direct_call(ring_call,draw))grenade_ring_return=(uintptr_t)(ring_call+5);
            api->Log("GIB grenade ring native guard: %s",grenade_ring_return?"passed":"unsupported; original rings retained");
            // 114-B: dedicated visual-only suspicion renderer, called from UI
            // after the mask is ready and drawing through ActualDrawCall.
            const unsigned char *sus=api->ResolveSymbol("GameRenderer::RenderSuspiciousAreas");
            const unsigned char *client=api->ResolveSymbol("Render::DrawClientSideBuffer");
            const unsigned char sp[]={0x48,0x8b,0xc4,0x57,0x48,0x81,0xec,0xc0,0x01,0x00,0x00};
            // The client-side wrapper may tail-jump to ActualDrawCall. Verify
            // the rel32 target at the exact audited instruction in either case.
            unsigned checks=0;
            if(sus&&client&&
               (uintptr_t)sus+0x1c90==(uintptr_t)unified&&
               (uintptr_t)client-(uintptr_t)unified==0x6c8f0){
                checks|=1;
                if(!memcmp(sus,sp,sizeof sp))checks|=2;
                if(direct_call(ui+0x13a,sus))checks|=4;
                if(direct_call(sus+0x419,client))checks|=8;
                if(client[0x16e]==0xe8||client[0x16e]==0xe9){
                    int32_t rel;memcpy(&rel,client+0x16f,4);
                    if(client+0x173+rel==actual)checks|=16;
                }
                api->Log("GIB suspicion native guard: checks=0x%x wrapper opcode=0x%x",checks,(unsigned)client[0x16e]);
            }else api->Log("GIB suspicion native guard: address mismatch sus=%p client=%p unified=%p",(void*)sus,(void*)client,(void*)unified);
            suspicion_supported=checks==31;
            const unsigned char *batch=api->ResolveSymbol("RenderObjectsBatches");
            const unsigned char *blend=api->ResolveSymbol("GameRenderer::RenderSceneBlendAndEffects");
            if(batch_suspicion_contract(unified,batch,blend,draw))batch_suspicion_return=(uintptr_t)(batch+0x481);
            api->Log("GIB batch suspicion native guard: %s",batch_suspicion_return?"passed":"unsupported");
            return true;
        }
    }
    if(inlined_paths){
        // 1.13/initial 1.14 inline RenderPaths into RenderSceneUI. Only the call after
        // binding m_grenadePathTexture draws the grenade trajectory.
        const unsigned char *call=unified+(version==114?(0x159866-0x1454a0):(0x159736-0x145380));
        if(version==114){
            // Guard the native argument setup immediately before the exact 114 draw call.
            const unsigned char args[]={0x0f,0x95,0xc2,0x45,0x33,0xc0,0xc7,0x44,0x24,0x28,0x01,0x00,0x00,0x00,0xc7,0x44,0x24,0x20,0x05,0x00,0x00,0x00};
            if(memcmp(call-sizeof args,args,sizeof args))return false;
        }
        const void *draw=api->ResolveSymbol("Render::DrawVertexArray");
        if(!draw||call[0]!=0xe8)return false;
        memcpy(&displacement,call+1,sizeof displacement);
        if(call+5+displacement!=draw)return false;
        trajectory_return=(uintptr_t)(call+5);
    }
    return true;
}
static bool hook_draws(void){
    if(modern_115)return hook_draws_115();
    if(separate_guarded_paths)return hook("Render::DrawVertexArray",trajectory_pre,trajectory_post)&&
                                    hook("Render::ActualDrawCall",draw_pre,draw_post)&&
                                    hook("GameRenderer::RenderPaths",paths_pre,paths_post);
    if(!inlined_paths)return hook("Render::ActualDrawCall",draw_pre,draw_post)&&
                       hook("GameRenderer::RenderPaths",paths_pre,paths_post);
    // ActualDrawCall was inlined. The two FOV passes and the area and throw
    // shaders submit through these native wrappers. The inlined sound circle
    // uses its separate shader and does not consume the mask.
    return hook("Render::DrawVertexArray",draw_pre,draw_post)&&
           hook("Render::DrawClientSideBuffer",draw_pre,draw_post);
}
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *a,const DK2ML_PluginInfo *info){
    (void)info;api=a;
    uint32_t version=api->GetGameVersion();
    if(version!=112&&version!=113&&version!=114&&version!=115)return 1;
    if(!configure_renderer(version)){
        api->Log("Going In Blind Extension renderer layout mismatch on %u",version);
        return 1;
    }
    wall_render_roofs=api->ResolveSymbol("RenderRoofsMasks");
    shader_source_target=modern_115?api->ResolveSymbol("CShaderManager::AppendShaderAndIncludes"):api->ResolveSymbol("sShaderProgram::GetShaderText");shader_source_registered=false;
    if(!wall_render_roofs||!shader_source_target||!api->Subscribe||api->GetFieldOffset("sShaderProgram","inModelMatrix")!=0x10)return 1;
    if(!module_enable_init(api,&enable_setting,"Enable Going In Blind Extension",changed)||
       !hook("RenderRoofsMasks",roofs_pre,roofs_post)||!hook("GameRenderer::RenderSceneSolid",solid_pre,solid_post)||!hook("GameRenderer::RenderSceneBlendAndEffects",blend_pre,blend_post)||!hook("RenderObjectsBatches",batch_pre,batch_post)||!hook_draws()||!hook("GameRenderer::RenderAreaHighlights",areas_pre,areas_post)||!hook("GameRenderer::RenderSceneUI",ui_pre,ui_post))return 1;
    if(suspicion_supported&&!hook("GameRenderer::RenderSuspiciousAreas",suspicion_pre,suspicion_post)){
        suspicion_supported=false;
        api->Log("GIB suspicion zone masking unavailable: visual hook failed; vanilla zones retained.");
    }
    if(modern_115){
        configure_shader_registry_115();
    }else if(suspicion_supported){
        const unsigned char *unified=api->ResolveSymbol("GameRenderer::SetUnifiedTextures");
        const unsigned char *vol=api->ResolveSymbol("GameRenderer::RenderVolumetricHumanFOV");
        const unsigned char *request=api->ResolveSymbol("CShaderManager::RequestShader");
        const unsigned char rp[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57};
        const unsigned char table_code[]={0x48,0x8b,0x05,0x24,0x3a,0xef,0x00,0x85,0xd2,0x78,0x15,0x3b,0x90,0x48,0x00,0x02,0x00,0x7d,0x0d,0x48,0x8b,0x80,0x40,0x00,0x02,0x00,0x48,0x8d,0x14,0xd0,0xeb,0x07,0x48,0x8b,0x90,0x40,0x00,0x02,0x00,0x48,0x8b,0x1a,0x8b,0x0b};
        batch_shader_manager_global=NULL;memset(batch_shader_records,0,sizeof batch_shader_records);
        if(unified&&vol&&request&&(uintptr_t)vol-(uintptr_t)unified==0x9f90&&
           (uintptr_t)request-(uintptr_t)unified==0x74e30&&entry_prefix_matches("CShaderManager::RequestShader",request,0x1b21b0,rp,sizeof rp)&&
           !memcmp(vol+0x4d,table_code,sizeof table_code)){
            int32_t rel;memcpy(&rel,vol+0x50,sizeof rel);batch_shader_manager_global=vol+0x54+rel;
            if(hook("CShaderManager::RequestShader",batch_shader_request_pre,batch_shader_request_post)){
                batch_suspicion_supported=batch_suspicion_return!=0;
            }else batch_shader_manager_global=NULL;
        }
        if(!batch_shader_manager_global)api->Log("GIB batch suspicion shader selector unavailable; batch masking disabled");
    }
    /* Temporary manual pixel attribution from the verified ring trace.
       Failure to install this optional diagnostic never disables GIBe. */
    if(modern_115){
        if(verified115("GameRenderer::RenderGame",0x157700,(const unsigned char[]){0x40,0x55,0x53,0x57,0x48,0x8d,0x6c,0x24,0xa0,0x48,0x81,0xec,0x60,0x01,0,0},16)&&hook("GameRenderer::RenderGame",suspicion_trace_game_pre,suspicion_trace_game_post))
            api->Log("GIB PIXEL diagnostic ready: hover tinted concealed wall and press Ctrl+Alt+F9");
        else api->Log("GIB PIXEL diagnostic unavailable on 115");
    }else if(separate_guarded_paths){
        const unsigned char *game=api->ResolveSymbol("GameRenderer::RenderGame");
        const unsigned char *unified=api->ResolveSymbol("GameRenderer::SetUnifiedTextures");
        if(game&&unified&&(uintptr_t)game-(uintptr_t)unified==0x79d0&&hook("GameRenderer::RenderGame",suspicion_trace_game_pre,suspicion_trace_game_post))
            api->Log("GIB PIXEL diagnostic ready: hover tinted concealed wall and press Ctrl+Alt+F9");
        else api->Log("GIB PIXEL diagnostic unavailable: RenderGame contract not matched");
    }
    if(api->Subscribe(DK2ML_EVENT_PLUGINS_LOADED,shader_plugins_loaded,NULL)!=DK2ML_OK)return 1;
    if(map_space_renderer()&&!native115_offline){
        if(edge_debug_init())api->Log("GIB edge debug: Ctrl+Alt+F10 opens 0-50 cm live grenade mask slider (default 25 cm)");
        else api->Log("GIB edge debug slider unavailable; default radius retained");
    }
    api->Log("GIB batch suspicion masking %s",batch_suspicion_supported?"enabled":"unsupported");
    api->Log("GIB grenade ring masking %s",grenade_ring_return?"enabled":"unsupported");
    /* SDK SymTest v2.0.2 only calls init and never dispatches events.
       Exercise the same deferred hook registration through its stubs in
       the separately mapped image, not in the live game. */
    if(modern_115&&native115_offline){
        api->Log("GIB 115 offline initialization: checking deferred shader hook registration through SDK tester; no game code executed");
        shader_plugins_loaded(NULL,NULL);
        if(!shader_source_registered)return 1;
    }else if(!modern_115)log_ready(version);
    return 0;
}
