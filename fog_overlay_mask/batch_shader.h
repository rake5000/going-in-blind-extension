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

/* The 115 RequestShader receiver is the manager; the return handle and
   table/count fields are independently checked before recording it. Do not
   derive a global from the obsolete 114-B volumetric instruction delta. */
static uintptr_t request_manager_115;
static void batch_shader_request115_post(DK2ML_Regs *r,void *u){
    uintptr_t manager=(uintptr_t)r->scratch[0],table=0,obj=0;
    uint32_t count=0,handle=(uint32_t)r->rax;GLuint program=0;
    if(!manager||!batch_shader_read((const void*)(manager+0x20040),&table,sizeof table)||!table||
       !batch_shader_read((const void*)(manager+0x20048),&count,sizeof count)||count>4096||handle>=count||
       !batch_shader_read((const void*)(table+(uintptr_t)handle*sizeof obj),&obj,sizeof obj)||!obj||
       !batch_shader_read((const void*)obj,&program,sizeof program)||!program)return;
    if(request_manager_115!=manager){
        memset(batch_shader_records,0,sizeof batch_shader_records);request_manager_115=manager;
    }
    batch_shader_request_post(r,u);
}
static bool batch_shader_program_matches(GLuint program){
    uintptr_t manager=0,table=0;uint32_t count=0;
    if(!batch_shader_manager_global||!batch_shader_read(batch_shader_manager_global,&manager,sizeof manager)||!manager||
       !batch_shader_read((const void*)(manager+0x20040),&table,sizeof table)||!table||
       !batch_shader_read((const void*)(manager+0x20048),&count,sizeof count)||count>4096)return false;
    for(uint32_t i=0;i<count;i++){
        if(!batch_shader_matches((uint16_t)i))continue;
        uintptr_t obj=0;GLuint id=0;
        if(batch_shader_read((const void*)(table+(uintptr_t)i*sizeof obj),&obj,sizeof obj)&&obj&&
           batch_shader_read((const void*)obj,&id,sizeof id)&&id==program)return true;
    }
    return false;
}
