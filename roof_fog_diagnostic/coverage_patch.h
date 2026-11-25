#pragma once
#include <string.h>
#include <stdlib.h>

/* Record the decision at GIB's existing black-fog branch. No RGB threshold,
   reconstructed room shape, early imageStore or alternate depth winner. */
static int coverage_patch(char *text,size_t length,size_t capacity){
    const char *marker="RAKE_GIB_COVERAGE_V1";
    if(!text||length>=capacity)return -1;
    if(strstr(text,marker))return (int)length;
    const char *branch="fogged_color = doFogOfWar(diffuseColor, inTex5, pxMapTexCoords, vec3(0.0, 0.0, 0.0));";
    const char *main=strstr(text,"void main"),*black=strstr(text,branch);
    const char *last=strrchr(text,'}'),*version=strchr(text,'\n');
    if(!main||!black||!last||!version||black<main||last<black||
       !strstr(text,"inAmbientColorIdx == 0")||!strstr(text,"outFragColor0 = diffuseColor;"))return -1;
    const char *brace=strchr(main,'{');if(!brace||brace>black)return -1;
    const char *extension="#extension GL_ARB_explicit_attrib_location : require\n";
    const char *declaration="\n// RAKE_GIB_COVERAGE_V1\nlayout(location=7) out vec4 rakeGIBCoverage;\nuniform int rakeCoverageProbe;\n";
    const char *init="\nfloat rakeConcealment = 0.0;\n";
    const char *decision="\nif (rakeCoverageProbe != 0) { float rakeSeen = min(texture(inTex5, pxMapTexCoords.xy).r / 0.3, 1.0); rakeConcealment = 1.0 - rakeSeen * rakeSeen; }\n";
    const char *finish="\n#ifdef HEIGHT_FADE\nrakeConcealment *= 1.0 - hfade;\n#endif\nrakeGIBCoverage = vec4(vec3(rakeConcealment), outFragColor0.a);\n";
    const char *cuts[]={version+1,main,brace+1,black+strlen(branch),last};
    const char *adds[]={extension,declaration,init,decision,finish};
    size_t extra=0;for(int i=0;i<5;i++)extra+=strlen(adds[i]);
    if(length+extra>=capacity)return -1;
    char *copy=malloc(length+extra+1);if(!copy)return -1;
    const char *from=text;char *to=copy;
    for(int i=0;i<5;i++){size_t n=(size_t)(cuts[i]-from);memcpy(to,from,n);to+=n;n=strlen(adds[i]);memcpy(to,adds[i],n);to+=n;from=cuts[i];}
    size_t tail=length-(size_t)(from-text);memcpy(to,from,tail);to[tail]=0;
    memcpy(text,copy,length+extra+1);free(copy);return (int)(length+extra);
}
