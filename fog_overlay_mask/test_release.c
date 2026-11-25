/* Shipping configuration: old comparison settings cannot re-enable the slow
   route or timing instrumentation; the master checkbox remains persistent. */
#include "fog_mask.c"
#include <assert.h>
static unsigned options;
static DK2ML_Option saved_option;
static unsigned char unified_stub[13]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x05,0,0,0,0};
static const wchar_t *config_dir(void){return L"offline-release-config\\";}
static uint32_t game_version(void){return 112;}
static void silent_log(const char *fmt,...){(void)fmt;}
static void *resolve(const char *name){(void)name;return unified_stub;}
static int32_t field(const char *type,const char *name){
    if(!strcmp(type,"GameRenderer")&&!strcmp(name,"m_grenadePathTexture"))return 0x8d8;
    if(!strcmp(type,"Texture")&&!strcmp(name,"id"))return 0;
    if(!strcmp(type,"sShaderProgram")&&!strcmp(name,"inModelMatrix"))return 0x10;
    return -1;
}
static DK2ML_Status create(void *p,DK2ML_PreFn pre,DK2ML_PostFn post,void *u){(void)p;(void)pre;(void)post;(void)u;return DK2ML_OK;}
static DK2ML_Status enable(void *p){(void)p;return DK2ML_OK;}
static DK2ML_Status option(const DK2ML_Option *o){assert(o->type==DK2ML_OPTION_BOOL&&!strcmp(o->label,"Enable Going In Blind Extension"));saved_option=*o;options++;return DK2ML_OK;}
int main(void){
    assert(FOM_DIRECT_MODE&&FOM_FAST_ROOF);assert(perf_begin(P_ROOF)==-1&&perf_cpu_begin()==0);
    CreateDirectoryW(config_dir(),NULL);const wchar_t *path=L"offline-release-config\\settings.ini";
    assert(WritePrivateProfileStringW(L"Performance",L"DirectRoofMask",L"0",path));assert(WritePrivateProfileStringW(L"Performance",L"FastWallMask",L"0",path));assert(WritePrivateProfileStringW(L"Performance",L"RecordTimings",L"1",path));assert(WritePrivateProfileStringW(L"Module",L"Enabled",L"0",path));
    DK2ML_API a={0};a.GetConfigDir=config_dir;a.GetGameVersion=game_version;a.Log=silent_log;a.ResolveSymbol=resolve;a.GetFieldOffset=field;a.CreateSafeHook=create;a.EnableHook=enable;a.AddOption=option;
    assert(DK2ML_PluginInit(&a,NULL)==0&&options==1&&!enable_setting.value&&FOM_DIRECT_MODE&&FOM_FAST_ROOF);
    *(bool*)saved_option.value=true;saved_option.onChange(&saved_option,saved_option.user);assert(GetPrivateProfileIntW(L"Module",L"Enabled",0,path)==1);
    *(bool*)saved_option.value=false;saved_option.onChange(&saved_option,saved_option.user);assert(GetPrivateProfileIntW(L"Module",L"Enabled",1,path)==0);
    WritePrivateProfileStringW(NULL,NULL,NULL,path);DeleteFileW(path);RemoveDirectoryW(config_dir());
    puts("PASS shipping configuration: only master setting, persisted enable/disable, old performance settings ignored, roof/fast paths built in, no live profiler");return 0;
}
