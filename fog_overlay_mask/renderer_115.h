#pragma once
/* Steam 27417332, evidence pinned in dk2-symbol-checks 78a6a025.
   Exact PE identity and live call windows; shared safe-hook entry fallback
   is the same one used on 114-B. No AA or multiplayer restrictions. */
static const unsigned char *verified115(const char *name,uintptr_t rva,const unsigned char *prefix,size_t n){
    const unsigned char *p=api->ResolveSymbol(name);
    if(!p||(uintptr_t)p!=native115_base+rva||!entry_prefix_matches(name,p,rva,prefix,n)){
        api->Log("GIB 115 native guard failed: %s",name);return NULL;
    }
    return p;
}
#define GIB115_ENTRY(name,rva,...) verified115(name,rva,(const unsigned char[]){__VA_ARGS__},sizeof((const unsigned char[]){__VA_ARGS__}))
static bool window115_matches(uintptr_t rva,const unsigned char *expected,size_t n){
    const unsigned char *actual=(const unsigned char*)(native115_base+rva);
    for(size_t i=0;i<n;i++){
        if(actual[i]!=expected[i]){
            api->Log("GIB 115 native guard: window RVA 0x%x byte +0x%x expected %02x actual %02x",
                     (unsigned)rva,(unsigned)i,(unsigned)expected[i],(unsigned)actual[i]);
            return false;
        }
    }
    return true;
}
static bool call115_matches(uintptr_t rva,const void *target){
    if(direct_call((const unsigned char*)(native115_base+rva),target))return true;
    api->Log("GIB 115 native guard: direct call RVA 0x%x expected target RVA 0x%x",
             (unsigned)rva,(unsigned)((uintptr_t)target-native115_base));
    return false;
}
#define GIB115_BYTES(rva,...) window115_matches(rva,(const unsigned char[]){__VA_ARGS__},sizeof((const unsigned char[]){__VA_ARGS__}))
#define GIB115_CALL(rva,target) call115_matches(rva,target)
/* SymTest maps the game EXE with DONT_RESOLVE_DLL_REFERENCES, so
   GetModuleHandleW(NULL) is the tester and game IAT entries are unbound.
   Derive the mapped game image from a verified symbol in both hosts. */
static bool image_identity_115(const unsigned char *base){
    IMAGE_NT_HEADERS64 nt;
    return base&&gib_image_header(base,&nt)&&nt.FileHeader.TimeDateStamp==0x6b212e63&&nt.OptionalHeader.SizeOfImage==0x155d000;
}
static bool direct115_slot_matches(const unsigned char *call,uintptr_t call_rva,uintptr_t expected_slot){
    int32_t rel;
    if(call[0]!=0xff||call[1]!=0x15)return false;
    memcpy(&rel,call+2,sizeof rel);
    return call_rva+6+rel==expected_slot;
}
static void *direct115_target(uintptr_t call_rva,uintptr_t expected_slot,const char *name){
    const unsigned char *call=(const unsigned char*)(native115_base+call_rva);
    if(!direct115_slot_matches(call,call_rva,expected_slot))return NULL;
    HMODULE gl=GetModuleHandleW(L"opengl32.dll");
    void *exported=gl?(void*)GetProcAddress(gl,name):NULL;
    if(!exported)return NULL;
    /* Offline verify the exact native call and IAT slot; the DLL's own
       OpenGL import supplies the named target for the SDK's hook stub.
       In the game the slot must also resolve to that real export. */
    if(!native115_offline){
        void *target=NULL;
        if(!batch_shader_read((const void*)(native115_base+expected_slot),&target,sizeof target)||target!=exported)return NULL;
    }
    return exported;
}
static bool configure_renderer_115(void){
    const unsigned char *anchor=api->ResolveSymbol("GameRenderer::SetUnifiedTextures");
    MEMORY_BASIC_INFORMATION mapping={0};
    if(!anchor||!VirtualQuery(anchor,&mapping,sizeof mapping)||mapping.Type!=MEM_IMAGE){
        api->Log("GIB 115 native guard: mapped game symbol unavailable");return false;
    }
    const unsigned char *base=(const unsigned char*)mapping.AllocationBase;
    HMODULE game=GetModuleHandleW(L"DoorKickers2.exe");
    if((game&&(uintptr_t)game!=(uintptr_t)base)||(uintptr_t)anchor!=(uintptr_t)base+0x14f900||!image_identity_115(base)){
        api->Log("GIB 115 native guard: mapped executable identity mismatch");return false;
    }
    native115_base=(uintptr_t)base;
    native115_offline=native115_base!=(uintptr_t)GetModuleHandleW(NULL);
    api->Log("GIB 115 native guard: exact mapped PE identity (%s)",native115_offline?"offline image":"live game");
    grenade_texture_offset=api->GetFieldOffset("GameRenderer","m_grenadePathTexture");
    if(grenade_texture_offset!=0x924||api->GetFieldOffset("Texture","id")!=0||
       api->GetFieldOffset("sShaderProgram","vertexShader")!=0x2d8||
       api->GetFieldOffset("sShaderProgram","fragmentShader")!=0x2f0)return false;
    const unsigned char *unified=GIB115_ENTRY("GameRenderer::SetUnifiedTextures",0x14f900,0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x05,0x03,0x4d,0x74,0);
    const unsigned char *paths=GIB115_ENTRY("GameRenderer::RenderPaths",0x184740,0x4c,0x8b,0xdc,0x49,0x89,0x4b,0x08,0x55,0x48,0x81,0xec,0x30,0x01,0,0);
    const unsigned char *vertex=GIB115_ENTRY("Render::DrawVertexArray",0x1c1c50,0x40,0x53,0x55,0x56,0x57,0x48,0x83,0xec,0x38,0x41,0x8b,0xe8,0x41,0x8b,0xf1);
    const unsigned char *client=GIB115_ENTRY("Render::DrawClientSideBuffer",0x1c1f40,0x44,0x89,0x44,0x24,0x18,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57);
    const unsigned char *build=GIB115_ENTRY("sShaderProgram::Build",0x1c8ca0,0x48,0x89,0x5c,0x24,0x08,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57);
    const unsigned char *append=GIB115_ENTRY("CShaderManager::AppendShaderAndIncludes",0x1c9b90,0x48,0x89,0x74,0x24,0x18,0x4c,0x89,0x74,0x24,0x20,0x41,0x57,0x48,0x81,0xec,0x20,0x0a,0,0);
    const unsigned char *roofs=GIB115_ENTRY("RenderRoofsMasks",0x14e4b0,0x48,0x8b,0xc4,0x48,0x89,0x58,0x20,0x57,0x41,0x54,0x41,0x57,0x48,0x83,0xec,0x60);
    const unsigned char *solid=GIB115_ENTRY("GameRenderer::RenderSceneSolid",0x15e410,0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x38);
    const unsigned char *blend=GIB115_ENTRY("GameRenderer::RenderSceneBlendAndEffects",0x15e690,0x48,0x8b,0xc4,0x48,0x89,0x58,0x18,0x48,0x89,0x48,0x08,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56);
    const unsigned char *batch=GIB115_ENTRY("RenderObjectsBatches",0x14ecb0,0x48,0x8b,0xc4,0x89,0x50,0x10,0x48,0x81,0xec,0x88,0,0,0);
    const unsigned char *area=GIB115_ENTRY("GameRenderer::RenderAreaHighlights",0x16d390,0x48,0x8b,0xc4,0x55,0x41,0x57,0x48,0x8d,0xa8,0x18,0xff,0xff,0xff,0x48,0x81,0xec,0xd8,0x01,0,0);
    const unsigned char *ui=GIB115_ENTRY("GameRenderer::RenderSceneUI",0x15f9a0,0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x20);
    if(!unified||!paths||!vertex||!client||!build||!append||!roofs||!solid||!blend||!batch||!area||!ui)return false;
    if(!GIB115_CALL(0x15fba6,paths)||!GIB115_CALL(0x15fa70,area)||
       !GIB115_CALL(0x14e65a,vertex)||!GIB115_CALL(0x16c5a6,roofs)||
       !GIB115_CALL(0x186b36,client)||!GIB115_CALL(0x187149,client)||
       !GIB115_CALL(0x16dab7,vertex)||!GIB115_CALL(0x16ded2,vertex)||!GIB115_CALL(0x16e4de,vertex)||
       !GIB115_CALL(0x15ea90,client)||
       !GIB115_BYTES(0x1c901d,0x4c,0x8b,0xcb,0x48,0x8d,0x95,0xd8,0,0,0,0x48,0x8b,0xcf,0xe8,0x61,0x0b,0,0,0x8b,0x85,0xd8,0,0,0)||
       !GIB115_BYTES(0x1c923e,0x4c,0x8b,0xcb,0x48,0x8d,0x95,0xc8,0,0,0,0x48,0x8b,0xcf,0xe8,0x40,0x09,0,0,0x44,0x8b,0xbd,0xc8,0,0,0)||
       !GIB115_CALL(0x1c902a,append)||!GIB115_CALL(0x1c924b,append)||
       !GIB115_BYTES(0x185224,0x8b,0x95,0x24,0x09,0,0,0xff,0x50,0x28)||
       !GIB115_BYTES(0x185652,0x85,0xed,0x74,0x13,0x45,0x33,0xc9,0x41,0xb8,0x03,0x14,0,0,0x8b,0xd7,0xff,0x15,0x11,0x31,0x5e,0,0xeb,0x0b,0x44,0x8b,0xc7,0x33,0xd2,0xff,0x15,0x0c,0x31,0x5e,0)||
       !GIB115_BYTES(0x16e1eb,0xff,0x15,0x87,0xa5,0x5f,0,0xeb,0x0b,0x44,0x8b,0xc3,0x33,0xd2,0xff,0x15,0x82,0xa5,0x5f,0)){
        api->Log("GIB 115 native guard: required renderer/shader call window mismatch");return false;
    }
    direct_draw_targets[0]=direct115_target(0x185661,0x768778,"glDrawElements");
    direct_draw_targets[1]=direct115_target(0x18566e,0x768780,"glDrawArrays");
    if(!direct_draw_targets[0]||!direct_draw_targets[1]||
       direct115_target(0x16e1eb,0x768778,"glDrawElements")!=direct_draw_targets[0]||
       direct115_target(0x16e1f8,0x768780,"glDrawArrays")!=direct_draw_targets[1]){
        api->Log("GIB 115 native guard: OpenGL import target mismatch");return false;
    }
    /* SetUnifiedTextures loads the texture manager's vtable from the
       RIP-relative object. Same audited Get slot +0x28 and Texture.id. */
    int32_t rel;memcpy(&rel,unified+9,sizeof rel);render_device=(void*)(unified+13+rel);
    shader_build_target=(void*)build;
    modern_115=true;inlined_paths=false;
    grenade_ring_return=native115_base+0x16e1f1; /* second dispatch also allowed */
    if(GIB115_CALL(0x15ee2b,batch)&&GIB115_CALL(0x14f0ff,vertex))
        batch_suspicion_return=native115_base+0x14f104;
    const unsigned char *sus=GIB115_ENTRY("GameRenderer::RenderSuspiciousAreas",0x14e080,0x48,0x8b,0xc4,0x48,0x89,0x78,0x20,0x55,0x48,0x8d,0xa8,0x48,0xff,0xff,0xff);
    suspicion_supported=sus&&GIB115_CALL(0x15faeb,sus)&&GIB115_CALL(0x14e488,client);
    api->Log("GIB 115 native guards: shader append, standalone paths, wrapper and direct GL submissions; ring attribution pending graphics validation");
    return true;
}
static bool hook_draws_115(void){
    if(!hook("Render::DrawVertexArray",modern_wrapper_pre,modern_wrapper_post)||
       !hook("Render::DrawClientSideBuffer",modern_wrapper_pre,modern_wrapper_post)||
       !hook("GameRenderer::RenderPaths",paths_pre,paths_post))return false;
    for(unsigned i=0;i<2;i++){
        if(api->CreateSafeHook(direct_draw_targets[i],modern_direct_pre,modern_direct_post,NULL)!=DK2ML_OK||
           api->EnableHook(direct_draw_targets[i])!=DK2ML_OK){
            api->Log("GIB 115 direct OpenGL hook %u unavailable; not ready",i);return false;
        }
    }
    return true;
}
static void configure_shader_registry_115(void){
    request_manager_115=0;batch_shader_manager_global=NULL;memset(batch_shader_records,0,sizeof batch_shader_records);
    const unsigned char *request=GIB115_ENTRY("CShaderManager::RequestShader",0x1cb680,0x40,0x55,0x53,0x56,0x57,0x41,0x55,0x48,0x8d,0xac,0x24,0xb0,0xfb,0xff,0xff);
    if(request&&GIB115_BYTES(0x15a718,0x3b,0x82,0x48,0,0x02,0,0x7d,0x10,0x48,0x8b,0xc8,0x48,0x8b,0x82,0x40,0,0x02,0,0x48,0x8d,0x14,0xc8,0xeb,0x07,0x48,0x8b,0x92,0x40,0,0x02,0)){
        batch_shader_manager_global=(const unsigned char*)&request_manager_115;
        if(hook("CShaderManager::RequestShader",batch_shader_request_pre,batch_shader_request115_post))
            batch_suspicion_supported=batch_suspicion_return!=0;
        else batch_shader_manager_global=NULL;
    }
    if(!batch_shader_manager_global)api->Log("GIB 115 shader registry unavailable; native area depth and batch suspicion use existing fallbacks");
}
#undef GIB115_ENTRY
#undef GIB115_BYTES
#undef GIB115_CALL
