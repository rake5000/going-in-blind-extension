#pragma once
/* Shared persisted Modloader checkbox. DLLs stay loaded; behaviour is gated. */
typedef struct {
    bool value;
    wchar_t path[32768];
    const DK2ML_API *api;
    void (*changed)(void);
} ModuleEnable;
static void module_enable_save(const DK2ML_Option *option,void *user){
    (void)option;ModuleEnable *state=user;
    if(!WritePrivateProfileStringW(L"Module",L"Enabled",state->value?L"1":L"0",state->path))state->api->Log("Could not save enable setting (%lu)",GetLastError());
    if(state->changed)state->changed();
}
static bool module_enable_init(const DK2ML_API *api,ModuleEnable *state,const char *label,void (*changed)(void)){
    state->api=api;state->changed=changed;
    const wchar_t *dir=api->GetConfigDir();if(!dir||!*dir)return false;
    if(swprintf(state->path,32768,L"%lssettings.ini",dir)<0)return false;
    state->value=GetPrivateProfileIntW(L"Module",L"Enabled",1,state->path)!=0;
    DK2ML_Option option={0};option.structSize=sizeof option;option.type=DK2ML_OPTION_BOOL;
    option.label=label;option.tooltip="Applies immediately and is remembered between game sessions. The DLL remains loaded.";
    option.value=&state->value;option.onChange=module_enable_save;option.user=state;
    return api->AddOption(&option)==DK2ML_OK;
}
