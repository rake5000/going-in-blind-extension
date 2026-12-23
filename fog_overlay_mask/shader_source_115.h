#pragma once
/* DK2 1.15 inlined GetShaderText into Build. The audited call sites append
   the complete stage after defines, before the native CRC/cache lookup. */
static _Thread_local uintptr_t build115_program;
static const char *shader115_names[]={
    "", "fov_mask_falloff.frag","area_highlight.frag","unified.frag",
    "downscaleUI.frag","suspicion_zones.frag","sound_circle.frag","unified.vert"
};
static int build115_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=build115_program;build115_program=(uintptr_t)r->rcx;
    return DK2ML_CALL_ORIGINAL;
}
static void build115_post(DK2ML_Regs *r,void *u){(void)u;build115_program=(uintptr_t)r->scratch[0];}
static int shader115_kind(uintptr_t caller,uintptr_t program){
    if(!program||caller<native115_base)return -1;
    uintptr_t offset=caller-native115_base;
    bool vertex=offset==0x1d13c9;
    if(!vertex&&offset!=0x1d15ea)return -1;
    /* Embedded sShader (24 bytes); filename pointer at +8. Build stores
       heap copies of the vertex/fragment names at these exact offsets. */
    uintptr_t name=0;
    if(!batch_shader_read((const void*)(program+(vertex?0x2e0:0x2f8)),&name,sizeof name)||!name)return -1;
    char path[256];size_t i=0;
    for(;i<sizeof path;i++){
        if(!batch_shader_read((const void*)(name+i),&path[i],1))return -1;
        if(!path[i])break;
    }
    if(i==sizeof path)return -1;
    int kind=patch_kind(path);
    return vertex?(kind==7?kind:-1):(kind>=1&&kind<=6?kind:-1);
}
static int append115_pre(DK2ML_Regs *r,void *u){
    (void)u;r->scratch[0]=0;
    if(!r->stack||!r->rcx||!r->rdx)return DK2ML_CALL_ORIGINAL;
    int kind=shader115_kind((uintptr_t)r->stack[0],build115_program),before=0;
    if(kind<0||!batch_shader_read((const void*)(uintptr_t)r->rdx,&before,sizeof before)||before<0||before>=65536)return DK2ML_CALL_ORIGINAL;
    r->scratch[0]=(unsigned)kind+1;r->scratch[1]=r->rcx;r->scratch[2]=r->rdx;r->scratch[3]=(unsigned)before;
    return DK2ML_CALL_ORIGINAL;
}
static void append115_post(DK2ML_Regs *r,void *u){
    (void)u;if(!r->scratch[0])return;
    int kind=(int)r->scratch[0]-1,length=0;
    char *source=(char*)(uintptr_t)r->scratch[1];int *native_length=(int*)(uintptr_t)r->scratch[2];
    if(!batch_shader_read(native_length,&length,sizeof length)||length<=(int)r->scratch[3]||length>=65536)return;
    /* AppendShaderAndIncludes has fixed 0x10000/0xffff limits, not the
       legacy R8D capacity or RAX length ABI. Work on a terminated copy;
       the native buffer need not yet have a trailing NUL. */
    char *copy=malloc(65536);if(!copy)return;
    if(!batch_shader_read(source,copy,(size_t)length)||memchr(copy,0,(size_t)length)){free(copy);return;}
    copy[length]=0;
    if(!strstr(copy,"#version")||!strstr(copy,"void main")){free(copy);return;}
    int n=patch_shader_text(copy,(size_t)length,65536,kind);
    if(n>length&&n<65536){
        memcpy(source,copy,(size_t)n+1);*native_length=n;live_locations_reset();
        if(!patched[kind]++)api->Log("GIB live coverage: patched %s before shader source CRC (116 append)",shader115_names[kind]);
    }
    free(copy);
}
