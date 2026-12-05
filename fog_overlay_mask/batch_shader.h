#pragma once
/* Production shader selection: retain the exact native manager, shader paths
   and flag match validated by 0.9.12-dev. No GL queries, pixel readbacks,
   shader-source export or diagnostic hooks. */
static const unsigned char *batch_shader_manager_global;
static struct {char vertex[160],fragment[160];uint64_t flags;} batch_shader_records[4096];
// The 0.9.11 runtime trace attributed the leak to this exact native variant.
static bool batch_shader_matches(uint16_t handle){
    return handle<sizeof batch_shader_records/sizeof batch_shader_records[0]&&
        batch_shader_records[handle].flags==0x1400000ull&&
        !strcmp(batch_shader_records[handle].vertex,"data/shaders/unified.vert")&&
        !strcmp(batch_shader_records[handle].fragment,"data/shaders/unified.frag");
}
static bool batch_shader_read(const void *src,void *dst,size_t bytes){
    SIZE_T read=0;return src&&ReadProcessMemory(GetCurrentProcess(),src,dst,bytes,&read)&&read==bytes;
}
static int batch_shader_request_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=r->rcx;r->scratch[1]=r->rdx;r->scratch[2]=r->r8;r->scratch[3]=0;
    (void)batch_shader_read((const void*)(uintptr_t)r->r9,&r->scratch[3],sizeof r->scratch[3]);
    return DK2ML_CALL_ORIGINAL;
}
static void batch_shader_request_post(DK2ML_Regs *r,void *u){
    (void)u;uintptr_t manager=0;
    if(!batch_shader_manager_global||!batch_shader_read(batch_shader_manager_global,&manager,sizeof manager)||manager!=r->scratch[0])return;
    uint32_t handle=(uint32_t)r->rax;
    if(handle>=sizeof batch_shader_records/sizeof batch_shader_records[0])return;
    const char *vert=(const char*)(uintptr_t)r->scratch[1],*frag=(const char*)(uintptr_t)r->scratch[2];
    snprintf(batch_shader_records[handle].vertex,sizeof batch_shader_records[handle].vertex,"%.159s",vert?vert:"");
    snprintf(batch_shader_records[handle].fragment,sizeof batch_shader_records[handle].fragment,"%.159s",frag?frag:"");
    batch_shader_records[handle].flags=r->scratch[3];
}
