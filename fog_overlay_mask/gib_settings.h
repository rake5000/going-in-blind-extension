/* Standalone mission settings, opened from the loader's in-mission Esc menu. */
#pragma once

#define GIB_MENU_TITLE "Going In Blind Extension settings"
#define GIB_DOOR_LABEL "Check doors before revealing lock status"

typedef struct { float x, y; } GibMenuSize;
typedef struct { float r, g, b, a; } GibMenuColor;

static bool gib_menu_open, gib_menu_captured;
static int gib_menu_window_flags, gib_menu_tab_flags;
static int gib_menu_io_offset, gib_menu_mouse_offset, gib_menu_keyboard_offset;
static void **gib_menu_context;
static bool (*gib_menu_begin)(const char *, bool *, int);
static void (*gib_menu_end)(void);
static bool (*gib_menu_begin_tabs)(const char *, int);
static void (*gib_menu_end_tabs)(void);
static bool (*gib_menu_tab)(const char *, bool *, int);
static bool (*gib_menu_checkbox)(const char *, bool *);
static bool (*gib_menu_button)(const char *, const GibMenuSize *);
static void (*gib_menu_same_line)(float, float);
static void (*gib_menu_separator)(void);
static void (*gib_menu_spacing)(void);
static void (*gib_menu_text_colored)(const GibMenuColor *, const char *, ...);

static void gib_save_check_door(const DK2ML_Option *option, void *user)
{
    (void)option;
    (void)user;
    if (!WritePrivateProfileStringW(L"Module", L"CheckDoor", check_door_enabled ? L"1" : L"0",
                                    enable_setting.path)) {
        api->Log("Could not save Check Door setting (%lu)", GetLastError());
    }
}

static void gib_reset_settings(void)
{
    if (!enable_setting.value) {
        enable_setting.value = true;
        module_enable_save(NULL, &enable_setting);
    }
    if (check_door_enabled) {
        check_door_enabled = false;
        gib_save_check_door(NULL, NULL);
    }
}

static void gib_menu_capture(bool capture)
{
    if (capture != gib_menu_captured && api->CaptureGameInput(capture) == DK2ML_OK)
        gib_menu_captured = capture;
}

static void gib_menu_close(void)
{
    gib_menu_open = false;
    gib_menu_capture(false);
}

static bool gib_menu_allowed(void)
{
    return api->IsGameMenuOpen() && !api->IsReplaying();
}

static void gib_menu_toggle(void *item, float x, float y, void *user)
{
    (void)item;
    (void)x;
    (void)y;
    (void)user;
    if (!gib_menu_allowed()) return;
    if (gib_menu_open) gib_menu_close();
    else gib_menu_open = true;
}

static void gib_menu_gui_loaded(const DK2ML_Event *event, void *user)
{
    (void)event;
    (void)user;
    gib_menu_close();
}

static bool gib_menu_wants_input(void)
{
    const unsigned char *context = *gib_menu_context;
    if (!context) return false;
    const unsigned char *io = context + gib_menu_io_offset;
    bool mouse, keyboard;
    memcpy(&mouse, io + gib_menu_mouse_offset, sizeof mouse);
    memcpy(&keyboard, io + gib_menu_keyboard_offset, sizeof keyboard);
    return mouse || keyboard;
}

static void gib_draw_settings(void)
{
    const GibMenuSize automatic = {0, 0};
    const GibMenuColor yellow = {1, 230.0f / 255.0f, 0, 1};
    bool visible = false;
    if (gib_menu_begin_tabs("##gib_settings_tabs", 0)) {
        if (gib_menu_tab("General", NULL, gib_menu_tab_flags)) {
            visible = true;
            gib_menu_spacing();
            gib_menu_separator();
            gib_menu_text_colored(&yellow, "%s", "Going In Blind Extension");
            if (gib_menu_checkbox("Enable Going In Blind Extension", &enable_setting.value))
                module_enable_save(NULL, &enable_setting);
            if (door_discovery_ready && gib_menu_checkbox(GIB_DOOR_LABEL, &check_door_enabled))
                gib_save_check_door(NULL, NULL);
        }
        gib_menu_end_tabs();
    }
    gib_menu_spacing();
    gib_menu_separator();
    gib_menu_spacing();
    if (visible) {
        if (gib_menu_button("Reset this tab", &automatic)) gib_reset_settings();
        gib_menu_same_line(0, -1);
    }
    if (gib_menu_button("Close", &automatic)) gib_menu_open = false;
}

static void gib_menu_frame(const DK2ML_Event *event, void *user)
{
    (void)event;
    (void)user;
    if (!gib_menu_open) {
        gib_menu_capture(false);
        return;
    }
    if (!gib_menu_allowed()) {
        gib_menu_close();
        return;
    }
    if (gib_menu_begin(GIB_MENU_TITLE "###gib_settings", &gib_menu_open, gib_menu_window_flags))
        gib_draw_settings();
    gib_menu_end();
    gib_menu_capture(gib_menu_open && gib_menu_wants_input());
}

static bool gib_register_mission_menu(void)
{
    if (!api->IsGameMenuOpen || !api->IsReplaying || !api->CaptureGameInput || !api->AddMenuButton)
        return false;
    gib_menu_begin = (void *)api->ResolveSymbol("ImGui::Begin");
    gib_menu_end = (void *)api->ResolveSymbol("ImGui::End");
    gib_menu_begin_tabs = (void *)api->ResolveSymbol("ImGui::BeginTabBar");
    gib_menu_end_tabs = (void *)api->ResolveSymbol("ImGui::EndTabBar");
    gib_menu_tab = (void *)api->ResolveSymbol("ImGui::BeginTabItem");
    gib_menu_checkbox = (void *)api->ResolveSymbol("ImGui::Checkbox");
    gib_menu_button = (void *)api->ResolveSymbol("ImGui::Button");
    gib_menu_same_line = (void *)api->ResolveSymbol("ImGui::SameLine");
    gib_menu_separator = (void *)api->ResolveSymbol("ImGui::Separator");
    gib_menu_spacing = (void *)api->ResolveSymbol("ImGui::Spacing");
    gib_menu_text_colored = (void *)api->ResolveSymbol("ImGui::TextColored");
    gib_menu_context = api->ResolveSymbol("GImGui");
    gib_menu_io_offset = api->GetFieldOffset("ImGuiContext", "IO");
    gib_menu_mouse_offset = api->GetFieldOffset("ImGuiIO", "WantCaptureMouse");
    gib_menu_keyboard_offset = api->GetFieldOffset("ImGuiIO", "WantCaptureKeyboard");
    if (!gib_menu_begin || !gib_menu_end || !gib_menu_begin_tabs || !gib_menu_end_tabs || !gib_menu_tab ||
        !gib_menu_checkbox || !gib_menu_button || !gib_menu_same_line || !gib_menu_separator ||
        !gib_menu_spacing || !gib_menu_text_colored || !gib_menu_context ||
        gib_menu_io_offset < 0 || gib_menu_mouse_offset < 0 || gib_menu_keyboard_offset < 0)
        return false;

    int64_t value;
    if (api->GetEnumValue("ImGuiTabItemFlags_", "ImGuiTabItemFlags_NoPushId", &value) != DK2ML_OK)
        return false;
    gib_menu_tab_flags = (int)value;
    const char *flags[] = {"ImGuiWindowFlags_AlwaysAutoResize", "ImGuiWindowFlags_NoSavedSettings"};
    for (unsigned i = 0; i < sizeof flags / sizeof flags[0]; ++i) {
        if (api->GetEnumValue("ImGuiWindowFlags_", flags[i], &value) != DK2ML_OK) return false;
        gib_menu_window_flags |= (int)value;
    }
    const DK2ML_MenuButton button = {
        .structSize = sizeof button,
        .tooltip = GIB_MENU_TITLE,
        .icon = "data/textures/gui/gibe_settings_normal.tga",
        .iconHover = "data/textures/gui/gibe_settings_hover.tga",
        .onClick = gib_menu_toggle
    };
    return api->Subscribe(DK2ML_EVENT_FRAME, gib_menu_frame, NULL) == DK2ML_OK &&
        api->Subscribe(DK2ML_EVENT_GUI_LOADED, gib_menu_gui_loaded, NULL) == DK2ML_OK &&
        api->AddMenuButton(&button) == DK2ML_OK;
}

static bool gib_settings_init(void)
{
    if (door_discovery_ready) {
        check_door_enabled = GetPrivateProfileIntW(L"Module", L"CheckDoor", 0, enable_setting.path) != 0;
        const DK2ML_Option option = {
            .structSize = sizeof option,
            .type = DK2ML_OPTION_BOOL,
            .label = GIB_DOOR_LABEL,
            .tooltip = "Hide the lock status of closed doors until a friendly trooper reaches interaction range.",
            .value = &check_door_enabled,
            .onChange = gib_save_check_door
        };
        if (api->AddOption(&option) != DK2ML_OK) return false;
    }
    if (!gib_register_mission_menu()) api->Log("GIB mission settings menu unavailable on this build");
    else api->Log("GIB mission settings menu registered");
    return true;
}
#undef GIB_DOOR_LABEL
#undef GIB_MENU_TITLE
