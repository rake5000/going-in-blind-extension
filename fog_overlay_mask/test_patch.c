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
  if(kinds[i]==3){
   char batch[65536];memcpy(batch,text,(size_t)size+1);
   assert(patch_batch_suspicion(batch,(size_t)size,(size_t)size+1)<0&&!strcmp(batch,text));
   int bn=patch_batch_suspicion(batch,(size_t)size,sizeof batch);assert(bn>size&&strstr(batch,"RAKE_LIVE_BATCH_SUSPICION_V1")&&strstr(batch,"rakeBatchSuspicion")&&strstr(batch,"discard;"));
   assert(patch_batch_suspicion(batch,(size_t)bn,sizeof batch)==bn);
   FILE *bf=fopen("fixtures/patched-batch-unified.frag","wb");assert(bf&&fwrite(batch,1,(size_t)bn,bf)==(size_t)bn);fclose(bf);
   puts("PASS targeted unified batch mask insertion, capacity and idempotency");
  }
  if(kinds[i]==1)assert(!strstr(text,"rakeWallMask"));
  if(kinds[i]==2||kinds[i]==4)assert(strstr(text,"rakeWallMask")&&strstr(text,"max(rakeHide,"));
  if(kinds[i]!=3){
   char mapped[65536];memcpy(mapped,text,(size_t)size+1);
   assert(patch_map_fragment(mapped,(size_t)size,(size_t)size+1)<0&&!strcmp(mapped,text));
   int mn=patch_map_fragment(mapped,(size_t)size,sizeof mapped);
   assert(mn>size&&strstr(mapped,"RAKE_MAP_SAMPLE_V1")&&strstr(mapped,"gl_DepthRange")&&strstr(mapped,"inMapSize"));
   if(kinds[i]==2){
    assert(strstr(mapped,"RAKE_MAP_AREA_PLANE_V1")&&strstr(mapped,"rakeMapHideArea(rakeLiveMask, planeMapCoords)"));
    assert(!strstr(mapped,"float rakeHide = rakeMapHide(rakeLiveMask)"));
    assert(strstr(mapped,"RAKE_MAP_AREA_DEPTH_V1")&&strstr(mapped,"texelFetch(rakeAreaDepth")&&strstr(mapped,"(1.0/d - rakeAreaDepthClip.y) / rakeAreaDepthClip.x"));
    assert(strstr(mapped,"RAKE_MAP_AREA_WORLD_EDGE_V1")&&strstr(mapped,"uniform int rakeAreaEdgeCm")&&strstr(mapped,"float(rakeAreaEdgeCm) * 0.01")&&strstr(mapped,"rakeAreaEdgeCm <= 0")&&strstr(mapped,"radius * 0.70710678")&&strstr(mapped,"return rakeAreaWorldEdgeHide(maskTex, surface)"));
    assert(!strstr(mapped,"return rakeAreaWorldEdgeHide(maskTex, uv)"));
   }else assert(!strstr(mapped,"RAKE_MAP_AREA_PLANE_V1")&&!strstr(mapped,"rakeAreaDepthEnabled")&&!strstr(mapped,"rakeAreaWorldEdgeHide")&&!strstr(mapped,"rakeAreaEdgeCm")&&strstr(mapped,"rakeMapHide(rakeLiveMask)"));
   assert(patch_map_fragment(mapped,(size_t)mn,sizeof mapped)==mn);
  }
  const char *marker=kinds[i]==3?"RAKE_GIB_COVERAGE_V1":(kinds[i]==2?"RAKE_LIVE_AREA_V1":(kinds[i]==4?"RAKE_LIVE_THROW_V1":"RAKE_LIVE_FOV_V1"));assert(strstr(text,marker));snprintf(path,sizeof path,"fixtures/patched-%s",names[i]);f=fopen(path,"wb");assert(f);assert(fwrite(text,1,(size_t)size,f)==(size_t)size);fclose(f);printf("PASS live shader patch: %s, capacity guard and idempotency\n",names[i]);
 }
 /* Real fixture when supplied by local game; synthetic contract otherwise.
    The latter tests insertion only, not the native shader's GL behavior. */
 char sus[65536]="#version 140\nout vec4 outFragColor0;\nvoid main(){outFragColor0=vec4(1.0);}\n",original[65536];
 FILE *actual=fopen("fixtures/0-suspicion_zones.frag","rb");
 bool real_shader=actual!=NULL;
 if(actual){size_t n=fread(sus,1,sizeof sus-1,actual);fclose(actual);sus[n]=0;}
 else puts("NOTE suspicion shader asset absent: synthetic patch test only; real shader validation required");
 size_t sn=strlen(sus);memcpy(original,sus,sn+1);
 assert(patch_kind("data/shaders/suspicion_zones.frag")==5);
 assert(patch_kind("data/shaders/suspicion_zones.vert")==-1);
 assert(patch_source(sus,sn,sn+1,5)<0&&!strcmp(sus,original));
 int sz=patch_source(sus,sn,sizeof sus,5);
 assert(sz>(int)sn&&strstr(sus,"RAKE_LIVE_SUSPICION_V1")&&strstr(sus,"rakeWallMask")&&strstr(sus,"rakeLiveEnabled")&&strstr(sus,"outFragColor0.a *="));
 assert(patch_source(sus,sz,sizeof sus,5)==sz);
 if(real_shader){FILE *out=fopen("fixtures/patched-0-suspicion_zones.frag","wb");assert(out);assert(fwrite(sus,1,(size_t)sz,out)==(size_t)sz);fclose(out);}
 puts("PASS suspicion zone shader selection, mask, capacity and idempotency");
 char ring[65536]="#version 140\nout vec4 outFragColor0;\nvoid main(){outFragColor0=vec4(1.0);}\n";
 FILE *rf=fopen("fixtures/0-sound_circle.frag","rb");
 if(rf){size_t n=fread(ring,1,sizeof ring-1,rf);fclose(rf);ring[n]=0;}
 else puts("NOTE native ring fixture absent: synthetic patch test only");
 size_t rn=strlen(ring);memcpy(original,ring,rn+1);
 assert(patch_kind("data/shaders/sound_circle.frag")==6);
 assert(patch_source(ring,rn,rn+1,6)<0&&!strcmp(ring,original));
 int rs=patch_source(ring,rn,sizeof ring,6);
 assert(rs>(int)rn&&strstr(ring,"RAKE_LIVE_GRENADE_RING_V1")&&strstr(ring,"if (rakeGrenadeRing != 0)")&&strstr(ring,"rakeWallMask")&&!strstr(ring,"rakeLiveEnabled"));
 assert(patch_source(ring,rs,sizeof ring,6)==rs);
 puts("PASS shared circle shader: independent opt-in, mask, capacity and idempotency");
 char roof[4096]="#version 140\nvec4 wsPosition, viewSpacePosition, inMapSize;mat4 inProjMatrix;void main(){gl_Position = viewSpacePosition * inProjMatrix;}",roof_original[4096];
 strcpy(roof_original,roof);size_t roof_n=strlen(roof);
 assert(patch_kind("data/shaders/unified.vert")==7);
 assert(patch_map_vertex(roof,roof_n,roof_n+1)<0&&!strcmp(roof,roof_original));
 int mapped_roof=patch_map_vertex(roof,roof_n,sizeof roof);
 assert(mapped_roof>(int)roof_n&&strstr(roof,"RAKE_MAP_CAPTURE_V1")&&strstr(roof,"wsPosition.xz * inMapSize.zw")&&patch_map_vertex(roof,(size_t)mapped_roof,sizeof roof)==mapped_roof);
 assert(patch_kind("data/shaders/area_highlight.frag")==2);assert(patch_kind("data/shaders/fov_mask.vert")==-1);assert(patch_kind("data/shaders/path.vert")==-1);assert(patch_kind("data/shaders/unified.frag")==3);
 char bad[128]="void main(){}";assert(patch_source(bad,strlen(bad),sizeof bad,1)<0);puts("PASS area shader masked; path and FOV vertex shaders unchanged");return 0;
}
