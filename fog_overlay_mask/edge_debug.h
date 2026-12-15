#pragma once
/* Temporary live tuning. Independent of QOL, no config writes or new
   game hooks. The renderer consumes the integer value on each area draw. */
enum { EDGE_RADIUS_DEFAULT_CM=25, EDGE_RADIUS_MAX_CM=50 };
static int edge_radius_cm=EDGE_RADIUS_DEFAULT_CM;
static int edge_radius_clamp(int cm){
    return cm<0?0:cm>EDGE_RADIUS_MAX_CM?EDGE_RADIUS_MAX_CM:cm;
}
static bool edge_debug_open,edge_debug_key;
static int edge_debug_integer_type;
static void **edge_debug_context;
static bool (*edge_debug_begin)(const char*,bool*,int);
static void (*edge_debug_end)(void);
static bool (*edge_debug_slider)(const char*,int,void*,const void*,const void*,const char*,int);
static void edge_debug_frame(const DK2ML_Event *event,void *user){
    (void)event;(void)user;
    bool down=api->IsGameFocused()&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&
        (GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState(VK_F10)&0x8000);
    if(down&&!edge_debug_key)edge_debug_open=!edge_debug_open;
    edge_debug_key=down;
    if(!edge_debug_open||!edge_debug_context||!*edge_debug_context)return;
    if(edge_debug_begin("GIBe - Grenade mask debug",&edge_debug_open,0)){
        const int low=0,high=EDGE_RADIUS_MAX_CM;
        if(edge_debug_slider("Concealment expansion",edge_debug_integer_type,&edge_radius_cm,&low,&high,"%d cm",0))
            edge_radius_cm=edge_radius_clamp(edge_radius_cm);
    }
    edge_debug_end();
}
static bool edge_debug_init(void){
    if(!api->GetEnumValue||!api->IsGameFocused||!api->Subscribe)return false;
    int64_t type=0;
    if(api->GetEnumValue("ImGuiDataType_","ImGuiDataType_S32",&type)!=DK2ML_OK)return false;
    edge_debug_integer_type=(int)type;
    edge_debug_begin=(void*)api->ResolveSymbol("ImGui::Begin");
    edge_debug_end=(void*)api->ResolveSymbol("ImGui::End");
    edge_debug_slider=(void*)api->ResolveSymbol("ImGui::SliderScalar");
    edge_debug_context=api->ResolveSymbol("GImGui");
    if(!edge_debug_begin||!edge_debug_end||!edge_debug_slider||!edge_debug_context)return false;
    edge_debug_open=edge_debug_key=false;
    return api->Subscribe(DK2ML_EVENT_FRAME,edge_debug_frame,NULL)==DK2ML_OK;
}
