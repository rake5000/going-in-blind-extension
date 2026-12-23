#pragma once
/* Steam 27417332, evidence pinned in dk2-symbol-checks 78a6a025.
   Exact PE identity and live call windows; shared safe-hook entry fallback
   is the same one used on 114-B. No AA or multiplayer restrictions. */
static const unsigned char *verified115(const char *name,uintptr_t rva,const unsigned char *prefix,size_t n){
    const unsigned char *p=api->ResolveSymbol(name);
    if(!p||(uintptr_t)p!=native115_base+rva||!entry_prefix_matches(name,p,rva,prefix,n)){
        api->Log("GIB 116 native guard failed: %s",name);return NULL;
    }
    return p;
}
#define GIB115_ENTRY(name,rva,...) verified115(name,rva,(const unsigned char[]){__VA_ARGS__},sizeof((const unsigned char[]){__VA_ARGS__}))
static bool window115_matches(uintptr_t rva,const unsigned char *expected,size_t n){
    const unsigned char *actual=(const unsigned char*)(native115_base+rva);
    for(size_t i=0;i<n;i++){
        if(actual[i]!=expected[i]){
            api->Log("GIB 116 native guard: window RVA 0x%x byte +0x%x expected %02x actual %02x",
                     (unsigned)rva,(unsigned)i,(unsigned)expected[i],(unsigned)actual[i]);
            return false;
        }
    }
    return true;
}
static bool call115_matches(uintptr_t rva,const void *target){
    if(direct_call((const unsigned char*)(native115_base+rva),target))return true;
    api->Log("GIB 116 native guard: direct call RVA 0x%x expected target RVA 0x%x",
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
    return base&&gib_image_header(base,&nt)&&nt.FileHeader.TimeDateStamp==0x6b2bada8&&nt.OptionalHeader.SizeOfImage==0x1586000;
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
        api->Log("GIB 116 native guard: mapped game symbol unavailable");return false;
    }
    const unsigned char *base=(const unsigned char*)mapping.AllocationBase;
    HMODULE game=GetModuleHandleW(L"DoorKickers2.exe");
    if((game&&(uintptr_t)game!=(uintptr_t)base)||(uintptr_t)anchor!=(uintptr_t)base+0x154970||!image_identity_115(base)){
        api->Log("GIB 116 native guard: mapped executable identity mismatch");return false;
    }
    native115_base=(uintptr_t)base;
    native115_offline=native115_base!=(uintptr_t)GetModuleHandleW(NULL);
    api->Log("GIB 116 native guard: exact mapped PE identity (%s)",native115_offline?"offline image":"live game");
    grenade_texture_offset=api->GetFieldOffset("GameRenderer","m_grenadePathTexture");
    if(grenade_texture_offset!=0x924||api->GetFieldOffset("Texture","id")!=0||
       api->GetFieldOffset("sShaderProgram","vertexShader")!=0x2d8||
       api->GetFieldOffset("sShaderProgram","fragmentShader")!=0x2f0)return false;
    const unsigned char *unified=GIB115_ENTRY("GameRenderer::SetUnifiedTextures",0x154970,0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x05,0x33,0x1e,0x76,0x00);
    const unsigned char *paths=GIB115_ENTRY("GameRenderer::RenderPaths",0x18ad20,0x4c,0x8b,0xdc,0x41,0x56,0x48,0x81,0xec,0x30,0x01,0x00,0x00,0x83,0x79,0x3c,0x00);
    const unsigned char *vertex=GIB115_ENTRY("Render::DrawVertexArray",0x1c9b90,0x40,0x53,0x55,0x56,0x57,0x48,0x83,0xec,0x38,0x41,0x8b,0xe8,0x41,0x8b,0xf1);
    const unsigned char *client=GIB115_ENTRY("Render::DrawClientSideBuffer",0x1c9ed0,0x44,0x89,0x44,0x24,0x18,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57);
    const unsigned char *build=GIB115_ENTRY("sShaderProgram::Build",0x1d0ff0,0x48,0x89,0x5c,0x24,0x20,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57);
    const unsigned char *append=GIB115_ENTRY("CShaderManager::AppendShaderAndIncludes",0x1d1f90,0x40,0x53,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0x30,0x0a,0x00,0x00,0x48,0x8b,0x05,0x5a,0x17,0x6e,0x00);
    const unsigned char *roofs=GIB115_ENTRY("RenderRoofsMasks",0x153290,0x4c,0x8b,0xdc,0x53,0x57,0x41,0x54,0x41,0x57,0x48,0x83,0xec,0x78,0x48,0x8b,0x05,0x5c,0x04,0x76,0x00);
    const unsigned char *solid=GIB115_ENTRY("GameRenderer::RenderSceneSolid",0x163ad0,0x40,0x53,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x28,0x80,0x3d,0x6e,0xd3,0xfa,0x00,0x00);
    const unsigned char *blend=GIB115_ENTRY("GameRenderer::RenderSceneBlendAndEffects",0x163d20,0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8d,0xac,0x24,0x18,0xff,0xff,0xff);
    const unsigned char *batch=GIB115_ENTRY("RenderObjectsBatches",0x153a00,0x48,0x8b,0xc4,0x89,0x50,0x10,0x48,0x81,0xec,0x88,0x00,0x00,0x00);
    const unsigned char *area=GIB115_ENTRY("GameRenderer::RenderAreaHighlights",0x172ec0,0x4c,0x8b,0xdc,0x55,0x41,0x57,0x49,0x8d,0xab,0x08,0xff,0xff,0xff,0x48,0x81,0xec,0xe8,0x01,0x00,0x00);
    const unsigned char *ui=GIB115_ENTRY("GameRenderer::RenderSceneUI",0x1650c0,0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x20);
    if(!unified||!paths||!vertex||!client||!build||!append||!roofs||!solid||!blend||!batch||!area||!ui)return false;
    if(!GIB115_CALL(0x1652dd,paths)||!GIB115_CALL(0x165197,area)||
       !GIB115_CALL(0x15344d,vertex)||!GIB115_CALL(0x172099,roofs)||
       !GIB115_CALL(0x18d19f,client)||!GIB115_CALL(0x18d812,client)||
       !GIB115_CALL(0x1735f8,vertex)||!GIB115_CALL(0x173a44,vertex)||!GIB115_CALL(0x174066,vertex)||
       !GIB115_CALL(0x16415b,client)||
       !GIB115_BYTES(0x1d13b9,0x4c,0x8b,0xcb,0x48,0x8d,0x54,0x24,0x34,0x48,0x8b,0xcf,0xe8,0xc7,0x0b,0x00,0x00,0x8b,0x44,0x24,0x34)||
       !GIB115_BYTES(0x1d15da,0x4c,0x8b,0xcb,0x48,0x8d,0x54,0x24,0x30,0x48,0x8b,0xcf,0xe8,0xa6,0x09,0x00,0x00,0x44,0x8b,0x7c,0x24,0x30)||
       !GIB115_CALL(0x1d13c4,append)||!GIB115_CALL(0x1d15e5,append)||
       !GIB115_BYTES(0x18b835,0x41,0x8b,0x96,0x24,0x09,0x00,0x00,0x48,0x8b,0x40,0x28,0xff,0x15,0xe2,0xe6,0x5e,0x00)||
       !GIB115_BYTES(0x18bc46,0x85,0xdb,0x74,0x13,0x45,0x33,0xc9,0x41,0xb8,0x03,0x14,0x00,0x00,0x8b,0xd6,0xff,0x15,0xdd,0xda,0x5e,0x00,0xeb,0x0b,0x44,0x8b,0xc6,0x33,0xd2,0xff,0x15,0x48,0xda,0x5e,0x00)||
       !GIB115_BYTES(0x173d41,0xff,0x15,0xf1,0x59,0x60,0x00,0xeb,0x1c,0x41,0x8b,0x4c,0xd2,0x24,0xe9,0xfa,0xfe,0xff,0xff,0x41,0x8b,0x4c,0xd2,0x24,0xeb,0x83,0x44,0x8b,0xc7,0x33,0xd2,0xff,0x15,0x4b,0x59,0x60,0x00)){
        api->Log("GIB 116 native guard: required renderer/shader call window mismatch");return false;
    }
    direct_draw_targets[0]=direct115_target(0x18bc55,0x779738,"glDrawElements");
    direct_draw_targets[1]=direct115_target(0x18bc62,0x7796b0,"glDrawArrays");
    if(!direct_draw_targets[0]||!direct_draw_targets[1]||
       direct115_target(0x173d41,0x779738,"glDrawElements")!=direct_draw_targets[0]||
       direct115_target(0x173d5f,0x7796b0,"glDrawArrays")!=direct_draw_targets[1]){
        api->Log("GIB 116 native guard: OpenGL import target mismatch");return false;
    }
    /* SetUnifiedTextures loads the texture manager's vtable from the
       RIP-relative object. Same audited Get slot +0x28 and Texture.id. */
    int32_t rel;memcpy(&rel,unified+9,sizeof rel);render_device=(void*)(unified+13+rel);
    shader_build_target=(void*)build;
    modern_115=true;inlined_paths=false;
    grenade_ring_return=native115_base+0x173d47; /* second dispatch also allowed */
    if(GIB115_CALL(0x1644e2,batch)&&GIB115_CALL(0x153e96,vertex))
        batch_suspicion_return=native115_base+0x153e9b;
    const unsigned char *sus=GIB115_ENTRY("GameRenderer::RenderSuspiciousAreas",0x152de0,0x4c,0x8b,0xdc,0x55,0x57,0x49,0x8d,0xab,0x18,0xff,0xff,0xff,0x48,0x81,0xec,0xd8,0x01,0x00,0x00);
    suspicion_supported=sus&&GIB115_CALL(0x165212,sus)&&GIB115_CALL(0x153261,client);
    api->Log("GIB 116 native guards: shader append, standalone paths, wrapper and direct GL submissions; ring attribution pending graphics validation");
    return true;
}
static bool hook_draws_115(void){
    if(!hook("Render::DrawVertexArray",modern_wrapper_pre,modern_wrapper_post)||
       !hook("Render::DrawClientSideBuffer",modern_wrapper_pre,modern_wrapper_post)||
       !hook("GameRenderer::RenderPaths",paths_pre,paths_post))return false;
    for(unsigned i=0;i<2;i++){
        if(api->CreateSafeHook(direct_draw_targets[i],modern_direct_pre,modern_direct_post,NULL)!=DK2ML_OK||
           api->EnableHook(direct_draw_targets[i])!=DK2ML_OK){
            api->Log("GIB 116 direct OpenGL hook %u unavailable; not ready",i);return false;
        }
    }
    return true;
}
static void configure_shader_registry_115(void){
    request_manager_115=0;batch_shader_manager_global=NULL;memset(batch_shader_records,0,sizeof batch_shader_records);
    const unsigned char *request=GIB115_ENTRY("CShaderManager::RequestShader",0x1d3c20,0x40,0x55,0x53,0x56,0x57,0x41,0x55,0x48,0x8d,0xac,0x24,0x90,0xfb,0xff,0xff);
    if(request&&GIB115_BYTES(0x15fc58,0x3b,0x82,0x48,0x00,0x02,0x00,0x7d,0x10,0x48,0x8b,0xc8,0x48,0x8b,0x82,0x40,0x00,0x02,0x00,0x48,0x8d,0x14,0xc8,0xeb,0x07,0x48,0x8b,0x92,0x40,0x00,0x02,0x00,0x48)){
        batch_shader_manager_global=(const unsigned char*)&request_manager_115;
        if(hook("CShaderManager::RequestShader",batch_shader_request_pre,batch_shader_request115_post))
            batch_suspicion_supported=batch_suspicion_return!=0;
        else batch_shader_manager_global=NULL;
    }
    if(!batch_shader_manager_global)api->Log("GIB 116 shader registry unavailable; native area depth and batch suspicion use existing fallbacks");
}
#undef GIB115_ENTRY
#undef GIB115_BYTES
#undef GIB115_CALL
