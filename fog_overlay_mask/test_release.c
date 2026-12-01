/* Shipping configuration: old comparison settings cannot re-enable the slow
   route or timing instrumentation; the master checkbox remains persistent. */
#include "fog_mask.c"
#include <assert.h>
static unsigned options;
static DK2ML_Option saved_option;
static unsigned char renderer_code[0x14400]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x05};
static uint32_t version=112;
static unsigned draw_hooks;
static bool bad_texture_offset;
static const wchar_t *config_dir(void){return L"offline-release-config\\";}
static uint32_t game_version(void){return version;}
static void silent_log(const char *fmt,...){(void)fmt;}
static void *resolve(const char *name){
    if(!strcmp(name,"Render::DrawVertexArray"))return renderer_code+0x100;
    if(version>=113&&(!strcmp(name,"Render::ActualDrawCall")||!strcmp(name,"GameRenderer::RenderPaths")))return NULL;
    return renderer_code;
}
static int32_t field(const char *type,const char *name){
    if(!strcmp(type,"GameRenderer")&&!strcmp(name,"m_grenadePathTexture"))return bad_texture_offset?-1:(version==114?0x924:(version==113?0x920:0x8d8));
    if(!strcmp(type,"Texture")&&!strcmp(name,"id"))return 0;
    if(!strcmp(type,"sShaderProgram")&&!strcmp(name,"inModelMatrix"))return 0x10;
    return -1;
}
static DK2ML_Status create(void *p,DK2ML_PreFn pre,DK2ML_PostFn post,void *u){(void)p;(void)post;(void)u;if(pre==draw_pre)draw_hooks++;return DK2ML_OK;}
static DK2ML_Status enable(void *p){(void)p;return DK2ML_OK;}
static DK2ML_Status option(const DK2ML_Option *o){assert(o->type==DK2ML_OPTION_BOOL&&!strcmp(o->label,"Enable Going In Blind Extension"));saved_option=*o;options++;return DK2ML_OK;}
int main(void){
    assert(FOM_DIRECT_MODE&&FOM_FAST_ROOF);assert(perf_begin(P_ROOF)==-1&&perf_cpu_begin()==0);
    CreateDirectoryW(config_dir(),NULL);const wchar_t *path=L"offline-release-config\\settings.ini";
    assert(WritePrivateProfileStringW(L"Performance",L"DirectRoofMask",L"0",path));assert(WritePrivateProfileStringW(L"Performance",L"FastWallMask",L"0",path));assert(WritePrivateProfileStringW(L"Performance",L"RecordTimings",L"1",path));assert(WritePrivateProfileStringW(L"Module",L"Enabled",L"0",path));
    DK2ML_API a={0};a.GetConfigDir=config_dir;a.GetGameVersion=game_version;a.Log=silent_log;a.ResolveSymbol=resolve;a.GetFieldOffset=field;a.CreateSafeHook=create;a.EnableHook=enable;a.AddOption=option;
    assert(DK2ML_PluginInit(&a,NULL)==0&&options==1&&draw_hooks==1&&!enable_setting.value&&FOM_DIRECT_MODE&&FOM_FAST_ROOF);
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
    version=115;
    options=draw_hooks=0;
    assert(DK2ML_PluginInit(&a,NULL)!=0&&options==0&&draw_hooks==0);
    puts("PASS 114 renderer guards: reject wrong texture offset, call context, target and unsupported version before hooking");
    WritePrivateProfileStringW(NULL,NULL,NULL,path);DeleteFileW(path);RemoveDirectoryW(config_dir());
    puts("PASS shipping configuration: only master setting, persisted enable/disable, old performance settings ignored, roof/fast paths built in, no live profiler");return 0;
}
