#pragma once
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include "../roof_fog_diagnostic/coverage_patch.h"
#include "map_shader.h"
static int patch_kind(const char *path){
    if(!path)return -1;const char *name=path;for(const char *q=path;*q;q++)if(*q=='/'||*q=='\\')name=q+1;
    if(!strcmp(name,"fov_mask_falloff.frag"))return 1;
    if(!strcmp(name,"area_highlight.frag"))return 2;
    if(!strcmp(name,"unified.frag"))return 3;
    if(!strcmp(name,"downscaleUI.frag"))return 4;
    if(!strcmp(name,"suspicion_zones.frag"))return 5;
    if(!strcmp(name,"sound_circle.frag"))return 6;
    if(!strcmp(name,"unified.vert"))return 7;
    return -1;
}
static int patch_alpha(char *text,size_t length,size_t capacity,const char *flag,const char *marker){
    if(!text||length>=capacity)return -1;if(strstr(text,marker))return (int)length;
    const char *main=strstr(text,"void main"),*end=strrchr(text,'}');if(!main||!end||end<main||!strstr(text,"outFragColor0"))return -1;
    bool wall=strcmp(marker,"RAKE_LIVE_FOV_V1")!=0;
    char declaration[512],body[512];snprintf(declaration,sizeof declaration,"\n// %s\nuniform sampler2D rakeLiveMask;\nuniform int %s;\n%s",marker,flag,wall?"uniform sampler2D rakeWallMask;\nuniform int rakeWallReady;\n":"");
    snprintf(body,sizeof body,"\nif (%s != 0) { float rakeHide = texelFetch(rakeLiveMask, ivec2(gl_FragCoord.xy), 0).r; %s outFragColor0.a *= 1.0 - clamp(rakeHide, 0.0, 1.0); }\n",flag,wall?"if (rakeWallReady != 0) rakeHide = max(rakeHide, texelFetch(rakeWallMask, ivec2(gl_FragCoord.xy), 0).r);":"");
    size_t a=(size_t)(main-text),b=(size_t)(end-text),d=strlen(declaration),c=strlen(body);if(length+d+c>=capacity)return -1;
    char *out=malloc(length+d+c+1);if(!out)return -1;memcpy(out,text,a);memcpy(out+a,declaration,d);memcpy(out+a+d,text+a,b-a);memcpy(out+b+d,body,c);memcpy(out+b+d+c,text+b,length-b);out[length+d+c]=0;memcpy(text,out,length+d+c+1);free(out);return (int)(length+d+c);
}
/* 114-B leak: unified textured, vertex-multiply variant, not the general
   lighting/fog shaders. Independent opt-in uniform defaults to zero.
   Guard the source variant too, so unrelated programs gain no sampler. */
static int patch_batch_suspicion(char *text,size_t length,size_t capacity){
    if(!text||length>=capacity)return -1;
    const char *marker="RAKE_LIVE_BATCH_SUSPICION_V1";
    if(strstr(text,marker))return (int)length;
    const char *main=strstr(text,"void main"),*end=strrchr(text,'}');
    if(!main||!end||end<main||!strstr(text,"outFragColor0"))return -1;
    const char *guard="#if defined(VERTEX_MULTIPLY_COLOR) && defined(PIXEL_TEXTURE_DIFFUSE) && !defined(LIGHTING_ENABLED) && !defined(FOG_OF_WAR) && !defined(PIXEL_TEXTURE_REFLECTION) && !defined(PIXEL_TEXTURE_SPECULAR) && !defined(PIXEL_ALPHA_TEST) && !defined(TERRAIN) && !defined(HEIGHT_FOG)\n";
    char decl[768],body[1024];
    snprintf(decl,sizeof decl,"\n// %s\n%suniform sampler2D rakeLiveMask;\nuniform int rakeBatchSuspicion;\n#endif\n",marker,guard);
    snprintf(body,sizeof body,"\n%sif (rakeBatchSuspicion != 0) { float rakeVisible = 1.0 - clamp(texelFetch(rakeLiveMask, ivec2(gl_FragCoord.xy), 0).r, 0.0, 1.0); if (rakeVisible <= 0.0) discard; outFragColor0.a *= rakeVisible; if (rakeBatchSuspicion == 2) outFragColor0.rgb *= rakeVisible; }\n#endif\n",guard);
    size_t a=(size_t)(main-text),b=(size_t)(end-text),d=strlen(decl),c=strlen(body);
    if(length+d+c>=capacity)return -1;
    char *out=malloc(length+d+c+1);if(!out)return -1;
    memcpy(out,text,a);memcpy(out+a,decl,d);memcpy(out+a+d,text+a,b-a);memcpy(out+b+d,body,c);memcpy(out+b+d+c,text+b,length-b);out[length+d+c]=0;
    memcpy(text,out,length+d+c+1);free(out);return (int)(length+d+c);
}
static int patch_source(char *text,size_t length,size_t capacity,int kind){
    if(!text||length>=capacity)return -1;
    if(kind==1)return patch_alpha(text,length,capacity,"rakeLiveEnabled","RAKE_LIVE_FOV_V1");
    if(kind==2)return patch_alpha(text,length,capacity,"rakeLiveEnabled","RAKE_LIVE_AREA_V1");
    if(kind==4)return patch_alpha(text,length,capacity,"rakeLiveTrajectory","RAKE_LIVE_THROW_V1");
    if(kind==5)return patch_alpha(text,length,capacity,"rakeLiveEnabled","RAKE_LIVE_SUSPICION_V1");
    if(kind==6)return patch_alpha(text,length,capacity,"rakeGrenadeRing","RAKE_LIVE_GRENADE_RING_V1");
    if(kind!=3)return -1;
    /* Keep the shared diagnostic patch unchanged. Add a roof-only early exit
       locally, and commit both changes atomically. Unsupported variants keep
       the existing full-shader route. MAX blending ignores output alpha. */
    if(strstr(text,"RAKE_ROOF_FAST_V1"))return (int)length;
    char *copy=malloc(capacity);if(!copy)return -1;memcpy(copy,text,length+1);
    int n=coverage_patch(copy,length,capacity);if(n<0){free(copy);return -1;}
    const char *main=strstr(copy,"void main"),*brace=main?strchr(main,'{'):NULL;
    const char *declaration="\n// RAKE_ROOF_FAST_V1\nuniform int rakeRoofOnly;\nuniform int rakeRoofSurface;\n";
    const char *body="\n#if defined(FOG_OF_WAR) && defined(LIGHTING_ENABLED) && !defined(HEIGHT_FADE) && !defined(PIXEL_ALPHA_TEST)\nif (rakeRoofOnly != 0) { float rakeRoofHide = 0.0; if (inAmbientColorIdx != 0) { float rakeRoofSeen = min(texture(inTex5, pxMapTexCoords.xy).r / 0.3, 1.0); rakeRoofHide = 1.0 - rakeRoofSeen * rakeRoofSeen; } rakeGIBCoverage = rakeRoofSurface != 0 ? vec4(rakeRoofHide, gl_FragCoord.z, 0.0, 1.0) : vec4(vec3(rakeRoofHide), 1.0); outFragColor0 = vec4(0.0); return; }\n#endif\n";
    size_t d=strlen(declaration),b=strlen(body);if(!brace||(size_t)n+d+b>=capacity){free(copy);return -1;}
    size_t at=(size_t)(brace+1-copy);memmove(copy+at+b,copy+at,(size_t)n-at+1);memcpy(copy+at,body,b);at=(size_t)(main-copy);memmove(copy+at+d,copy+at,(size_t)n+b-at+1);memcpy(copy+at,declaration,d);n+=(int)(d+b);memcpy(text,copy,(size_t)n+1);free(copy);return n;
}
