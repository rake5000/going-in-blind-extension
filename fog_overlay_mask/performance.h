#pragma once
/* Optional timestamp sampling. Results are read only after AVAILABLE says yes;
   no glFinish, blocking query read, image readback or game control. */
enum {P_TRANSFER,P_RESOLVE,P_ROOF,P_SCENE,P_UI,P_COUNT};
static void (APIENTRY *pGenQueries)(GLsizei,GLuint*);
static void (APIENTRY *pQueryCounter)(GLuint,GLenum);
static void (APIENTRY *pGetQueryObjectiv)(GLuint,GLenum,GLint*);
static void (APIENTRY *pGetQueryObjectui64v)(GLuint,GLenum,uint64_t*);
typedef struct {GLuint query[2];unsigned kind;bool ended;} PerfEvent;
typedef struct {PerfEvent event[24];unsigned count,frame;bool pending,enabled,fast,direct;double callback_ms,transfer_cpu_ms,roof_cpu_ms;} PerfFrame;
static struct {
    bool enabled,fast_roof,direct_roofs,loaded;HGLRC context;unsigned frames,missed;int active;
    LARGE_INTEGER frequency;PerfFrame ring[4];const DK2ML_API *api;
} performance={.fast_roof=true,.active=-1};
static bool perf_load(void){
    HGLRC ctx=wglGetCurrentContext();if(!ctx)return false;
    if(performance.context!=ctx){for(int i=0;i<4;i++)memset(&performance.ring[i],0,sizeof performance.ring[i]);performance.loaded=false;performance.context=ctx;performance.active=-1;}
    if(performance.loaded)return true;
#define P_LOAD(name) p##name=(void*)wglGetProcAddress("gl" #name);if((uintptr_t)p##name<=3||(intptr_t)p##name==-1)return false
    P_LOAD(GenQueries);P_LOAD(QueryCounter);P_LOAD(GetQueryObjectiv);P_LOAD(GetQueryObjectui64v);
#undef P_LOAD
    QueryPerformanceFrequency(&performance.frequency);performance.loaded=true;return true;
}
static LONGLONG perf_cpu_begin(void){LARGE_INTEGER t={0};if(performance.active>=0)QueryPerformanceCounter(&t);return t.QuadPart;}
static void perf_cpu_add(LONGLONG start,int kind){
    if(!start||performance.active<0)return;LARGE_INTEGER end;QueryPerformanceCounter(&end);double ms=(end.QuadPart-start)*1000.0/performance.frequency.QuadPart;PerfFrame *f=&performance.ring[performance.active];
    if(kind==P_TRANSFER)f->transfer_cpu_ms+=ms;else if(kind==P_ROOF)f->roof_cpu_ms+=ms;else f->callback_ms+=ms;
}
static void perf_poll(void){
    if(!performance.loaded)return;
    for(int i=0;i<4;i++){
        PerfFrame *f=&performance.ring[i];if(!f->pending)continue;bool ready=true;
        for(unsigned j=0;j<f->count;j++){GLint available=0;if(!f->event[j].ended){ready=false;break;}pGetQueryObjectiv(f->event[j].query[1],0x8867,&available);if(!available){ready=false;break;}}
        if(!ready)continue;
        double ms[P_COUNT]={0};unsigned count[P_COUNT]={0};for(unsigned j=0;j<f->count;j++){uint64_t a,b;pGetQueryObjectui64v(f->event[j].query[0],0x8866,&a);pGetQueryObjectui64v(f->event[j].query[1],0x8866,&b);ms[f->event[j].kind]+=(b-a)*1e-6;count[f->event[j].kind]++;}
        if(performance.api)performance.api->Log("FOM performance frame=%u enabled=%d fast-roof=%d mode=%s GPU-ms: transfers=%.3f (%u) resolves=%.3f (%u) roof=%.3f scene-including-roof=%.3f UI=%.3f; CPU-ms: transfers=%.3f roof=%.3f draw-callbacks=%.3f; skipped-samples=%u",f->frame,f->enabled,f->fast,f->direct?"roof-direct":"surface",ms[P_TRANSFER],count[P_TRANSFER],ms[P_RESOLVE],count[P_RESOLVE],ms[P_ROOF],ms[P_SCENE],ms[P_UI],f->transfer_cpu_ms,f->roof_cpu_ms,f->callback_ms,performance.missed);
        f->pending=false;
    }
}
static void perf_frame(bool enabled){
    if(performance.active>=0){PerfFrame *old=&performance.ring[performance.active];old->pending=true;for(unsigned j=0;j<old->count;j++)if(!old->event[j].ended)old->pending=false;performance.active=-1;}
    if(!performance.enabled)return;if(!perf_load())return;perf_poll();
    unsigned frame=performance.frames++;if(frame%30)return;
    for(int i=0;i<4;i++)if(!performance.ring[i].pending){PerfFrame *f=&performance.ring[i];f->count=0;f->frame=frame;f->enabled=enabled;f->fast=performance.fast_roof;f->direct=performance.direct_roofs;f->callback_ms=f->transfer_cpu_ms=f->roof_cpu_ms=0;performance.active=i;return;}
    performance.missed++;
}
static int perf_begin(unsigned kind){
    if(performance.active<0)return -1;PerfFrame *f=&performance.ring[performance.active];if(f->count>=24)return -1;
    unsigned i=f->count++;PerfEvent *e=&f->event[i];if(!e->query[0])pGenQueries(2,e->query);e->kind=kind;e->ended=false;pQueryCounter(e->query[0],0x8e28);return (int)i;
}
static void perf_end(int token){if(token<0||performance.active<0)return;PerfEvent *e=&performance.ring[performance.active].event[token];pQueryCounter(e->query[1],0x8e28);e->ended=true;}
static void perf_submit(void){if(performance.active>=0){PerfFrame *f=&performance.ring[performance.active];f->pending=true;for(unsigned j=0;j<f->count;j++)if(!f->event[j].ended)f->pending=false;performance.active=-1;}}
