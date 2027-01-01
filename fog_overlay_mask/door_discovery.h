/* Door discovery for the signed DK2 1.16 Steam build 27628156. */
#pragma once
#include <stddef.h>
#include <math.h>

enum {
    DOOR_ENTITY_COUNT = 8192,
    DOOR_ENTITY_POOL_COUNT = 12000, // Includes local map props such as frames and thresholds.
    DOOR_ENTITY_POOL_OFFSET = 0x2e8,
    DOOR_ENTITY_TEMPLATE_OFFSET = 0x20,
    DOOR_TEMPLATE_NAME_OFFSET = 0x8,
    DOOR_ORIGIN_OFFSET = 0x6c,
    DOOR_LEFT_OFFSET = 0x78,
    DOOR_OPENED_OFFSET = 0x1f0,
    DOOR_ACTION_OFFSET = 0x1f0,
    DOOR_ACTION_NONE = 0,
    DOOR_ACTION_CHECK_BUTTON = 7,
    DOOR_ACTION_PLANT_CHARGE = 24,
    DOOR_SERVER_ACTION_OFFSET = 0x13c
};

typedef struct {
    uint32_t type, target;
    float direction[3], v1[3], v2[3];
    uint32_t inventory, owner, flags, go_code;
    float origin[3];
    int32_t path_index, extra;
    int16_t wait_time;
} DoorWaypointAction;

_Static_assert(offsetof(DoorWaypointAction, v2) == 0x20, "waypoint vector layout");
_Static_assert(offsetof(DoorWaypointAction, go_code) == 0x38, "waypoint go code layout");
_Static_assert(sizeof(DoorWaypointAction) == 0x54, "waypoint size");

typedef struct {
    uint32_t type;
    unsigned char data[0x3c];
    uint32_t normal, disabled, empty;
    char tooltip[64], empty_tooltip[64], disabled_tooltip[64];
} DoorMenuDefinition;

_Static_assert(sizeof(DoorMenuDefinition) == 0x10c, "waypoint definition size");

#define DOOR_AT(type, object, offset) (*(type *)((unsigned char *)(object) + (offset)))
static const float door_check_tag = -32768.0f;
static bool door_discovery_ready, check_door_enabled;
static int64_t door_running_state;
static unsigned char *door_image;
static void **door_client, **door_potential, **door_humans, **door_texture_manager;
static void *door_get_type;
static uint32_t door_revealed[DOOR_ENTITY_COUNT / 32];
static uint16_t door_frame_ids[DOOR_ENTITY_POOL_COUNT];
static unsigned door_frame_count;
static bool door_frames_scanned, door_frame_geometry_ready;
static uint32_t door_check_normal;
static DoorMenuDefinition door_check_button;
static bool (*door_interaction_range)(int, float, float, void *, float *, float *, float *);
static void *(*door_make_button)(void *, const DoorMenuDefinition *, uint32_t, void *);
static uint32_t (*door_load_texture)(void *, const char *, bool);
static void (*door_set_texture)(void *, uint32_t);
static void (*door_cut_route)(void *, int, float, float, bool *);
static void (*door_cut_human_route)(void *, int, float, float, bool);
static void *(*door_waypoint_owner)(void *);
static const DoorMenuDefinition *(*door_equipment_definition)(const void *);
static bool (*door_base_accepts_equipment)(void *, const void *);
static _Thread_local void *door_passive_marker;
static _Thread_local uint32_t door_request_target;
static _Thread_local unsigned door_menu_unknown;
static _Thread_local unsigned door_wire_depth;
static _Thread_local DoorWaypointAction door_wire_actions[64];

static void *door_entity(uint32_t id)
{
    if (!id || id >= DOOR_ENTITY_COUNT || !*door_client) return NULL;
    void *entity = DOOR_AT(void *, *door_client, DOOR_ENTITY_POOL_OFFSET + id * sizeof(void *));
    if (!entity) return NULL;
    void **vtable = DOOR_AT(void **, entity, 0);
    return vtable[1] == door_get_type ? entity : NULL;
}

static bool door_mission_active(void)
{
    return door_discovery_ready && !api->IsReplaying() && api->GetGameState() == door_running_state;
}

static bool door_active(void)
{
    return enable_setting.value && check_door_enabled && door_mission_active();
}

static bool door_misaligned_with_frame(const void *door)
{
    if (!door_frame_geometry_ready) return false;
    void *const *pool = (void *const *)((const unsigned char *)*door_client + DOOR_ENTITY_POOL_OFFSET);
    if (!door_frames_scanned) {
        for (unsigned i = 1; i < DOOR_ENTITY_POOL_COUNT; ++i) {
            const void *entity = pool[i];
            if (!entity) continue;
            const void *definition = DOOR_AT(void *, entity, DOOR_ENTITY_TEMPLATE_OFFSET);
            if (!definition) continue;
            const char *name = DOOR_AT(const char *, definition, DOOR_TEMPLATE_NAME_OFFSET);
            if (name && (strncmp(name, "door_frame_", 11) == 0 ||
                         strncmp(name, "door_threshold_", 15) == 0))
                door_frame_ids[door_frame_count++] = (uint16_t)i;
        }
        door_frames_scanned = true;
    }

    // Map authors can rotate a leaf away from the frame while leaving its native open flag clear.
    // Use the nearest frame or threshold within 35 cm of the leaf's origin.
    const float *origin = (const float *)((const unsigned char *)door + DOOR_ORIGIN_OFFSET);
    const void *nearest = NULL;
    float nearest_distance = 0.35f * 0.35f;
    for (unsigned i = 0; i < door_frame_count; ++i) {
        const void *frame = pool[door_frame_ids[i]];
        if (!frame) continue;
        const float *position = (const float *)((const unsigned char *)frame + DOOR_ORIGIN_OFFSET);
        float dx = position[0] - origin[0], dy = position[1] - origin[1], dz = position[2] - origin[2];
        float distance = dx * dx + dy * dy + dz * dz;
        if (distance < nearest_distance) {
            nearest = frame;
            nearest_distance = distance;
        }
    }
    if (!nearest) return false;

    const float *leaf_axis = (const float *)((const unsigned char *)door + DOOR_LEFT_OFFSET);
    const float *frame_axis = (const float *)((const unsigned char *)nearest + DOOR_LEFT_OFFSET);
    float dot = leaf_axis[0] * frame_axis[0] + leaf_axis[2] * frame_axis[2];
    float leaf_length_sq = leaf_axis[0] * leaf_axis[0] + leaf_axis[2] * leaf_axis[2];
    float frame_length_sq = frame_axis[0] * frame_axis[0] + frame_axis[2] * frame_axis[2];
    // Squaring the dot product treats a reversed hinge orientation as the same alignment.
    const float cos_two_degrees_sq = 0.998782f;
    return dot * dot < cos_two_degrees_sq * leaf_length_sq * frame_length_sq;
}

static bool door_unknown(uint32_t id)
{
    if (!door_active()) return false;
    const void *door = door_entity(id);
    return door && !(door_revealed[id / 32] & (1u << (id % 32))) &&
        !DOOR_AT(uint8_t, door, DOOR_OPENED_OFFSET) && !door_misaligned_with_frame(door);
}

static bool door_action_type(uint32_t type)
{
    switch (type) {
        case 20: // Kick.
        case 21: // Open.
        case 22: // Close.
        case 26: // Spy camera.
        case 27: // Crowbar.
        case 28: // Feet of steel.
        case 29: // Dynamic hammer.
        case 30: // Pick lock.
        case 31: // Pick machine lock.
        case 34: // Breaching shotgun.
        case 35: // Bolt cutter.
        case 37: // Torch.
            return true;
        default:
            return false;
    }
}

static uint32_t door_checked_target(const DoorWaypointAction *action)
{
    if (action->type != DOOR_ACTION_NONE || action->go_code != 0 ||
        !(action->v2[0] < door_check_tag && action->v2[0] > door_check_tag - DOOR_ENTITY_COUNT))
        return 0;
    float target = door_check_tag - action->v2[0];
    uint32_t id = (uint32_t)target;
    return (float)id == target ? id : 0;
}

static void door_make_check(DoorWaypointAction *action, uint32_t id)
{
    action->type = DOOR_ACTION_NONE;
    action->target = 0;
    action->inventory = 0;
    action->go_code = 0;
    // Use a targetless marker so the server never reserves the door for the checker.
    action->v2[0] = door_check_tag - (float)id;
    action->v2[1] = 0.0f;
    action->v2[2] = 0.0f;
}

static void door_reset(const DK2ML_Event *event, void *user)
{
    (void)event;
    (void)user;
    memset(door_revealed, 0, sizeof door_revealed);
    door_frame_count = 0;
    door_frames_scanned = false;
}

static int door_update(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!door_active()) return DK2ML_CALL_ORIGINAL;
    void *door = (void *)regs->rcx;
    uint32_t id = DOOR_AT(uint32_t, door, 0x10);
    if (!id || id >= DOOR_ENTITY_COUNT || (door_revealed[id / 32] & (1u << (id % 32))))
        return DK2ML_CALL_ORIGINAL;

    // The native helper rejects obstructed approaches and applies its own range.
    // The broad phase uses the same bounds as the helper, with extra clearance.
    const float *bounds = (const float *)((const unsigned char *)door + 0xd0);
    void *node = door_humans[1];
    for (unsigned count = 0; node && node != door_humans[0] && count < DOOR_ENTITY_COUNT; ++count) {
        void *human = DOOR_AT(void *, node, 0x18);
        node = DOOR_AT(void *, node, 0x8);
        if (!human || !(DOOR_AT(float, human, 0x28) > 0) || !DOOR_AT(uint8_t, human, 0x333))
            continue;
        void *definition = DOOR_AT(void *, human, 0x20);
        if (!definition || DOOR_AT(uint32_t, definition, 0x100) != 0) continue;
        float x = DOOR_AT(float, human, 0x6c), z = DOOR_AT(float, human, 0x74);
        if (!(x >= bounds[0] - 2 && x <= bounds[3] + 2 && z >= bounds[2] - 2 && z <= bounds[5] + 2))
            continue;
        float point[3], direction[3], distance = 9999.0f;
        if (door_interaction_range(0, x, z, door, point, direction, &distance)) {
            door_revealed[id / 32] |= 1u << (id % 32);
            break;
        }
    }
    return DK2ML_CALL_ORIGINAL;
}

static int door_capture_target(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = door_request_target;
    if (!door_active()) return DK2ML_CALL_ORIGINAL;
    DoorWaypointAction *action = &DOOR_AT(DoorWaypointAction, (void *)regs->rcx, DOOR_ACTION_OFFSET);
    uint32_t id = door_checked_target(action);
    door_request_target = id ? id : (door_unknown(action->target) ? action->target : 0);
    if (door_request_target && (id || action->type == DOOR_ACTION_CHECK_BUTTON)) {
        void *human = door_waypoint_owner((void *)regs->rcx);
        if (human && action->path_index >= 0 && isfinite(action->origin[0]) &&
            isfinite(action->origin[2])) {
            door_cut_human_route(human, action->path_index, action->origin[0], action->origin[2], false);
        }
    }
    return DK2ML_CALL_ORIGINAL;
}

static void door_restore_target(DK2ML_Regs *regs, void *user)
{
    (void)user;
    door_request_target = (uint32_t)regs->scratch[0];
}

static int door_serialize_pre(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = 0;
    if (!door_active() || !regs->stack || door_wire_depth == 64) return DK2ML_CALL_ORIGINAL;
    const DoorWaypointAction *action = (const DoorWaypointAction *)regs->rcx;
    uintptr_t caller = regs->stack[0] - (uintptr_t)door_image;
    uint32_t target = action->target;
    switch (caller) {
        case 0xa263a: // The targetless Check Door marker carries its door ID in v2.x.
            if (door_request_target) target = door_request_target;
            break;
        case 0xc32b5: // A door action generated while drawing a path.
        case 0xa23c7: // Net_SendUpdateToServer tail-calls the serializer.
        case 0x1465aa: // Direct waypoint clicks.
        case 0x14662b:
        case 0x1466c9:
        case 0xa1c89:
        case 0xa2402:
            break;
        default:
            return DK2ML_CALL_ORIGINAL;
    }
    if ((!door_action_type(action->type) && action->type != DOOR_ACTION_CHECK_BUTTON) ||
        !door_unknown(target)) return DK2ML_CALL_ORIGINAL;
    DoorWaypointAction *copy = &door_wire_actions[door_wire_depth++];
    memcpy(copy, action, sizeof *copy);
    door_make_check(copy, target);
    regs->scratch[0] = 1;
    regs->rcx = (uintptr_t)copy;
    return DK2ML_CALL_ORIGINAL;
}

static void door_serialize_post(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (regs->scratch[0]) --door_wire_depth;
}

static int door_default_action_pre(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = 0;
    if (!door_active() || !regs->rdx || !regs->stack) return DK2ML_CALL_ORIGINAL;
    void *target = (void *)regs->rdx;
    uint32_t id = DOOR_AT(uint32_t, target, 0x10);
    if (!door_unknown(id)) return DK2ML_CALL_ORIGINAL;
    regs->scratch[0] = regs->r9;
    regs->scratch[1] = DK2ML_Arg(regs, 4);
    regs->scratch[2] = regs->r8;
    regs->scratch[3] = regs->rdx;
    return DK2ML_CALL_ORIGINAL;
}

static void door_default_action_post(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!regs->scratch[0]) return;
    uint32_t *type = (uint32_t *)regs->scratch[0];
    if (!*type) {
        const float *position = (const float *)regs->scratch[2];
        float point[3], direction[3], distance = 9999.0f;
        if (!door_interaction_range(0, position[0], position[2], (void *)regs->scratch[3],
                                    point, direction, &distance))
            return;
    }
    if (*type == DOOR_ACTION_PLANT_CHARGE) return;
    *type = DOOR_ACTION_CHECK_BUTTON;
    *(uint32_t *)regs->scratch[1] = 0;
}

static void door_preview(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!door_active() || !(uint8_t)regs->rax || !*door_potential) return;
    DoorWaypointAction *action = &DOOR_AT(DoorWaypointAction, *door_potential, DOOR_ACTION_OFFSET);
    if (door_unknown(action->target)) {
        if (action->type == DOOR_ACTION_PLANT_CHARGE) return;
        action->type = DOOR_ACTION_CHECK_BUTTON;
        action->inventory = 0;
        action->go_code = 0;
    }
}

static int door_menu_pre(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = door_menu_unknown;
    regs->scratch[1] = 0;
    door_menu_unknown = 0;
    if (!door_mission_active() || !regs->rdx) return DK2ML_CALL_ORIGINAL;
    DoorWaypointAction *action = &DOOR_AT(DoorWaypointAction, (void *)regs->rdx, DOOR_ACTION_OFFSET);
    uint32_t id = door_checked_target(action);
    if (id && door_entity(id)) {
        regs->scratch[1] = (uintptr_t)&action->target;
        regs->scratch[2] = action->target;
        action->target = id;
    }
    door_menu_unknown = door_unknown(action->target);
    return DK2ML_CALL_ORIGINAL;
}

static void door_menu_post(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (regs->scratch[1]) *(uint32_t *)regs->scratch[1] = (uint32_t)regs->scratch[2];
    door_menu_unknown = (unsigned)regs->scratch[0];
}

static int door_filter_equipment_button(DK2ML_Regs *regs, void *user)
{
    (void)user;
    // The equipment builder explicitly skips a NULL button before advancing its list.
    if (!door_menu_unknown || !regs->stack || regs->stack[0] != (uintptr_t)door_image + 0x10f224 ||
        !regs->rdx || ((const DoorMenuDefinition *)regs->rdx)->type == DOOR_ACTION_PLANT_CHARGE)
        return DK2ML_CALL_ORIGINAL;
    regs->rax = 0;
    return DK2ML_SKIP_ORIGINAL;
}

static int door_allow_charge(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!door_menu_unknown || !regs->rdx) return DK2ML_CALL_ORIGINAL;
    const void *equipment = (const void *)regs->rdx;
    const DoorMenuDefinition *definition = door_equipment_definition(equipment);
    if (!definition || definition->type != DOOR_ACTION_PLANT_CHARGE) return DK2ML_CALL_ORIGINAL;
    regs->rax = door_base_accepts_equipment((void *)regs->rcx, equipment);
    return DK2ML_SKIP_ORIGINAL;
}

static bool door_load_icons(void)
{
    if (!*door_texture_manager) return false;
    if (!door_check_normal)
        door_check_normal = door_load_texture(*door_texture_manager,
            "data/textures/gui_ingame/waypoints/missing_normal.dds", false);
    return door_check_normal != 0;
}

static int door_build_menu(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!door_active() || !regs->r9 || !regs->stack ||
        !door_unknown(DOOR_AT(uint32_t, (void *)regs->r9, 0x10))) return DK2ML_CALL_ORIGINAL;
    door_menu_unknown = 1;
    if (!door_load_icons()) return DK2ML_SKIP_ORIGINAL;
    door_check_button.type = DOOR_ACTION_CHECK_BUTTON;
    door_check_button.normal = door_check_normal;
    memcpy(door_check_button.tooltip, "Check Door", sizeof "Check Door");
    void **buttons = (void **)DK2ML_Arg(regs, 5);
    int *count = (int *)DK2ML_Arg(regs, 6);
    void *button = door_make_button((void *)regs->rdx, &door_check_button, 0, NULL);
    if (button && *count >= 0 && *count < 32) buttons[(*count)++] = button;
    return DK2ML_SKIP_ORIGINAL;
}

static int door_render_endpoint(DK2ML_Regs *regs, void *user)
{
    (void)user;
    // Replace the main glyph of the placed waypoint. The native go-code
    // renderer receives no hold flag and therefore adds no second icon.
    if (door_mission_active() && regs->stack && regs->stack[0] == (uintptr_t)door_image + 0x18a863 &&
        regs->r13 && door_checked_target(&DOOR_AT(DoorWaypointAction, (void *)regs->r13, DOOR_ACTION_OFFSET)) &&
        door_load_icons()) {
        door_set_texture((void *)regs->rcx, door_check_normal);
    }
    return DK2ML_CALL_ORIGINAL;
}

static int door_capture_route(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = 0;
    if (door_active() && regs->stack && (int)DK2ML_Arg(regs, 7) == 32) {
        regs->scratch[0] = regs->rcx;
        regs->scratch[1] = DK2ML_Arg(regs, 6);
        regs->scratch[2] = DK2ML_Arg(regs, 8);
        regs->scratch[3] = DK2ML_Arg(regs, 5);
    }
    return DK2ML_CALL_ORIGINAL;
}

static void door_end_route(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!regs->scratch[0] || !regs->scratch[1] || !regs->scratch[2] || !regs->scratch[3]) return;
    void *path = (void *)regs->scratch[0];
    DoorWaypointAction *actions = (DoorWaypointAction *)regs->scratch[1];
    int *action_count = (int *)regs->scratch[2];
    int *added = (int *)regs->scratch[3];
    int old_count = DOOR_AT(int, path, 0x38);
    if (*action_count < 1 || *action_count > 32 || *added <= 0 || *added > old_count) return;
    int first_added = old_count - *added;

    for (int i = 0; i < *action_count; ++i) {
        DoorWaypointAction *action = &actions[i];
        if (!door_unknown(action->target) ||
            (!door_action_type(action->type) && action->type != DOOR_ACTION_CHECK_BUTTON)) continue;
        if (action->path_index < first_added - 1 || action->path_index >= old_count ||
            !isfinite(action->origin[0]) || !isfinite(action->origin[2])) return;
        bool appended = false;
        int cut_index = action->path_index < first_added ? first_added : action->path_index;
        door_cut_route(path, cut_index, action->origin[0], action->origin[2], &appended);
        int new_count = DOOR_AT(int, path, 0x38);
        *added = new_count - first_added;
        *action_count = i + 1;
        action->path_index = new_count ? new_count - 1 : 0;
        door_make_check(action, action->target);
        return;
    }
}

static int door_marker_update_pre(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = (uintptr_t)door_passive_marker;
    void *waypoint = (void *)regs->rcx;
    door_passive_marker = door_discovery_ready &&
        door_checked_target(&DOOR_AT(DoorWaypointAction, waypoint, DOOR_SERVER_ACTION_OFFSET)) ? waypoint : NULL;
    return DK2ML_CALL_ORIGINAL;
}

static void door_marker_update_post(DK2ML_Regs *regs, void *user)
{
    (void)user;
    door_passive_marker = (void *)regs->scratch[0];
}

static int door_keep_marker(DK2ML_Regs *regs, void *user)
{
    (void)user;
    // The native update normally disables a targetless, non-go-code marker.
    // Keep this annotation through arrival. Normal deletion still owns cleanup.
    return door_passive_marker == (void *)regs->rcx ? DK2ML_SKIP_ORIGINAL : DK2ML_CALL_ORIGINAL;
}

static int door_marker_collision(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!door_discovery_ready || !regs->rdx ||
        !door_checked_target(&DOOR_AT(DoorWaypointAction, (void *)regs->rdx, DOOR_SERVER_ACTION_OFFSET)))
        return DK2ML_CALL_ORIGINAL;
    regs->rax = 0;
    return DK2ML_SKIP_ORIGINAL;
}

static int door_change_action(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!door_mission_active()) return DK2ML_CALL_ORIGINAL;
    DoorWaypointAction *action = &DOOR_AT(DoorWaypointAction, (void *)regs->rcx, DOOR_ACTION_OFFSET);
    uint32_t id = door_checked_target(action);
    uint32_t target = (uint32_t)regs->r9;
    uint32_t type = (uint32_t)regs->rdx;
    if (id && door_entity(id) && (type == DOOR_ACTION_PLANT_CHARGE ||
                                  (!door_unknown(id) && door_action_type(type)))) {
        if (target && target != id) return DK2ML_CALL_ORIGINAL;
        regs->r9 = id;
        action->v2[0] = 0.0f;
    } else if (door_action_type(type) || type == DOOR_ACTION_CHECK_BUTTON) {
        uint32_t candidate = target ? target : action->target;
        if (door_unknown(candidate)) {
            door_make_check(action, candidate);
            regs->rdx = DOOR_ACTION_NONE;
            regs->r8 = 0;
            regs->r9 = 0;
        }
    }
    return DK2ML_CALL_ORIGINAL;
}

static bool door_hook_at(uintptr_t offset, DK2ML_PreFn pre, DK2ML_PostFn post)
{
    void *target = door_image + offset;
    return api->CreateSafeHook(target, pre, post, NULL) == DK2ML_OK &&
        api->EnableHook(target) == DK2ML_OK;
}

static bool door_discovery_init(uint32_t version)
{
    if (version != 116 || !api->GetGameState || !api->IsReplaying ||
        api->GetEnumValue("GameClient::eCGameState", "CGAMESTATE_RUNNING", &door_running_state) != DK2ML_OK)
        return false;
    door_image = (unsigned char *)native115_base;
    if (!door_image || api->ResolveSymbol("ActionWP_Client::GetDefaultAction") != door_image + 0x9fad0 ||
        api->ResolveSymbol("ActionWP_Client::RequestActionWaypointCreation") != door_image + 0xa2410 ||
        api->ResolveSymbol("GameGUI::OpenWaypointMenu") != door_image + 0x110bf0 ||
        api->ResolveSymbol("Door_Client::Update") != door_image + 0xaae00 ||
        api->ResolveSymbol("sActionWP::Net_SerializeStateWrite") != door_image + 0x20cc00 ||
        api->GetTypeSize("sActionWP") != sizeof(DoorWaypointAction) ||
        api->GetTypeSize("sActionWPDef") != sizeof(DoorMenuDefinition) ||
        api->GetFieldOffset("sActionWP", "targetId") != 0x4 ||
        api->GetFieldOffset("sActionWP", "v2") != 0x20 ||
        api->GetFieldOffset("sActionWP", "gocode") != 0x38 ||
        api->GetFieldOffset("LinkedList<Human_Client>", "next") != 0x8 ||
        api->GetFieldOffset("LinkedList<Human_Client>", "owner") != 0x18 ||
        api->GetFieldOffset("ActionWP_Client", "m_action") != DOOR_ACTION_OFFSET ||
        api->GetFieldOffset("GameCommon", "m_entityPool") != DOOR_ENTITY_POOL_OFFSET ||
        api->GetFieldOffset("Door_Client", "m_bOpened") != DOOR_OPENED_OFFSET ||
        *(const uint32_t *)(door_image + 0x7ee9ec) != 13)
        return false;
    door_frame_geometry_ready =
        api->GetFieldOffset("GameCommon", "m_entityPoolCounter") ==
            (int)(DOOR_ENTITY_POOL_OFFSET + DOOR_ENTITY_POOL_COUNT * sizeof(void *)) &&
        api->GetFieldOffset("Entity_Common", "m_pTemplate") == DOOR_ENTITY_TEMPLATE_OFFSET &&
        api->GetFieldOffset("Entity_Common", "m_origin") == DOOR_ORIGIN_OFFSET &&
        api->GetFieldOffset("Entity_Common", "m_left") == DOOR_LEFT_OFFSET &&
        api->GetFieldOffset("Entity_Template", "nameHash") == DOOR_TEMPLATE_NAME_OFFSET &&
        api->GetFieldOffset("HashedString", "m_pString") == 0;
    door_client = (void **)(door_image + 0x110ede0);
    door_potential = (void **)(door_image + 0x10e20c0);
    door_get_type = door_image + 0xaac60;
    door_humans = (void **)(door_image + 0x8b60f8);
    door_texture_manager = (void **)(door_image + 0x7ed030);
    door_interaction_range = (void *)(door_image + 0x9efd0);
    door_make_button = (void *)(door_image + 0x10ea70);
    door_load_texture = (void *)(door_image + 0x1eb6f0);
    door_set_texture = (void *)(door_image + 0x1d0450);
    door_cut_route = (void *)(door_image + 0x1b8bd0);
    door_cut_human_route = (void *)(door_image + 0xc2e30);
    door_waypoint_owner = (void *)(door_image + 0xa17e0);
    door_equipment_definition = (void *)(door_image + 0x9d570);
    door_base_accepts_equipment = (void *)(door_image + 0xb0bc0);
    if (!direct_call(door_image + 0x9fb7a, door_image + 0x9efd0) ||
        !direct_call(door_image + 0x11174d, door_image + 0x10f500) ||
        !direct_call(door_image + 0x10f21f, door_image + 0x10ea70) ||
        !direct_call(door_image + 0x18a85e, door_image + 0x1d0640) ||
        !direct_call(door_image + 0xc2e7f, door_image + 0x1b8bd0) ||
        !direct_call(door_image + 0x1b9c02, door_image + 0x1b9170) ||
        api->GetFieldOffset("ActionWP_Server", "m_action") != DOOR_SERVER_ACTION_OFFSET)
        return false;
    door_discovery_ready =
        hook("Door_Client::Update", door_update, NULL) &&
        hook("GameInput::UpdatePotentialActionWaypoint", NULL, door_preview) &&
        hook("ActionWP_Client::GetDefaultAction", door_default_action_pre, door_default_action_post) &&
        hook("GameGUI::OpenWaypointMenu", door_menu_pre, door_menu_post) &&
        hook("ActionWP_Client::OnChangeAction", door_change_action, NULL) &&
        hook("ActionWP_Client::RequestActionWaypointCreation", door_capture_target, door_restore_target) &&
        hook("sActionWP::Net_SerializeStateWrite", door_serialize_pre, door_serialize_post) &&
        door_hook_at(0x10f500, door_build_menu, NULL) &&
        door_hook_at(0x10ea70, door_filter_equipment_button, NULL) &&
        hook("Door_Client::CanUseEquipment", door_allow_charge, NULL) &&
        door_hook_at(0x1d0640, door_render_endpoint, NULL) &&
        door_hook_at(0x1b96d0, door_capture_route, door_end_route) &&
        hook("ActionWP_Server::Update", door_marker_update_pre, door_marker_update_post) &&
        hook("ActionWP_Server::Disable", door_keep_marker, NULL) &&
        hook("Human_Server::OnActionWaypointCollision", door_marker_collision, NULL) &&
        api->Subscribe(DK2ML_EVENT_MAP_LOADED, door_reset, NULL) == DK2ML_OK;
    return door_discovery_ready;
}
#undef DOOR_AT
