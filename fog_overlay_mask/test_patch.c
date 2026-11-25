#include <assert.h>
#include <stdio.h>
#include "shader_patch.h"
int main(void){
 const char *names[]={"0-fov_mask_falloff.frag","1-fov_mask_falloff.frag","1-unified.frag","0-area_highlight.frag","0-downscaleUI.frag"};int kinds[]={1,1,3,2,4};
 for(int i=0;i<5;i++){
  char path[200],text[65536],copy[65536];snprintf(path,sizeof path,"fixtures/%s",names[i]);FILE *f=fopen(path,"rb");assert(f);size_t n=fread(text,1,sizeof text-1,f);fclose(f);text[n]=0;memcpy(copy,text,n+1);
  assert(patch_source(text,n,n+1,kinds[i])<0&&!strcmp(text,copy));int size=patch_source(text,n,sizeof text,kinds[i]);assert(size>(int)n&&strlen(text)==(size_t)size);assert(patch_source(text,size,sizeof text,kinds[i])==size);
  if(kinds[i]==3){
   assert(!strstr(text,"rakeLiveTrajectory")&&strstr(text,"RAKE_ROOF_FAST_V1"));
   char original[65536],base_only[65536];FILE *again=fopen(path,"rb");assert(again);
   size_t original_n=fread(original,1,65535,again);fclose(again);original[original_n]=0;memcpy(base_only,original,original_n+1);
   int base=coverage_patch(base_only,original_n,sizeof base_only);assert(base>0);memcpy(copy,original,original_n+1);
   assert(patch_source(original,original_n,(size_t)base+1,3)<0&&!strcmp(original,copy));
  }
  if(kinds[i]==1)assert(!strstr(text,"rakeWallMask"));
  if(kinds[i]==2||kinds[i]==4)assert(strstr(text,"rakeWallMask")&&strstr(text,"max(rakeHide,"));
  const char *marker=kinds[i]==3?"RAKE_GIB_COVERAGE_V1":(kinds[i]==2?"RAKE_LIVE_AREA_V1":(kinds[i]==4?"RAKE_LIVE_THROW_V1":"RAKE_LIVE_FOV_V1"));assert(strstr(text,marker));snprintf(path,sizeof path,"fixtures/patched-%s",names[i]);f=fopen(path,"wb");assert(f);assert(fwrite(text,1,(size_t)size,f)==(size_t)size);fclose(f);printf("PASS live shader patch: %s, capacity guard and idempotency\n",names[i]);
 }
 assert(patch_kind("data/shaders/area_highlight.frag")==2);assert(patch_kind("data/shaders/fov_mask.vert")==-1);assert(patch_kind("data/shaders/path.vert")==-1);assert(patch_kind("data/shaders/unified.frag")==3);
 char bad[128]="void main(){}";assert(patch_source(bad,strlen(bad),sizeof bad,1)<0);puts("PASS area shader masked; path and FOV vertex shaders unchanged");return 0;
}
