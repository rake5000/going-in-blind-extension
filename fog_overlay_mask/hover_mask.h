#pragma once
#include <math.h>

/* The map-space mask is complete after the solid pass. The native hover
   batches and GUI update may run before the next solid pass. */
static struct {
    const void *client;
    HGLRC context;
    GLuint framebuffer;
    int width, height;
    int map_width, map_height;
    int sampled_x, sampled_y;
    bool concealed;
} hover_mask;
/* Hit position already produced by the game's pointer ray. The floor
   projection can land on the other side of a wall under a tilted camera. */
static struct {
    const void *client;
    uint32_t entity_id;
    float cursor[2];
    float world[3];
} hover_hit;
static bool hover_ready;
static int64_t hover_running_state;
static void **hover_input, **hover_client;
static const float *hover_cursor;
static float *(*hover_unproject)(const void *, float *, float, float);

static bool hover_mission_active(void)
{
    return hover_ready && enable_setting.value && api->GetGameState() == hover_running_state;
}

static void hover_invalidate(void)
{
    hover_mask.client = NULL;
}

static void hover_reset(const DK2ML_Event *event, void *user)
{
    (void)event;
    (void)user;
    hover_invalidate();
    hover_hit.entity_id = 0;
}

static void hover_capture(const void *renderer)
{
    hover_invalidate();
    if (!hover_mission_active() || !wall_roofs.valid || !wall_roofs.map_mode ||
        !wall_roofs.resolve || !wall_roofs.context || !renderer)
        return;

    const unsigned char *map = (const unsigned char *)renderer + 0x230;
    memcpy(&hover_mask.map_width, map, sizeof hover_mask.map_width);
    memcpy(&hover_mask.map_height, map + 4, sizeof hover_mask.map_height);
    hover_mask.client = *hover_client;
    hover_mask.context = wall_roofs.context;
    hover_mask.framebuffer = wall_roofs.resolve;
    hover_mask.width = wall_roofs.width;
    hover_mask.height = wall_roofs.height;
    hover_mask.sampled_x = -1;
}

static int hover_texel(float point, int map_size, int texture_size)
{
    if (map_size <= 0 || texture_size <= 0) return -1;
    float uv = point / (float)map_size + 0.5f;
    if (!(uv >= 0.0f && uv < 1.0f)) return -1;
    int texel = (int)(uv * (float)texture_size);
    return texel < texture_size ? texel : texture_size - 1;
}

/* Read one R8 texel only when the game has a world hover target. Existing
   overlays continue to consume the mask on the GPU. */
static bool hover_read_mask(int x, int y)
{
    if (x == hover_mask.sampled_x && y == hover_mask.sampled_y)
        return hover_mask.concealed;

    enum { PACK_BUFFER = 0x88eb, PACK_BUFFER_BINDING = 0x88ed };
    const GLenum pack_names[] = {
        GL_PACK_ALIGNMENT, GL_PACK_ROW_LENGTH, GL_PACK_SKIP_ROWS, GL_PACK_SKIP_PIXELS
    };
    GLint read, buffer, pack[4], read_buffer;
    glGetIntegerv(L_READ_BINDING, &read);
    glGetIntegerv(PACK_BUFFER_BINDING, &buffer);
    lBindBuffer(PACK_BUFFER, 0);
    for (unsigned i = 0; i < 4; ++i) {
        glGetIntegerv(pack_names[i], &pack[i]);
        glPixelStorei(pack_names[i], i == 0 ? 1 : 0);
    }

    GLubyte coverage = 0;
    lBindFramebuffer(L_READ, hover_mask.framebuffer);
    glGetIntegerv(GL_READ_BUFFER, &read_buffer);
    glReadBuffer(L_COLOR);
    glReadPixels(x, y, 1, 1, GL_RED, GL_UNSIGNED_BYTE, &coverage);
    glReadBuffer((GLenum)read_buffer);
    lBindFramebuffer(L_READ, (GLuint)read);
    for (unsigned i = 0; i < 4; ++i)
        glPixelStorei(pack_names[i], pack[i]);
    lBindBuffer(PACK_BUFFER, (GLuint)buffer);

    hover_mask.sampled_x = x;
    hover_mask.sampled_y = y;
    hover_mask.concealed = coverage == 255;
    return hover_mask.concealed;
}

static int hover_pick_pre(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = 0;
    /* RayVsEntities is also called by right-drag. Only the pointer update
       publishes its result as m_hoverEntityId. R9 is the hit-position output. */
    if (hover_ready && enable_setting.value && regs->stack &&
        regs->stack[0] == native115_base + 0x144f27)
        regs->scratch[0] = regs->r9;
    return DK2ML_CALL_ORIGINAL;
}

static void hover_pick_post(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!regs->scratch[0]) return;
    hover_hit.entity_id = 0;
    if (!regs->rax) return;

    const unsigned char *entity = (const unsigned char *)(uintptr_t)regs->rax;
    memcpy(&hover_hit.entity_id, entity + 0x10, sizeof hover_hit.entity_id);
    memcpy(hover_hit.world, (const void *)(uintptr_t)regs->scratch[0], sizeof hover_hit.world);
    memcpy(hover_hit.cursor, hover_cursor, sizeof hover_hit.cursor);
    hover_hit.client = *hover_client;
}

static bool hover_concealed(uint32_t entity_id)
{
    if (!hover_mission_active() || !hover_mask.client || hover_mask.client != *hover_client ||
        hover_mask.context != wglGetCurrentContext())
        return false;

    float point[3];
    if (entity_id == hover_hit.entity_id && hover_hit.client == hover_mask.client &&
        hover_hit.cursor[0] == hover_cursor[0] && hover_hit.cursor[1] == hover_cursor[1] &&
        isfinite(hover_hit.world[0]) && isfinite(hover_hit.world[2]))
        memcpy(point, hover_hit.world, sizeof point);
    else
        hover_unproject(hover_mask.client, point, hover_cursor[0], hover_cursor[1]);
    int x = hover_texel(point[0], hover_mask.map_width, hover_mask.width);
    int y = hover_texel(point[2], hover_mask.map_height, hover_mask.height);
    return x >= 0 && y >= 0 && hover_read_mask(x, y);
}

static int hover_render_pre(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = 0;
    if (!hover_ready || !enable_setting.value || !*hover_input)
        return DK2ML_CALL_ORIGINAL;
    uint32_t *id = (uint32_t *)((unsigned char *)*hover_input + 0xc);
    if (*id && hover_concealed(*id)) {
        regs->scratch[0] = (uintptr_t)id;
        regs->scratch[1] = *id;
        *id = 0;
    }
    return DK2ML_CALL_ORIGINAL;
}

static void hover_render_post(DK2ML_Regs *regs, void *user)
{
    (void)user;
    uint32_t *id = (uint32_t *)(uintptr_t)regs->scratch[0];
    if (id) *id = (uint32_t)regs->scratch[1];
}

static int hover_tooltip_pre(DK2ML_Regs *regs, void *user)
{
    regs->scratch[2] = 0;
    hover_render_pre(regs, user);
    if (regs->scratch[0]) {
        /* Let the native no-target branch hide both existing world tooltips.
           Suppress its separate trooper-profile fallback for this call. */
        int32_t *profile = (int32_t *)(uintptr_t)(regs->rcx + 0x17c);
        regs->scratch[2] = (uintptr_t)profile;
        regs->scratch[3] = (uint32_t)*profile;
        *profile = -1;
    }
    return DK2ML_CALL_ORIGINAL;
}

static void hover_tooltip_post(DK2ML_Regs *regs, void *user)
{
    int32_t *profile = (int32_t *)(uintptr_t)regs->scratch[2];
    if (profile) *profile = (int32_t)regs->scratch[3];
    hover_render_post(regs, user);
}

static bool hover_init(void)
{
    if (api->GetFieldOffset("GameInput", "m_hoverEntityId") != 0xc ||
        api->GetFieldOffset("Entity_Common", "m_id") != 0x10 ||
        api->GetFieldOffset("GameGUI", "m_hoveredProfile") != 0x17c ||
        api->GetFieldOffset("GameRenderer", "m_map") != 0x230 ||
        api->GetFieldOffset("GameRenderer::sMap", "width") != 0 ||
        api->GetFieldOffset("GameRenderer::sMap", "height") != 4 ||
        api->GetEnumValue("GameClient::eCGameState", "CGAMESTATE_RUNNING", &hover_running_state) != DK2ML_OK)
        return false;

    hover_input = api->ResolveSymbol("g_pGameInput");
    hover_client = api->ResolveSymbol("g_pGameClient");
    hover_cursor = api->ResolveSymbol("PointerState::m_cursor");
    const unsigned char pick_prefix[] = {0x48,0x89,0x5c,0x24,0x08,0x55,0x56,0x57};
    const unsigned char unproject_prefix[] = {0x48,0x89,0x5c,0x24,0x08,0x57};
    const unsigned char render_prefix[] = {0x40,0x55,0x53,0x57,0x48,0x8d,0x6c,0x24,0xa0};
    const unsigned char tooltip_prefix[] = {0x40,0x53,0x55,0x41,0x54,0x41,0x55,0x48,0x81,0xec,0x48,0x0a,0x00,0x00};
    hover_unproject = (void *)verified115("GameClient::ConvertScreenToMapCoords", 0x1a2c50,
                                         unproject_prefix, sizeof unproject_prefix);
    const void *pick = verified115("GameInput::RayVsEntities", 0x1430a0,
                                   pick_prefix, sizeof pick_prefix);
    const void *render = verified115("GameRenderer::RenderGame", 0x15ccb0,
                                     render_prefix, sizeof render_prefix);
    const void *tooltip = verified115("GameGUI::UpdateEntityTooltip", 0xfffe0,
                                      tooltip_prefix, sizeof tooltip_prefix);
    if ((uintptr_t)hover_input != native115_base + 0x10e4870 ||
        (uintptr_t)hover_client != native115_base + 0x110ede0 ||
        (uintptr_t)hover_cursor != native115_base + 0x11104f8 ||
        !hover_unproject || !pick || !render || !tooltip ||
        !direct_call((const unsigned char *)(native115_base + 0x144f22), pick))
        return false;

    hover_ready = api->Subscribe(DK2ML_EVENT_MAP_LOADED, hover_reset, NULL) == DK2ML_OK &&
                  api->Subscribe(DK2ML_EVENT_STATE_CHANGED, hover_reset, NULL) == DK2ML_OK &&
                  hook("GameInput::RayVsEntities", hover_pick_pre, hover_pick_post) &&
                  hook("GameRenderer::RenderGame", hover_render_pre, hover_render_post) &&
                  hook("GameGUI::UpdateEntityTooltip", hover_tooltip_pre, hover_tooltip_post);
    return hover_ready;
}
