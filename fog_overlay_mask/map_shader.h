#pragma once
#include "uniform_block.h"

/* Do not add a varying to the shared downscaleUI fragment shader. The
   guarded world draws reconstruct their own position from native clip depth.
   Unscoped programs keep the original screen-space sampling branch. */
static int map_shader_insert(char *text,size_t length,size_t capacity,
                             const char *at,const char *add){
    if(!at||length>=capacity)return -1;
    size_t off=(size_t)(at-text),n=strlen(add);
    if(off>length||n>=capacity-length)return -1;
    memmove(text+off+n,text+off,length-off+1);
    memcpy(text+off,add,n);return (int)(length+n);
}
static int patch_map_vertex(char *text,size_t length,size_t capacity){
    if(!text||length>=capacity)return -1;
    if(strstr(text,"RAKE_MAP_CAPTURE_V1"))return (int)length;
    const char *main=strstr(text,"void main");
    const char *anchor="gl_Position = viewSpacePosition * inProjMatrix;";
    const char *position=strstr(text,anchor);
    if(!main||!position||position<main||!strstr(text,"wsPosition")||
       !strstr(text,"inMapSize"))return -1;
    const char *decl="\n// RAKE_MAP_CAPTURE_V1\nuniform int rakeMapCapture;\n";
    const char *body="\nif (rakeMapCapture != 0) { gl_Position = vec4(wsPosition.xz * inMapSize.zw * 2.0, 0.0, 1.0); }\n";
    if(strlen(decl)+strlen(body)>=capacity-length)return -1;
    int n=map_shader_insert(text,length,capacity,position+strlen(anchor),body);
    return n<0?-1:map_shader_insert(text,(size_t)n,capacity,main,decl);
}
static int patch_map_fragment(char *text,size_t length,size_t capacity){
    if(!text||length>=capacity)return -1;
    if(strstr(text,"RAKE_MAP_SAMPLE_V1"))return (int)length;
    const char *sample="texelFetch(rakeLiveMask, ivec2(gl_FragCoord.xy), 0).r";
    const char *main=strstr(text,"void main"),*at=strstr(text,sample);
    if(!main||!at||at<main)return -1;
    /* The native area highlight projects its pattern onto Y=0. Sample
       concealment at the same map location, not the proxy fragment depth.
       Only the actual area shader has this verified local variable. */
    const char *plane=strstr(main,"vec2 planeMapCoords = wsPlaneIntersection * inMapSize.zw + 0.5;");
    bool floor_area=strstr(text,"RAKE_LIVE_AREA_V1")&&plane&&plane<at;
    const char *replacement=floor_area?"rakeMapHideArea(rakeLiveMask, planeMapCoords)":"rakeMapHide(rakeLiveMask)";
    const char *block=(strstr(text,"data/shaders/unified_uniforms.h")||
                       (strstr(text,"uniform uniforms")&&strstr(text,"inMapSize")))?
                       "":RAKE_UNIFORM_BLOCK;
    const char *helper=
        "\n// RAKE_MAP_SAMPLE_V1\n"
        "uniform int rakeMapSpace;\n"
        "uniform mat4 rakeWorldFromClip;\n"
        "uniform vec2 rakeMapInvViewport;\n"
        "float rakeMapHide(sampler2D maskTex) {\n"
        "    if (rakeMapSpace == 0) return texelFetch(maskTex, ivec2(gl_FragCoord.xy), 0).r;\n"
        "    float span = gl_DepthRange.far - gl_DepthRange.near;\n"
        "    if (abs(span) < 1e-8) return 0.0;\n"
        "    float z = (2.0 * gl_FragCoord.z - gl_DepthRange.near - gl_DepthRange.far) / span;\n"
        "    vec4 ws = vec4(gl_FragCoord.xy * rakeMapInvViewport * 2.0 - 1.0, z, 1.0) * rakeWorldFromClip;\n"
        "    if (abs(ws.w) < 1e-8) return 0.0;\n"
        "    vec2 uv = (ws.xz / ws.w) * inMapSize.zw + 0.5;\n"
        "    if (any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return 0.0;\n"
        "    return texture(maskTex, uv).r;\n"
        "}\n";
    const char *area_helper=floor_area?
        "\n// RAKE_MAP_AREA_PLANE_V1\n// RAKE_MAP_AREA_DEPTH_V1\n// RAKE_MAP_AREA_WORLD_EDGE_V1\n"
        "uniform int rakeAreaDepthEnabled;\n"
        "uniform sampler2D rakeAreaDepth;\n"
        "uniform vec2 rakeAreaDepthClip;\n"
        "uniform int rakeAreaEdgeCm;\n"
        /* Native wall-top geometry extends beyond the captured roof/floor
           footprint: the 115 traces put the nearest fully concealed texel
           about 6.1-6.6 cm away in the measured reproduction.
           Live diagnostic radius in integer centimeters, initially 25.
           Probe a fixed world-space radius, not a fixed texel radius. */
        "float rakeAreaWorldEdgeHide(sampler2D maskTex, vec2 uv) {\n"
        "    if (any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return 0.0;\n"
        "    float h = texture(maskTex, uv).r;\n"
        "    if (h >= 1.0 || rakeAreaEdgeCm <= 0) return h;\n"
        "    vec2 radius = (float(rakeAreaEdgeCm) * 0.01) * inMapSize.zw;\n"
        "    vec2 diagonal = radius * 0.70710678;\n"
        "    h = max(h, texture(maskTex, uv + vec2( radius.x, 0.0)).r);\n"
        "    h = max(h, texture(maskTex, uv + vec2(-radius.x, 0.0)).r);\n"
        "    h = max(h, texture(maskTex, uv + vec2(0.0,  radius.y)).r);\n"
        "    h = max(h, texture(maskTex, uv + vec2(0.0, -radius.y)).r);\n"
        "    if (h >= 1.0) return h;\n"
        "    h = max(h, texture(maskTex, uv + vec2( diagonal.x,  diagonal.y)).r);\n"
        "    h = max(h, texture(maskTex, uv + vec2(-diagonal.x,  diagonal.y)).r);\n"
        "    h = max(h, texture(maskTex, uv + vec2( diagonal.x, -diagonal.y)).r);\n"
        "    h = max(h, texture(maskTex, uv + vec2(-diagonal.x, -diagonal.y)).r);\n"
        "    return h;\n"
        "}\n"
        "float rakeMapHideArea(sampler2D maskTex, vec2 uv) {\n"
        "    if (rakeMapSpace == 0) return texelFetch(maskTex, ivec2(gl_FragCoord.xy), 0).r;\n"
        /* Invert the native eye-to-far linearization directly to clip Z:
           linear = 1/(conversion.x * clipZ + conversion.y).
           Use the actual scene texel, not the grenade proxy or Y=0 ray. */
        "    if (rakeAreaDepthEnabled != 0) {\n"
        "        float d = texelFetch(rakeAreaDepth, ivec2(gl_FragCoord.xy), 0).r;\n"
        "        if (d > 0.0 && d <= 1.0 && abs(rakeAreaDepthClip.x) > 1e-8) {\n"
        "            float z = clamp((1.0/d - rakeAreaDepthClip.y) / rakeAreaDepthClip.x, -1.0, 1.0);\n"
        "            vec4 ws = vec4(gl_FragCoord.xy * rakeMapInvViewport * 2.0 - 1.0, z, 1.0) * rakeWorldFromClip;\n"
        "            if (abs(ws.w) > 1e-8) {\n"
        "                vec2 surface = ws.xz / ws.w * inMapSize.zw + 0.5;\n"
        "                if (!any(isnan(surface)) && !any(isinf(surface))) return rakeAreaWorldEdgeHide(maskTex, surface);\n"
        "            }\n"
        "        }\n"
        "    }\n"
        /* Native plane intersection may be undefined for a parallel ray.
           Keep the generic depth path active for that case. */
        "    if (any(isnan(uv)) || any(isinf(uv))) return rakeMapHide(maskTex);\n"
        "    if (any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return 0.0;\n"
        "    return texture(maskTex, uv).r;\n"
        "}\n":"";
    size_t old=strlen(sample),next=strlen(replacement),extra=strlen(block)+strlen(helper)+strlen(area_helper);
    if(length-old+next+extra>=capacity)return -1;
    size_t off=(size_t)(at-text);
    memmove(text+off+next,text+off+old,length-off-old+1);
    memcpy(text+off,replacement,next);
    int n=map_shader_insert(text,length-old+next,capacity,main,area_helper);
    if(n<0)return -1;
    n=map_shader_insert(text,(size_t)n,capacity,main,helper);
    return n<0?-1:map_shader_insert(text,(size_t)n,capacity,main,block);
}
