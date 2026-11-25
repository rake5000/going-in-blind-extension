#pragma once
/* Manual-only image export. The live capture algorithm is not changed. */
#include "../roof_fog_diagnostic/capture.h"
static struct {bool down,requested;unsigned count;struct {GLint program;unsigned area,path;bool standard,trajectory;} draws[128];} wall_probe;
static wchar_t wall_probe_directory[32768];
static void wall_probe_poll(void){
    bool down=api->IsGameFocused()&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_MENU)&0x8000)&&(GetAsyncKeyState(VK_F10)&0x8000);
    if(down&&!wall_probe.down){wall_probe.requested=true;wall_probe.count=0;api->Log("Wall coverage probe armed for current UI frame");}wall_probe.down=down;
}
static void wall_probe_draw(bool standard,bool trajectory){
    if(!wall_probe.requested||wall_probe.count>=128)return;unsigned i=wall_probe.count++;glGetIntegerv(0x8b8d,&wall_probe.draws[i].program);wall_probe.draws[i].area=area_scope;wall_probe.draws[i].path=fov_scope;wall_probe.draws[i].standard=standard;wall_probe.draws[i].trajectory=trajectory;
}
static bool wall_probe_save(const wchar_t *game_dir){
    if(!live.ready||!capture_load())return false;GLint view[4],fb;glGetIntegerv(GL_VIEWPORT,view);glGetIntegerv(L_DRAW_BINDING,&fb);if(fb!=0||memcmp(view,live.view,sizeof view))return false;
    SYSTEMTIME t;GetLocalTime(&t);wchar_t *folder=wall_probe_directory,path[32768];if(swprintf(folder,32768,L"%lsGIBWall-%04u%02u%02u-%02u%02u%02u-%03u\\",game_dir,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds)<0||!CreateDirectoryW(folder,NULL))return false;
    size_t n=(size_t)live.width*live.height;unsigned char *mask=malloc(n),*scene=malloc(n*4);bool ok=false;
    if(mask&&scene){
        ReadState state;read_begin(&state,false);GLint draw_read;glGetIntegerv(L_READ_BINDING,&draw_read);bind_framebuffer(L_READ,live.direct_mode?wall_roofs.resolve:live.resolve);GLint old;glGetIntegerv(GL_READ_BUFFER,&old);glReadBuffer(L_COLOR);glReadPixels(0,0,live.width,live.height,GL_RED,GL_UNSIGNED_BYTE,mask);glReadBuffer((GLenum)old);bind_framebuffer(L_READ,(GLuint)draw_read);read_end(&state);
        swprintf(path,32768,L"%lsconcealment.pgm",folder);FILE *f=_wfopen(path,L"wb");if(f){ok=fprintf(f,"P5\n%d %d\n255\n",live.width,live.height)>0;for(int y=live.height-1;y>=0;y--)ok=(fwrite(mask+(size_t)y*live.width,1,(size_t)live.width,f)==(size_t)live.width)&&ok;fclose(f);}
        if(live_wall_ready){
            read_begin(&state,false);glGetIntegerv(L_READ_BINDING,&draw_read);bind_framebuffer(L_READ,wall_roofs.resolve);glGetIntegerv(GL_READ_BUFFER,&old);glReadBuffer(L_COLOR);glReadPixels(0,0,live.width,live.height,GL_RED,GL_UNSIGNED_BYTE,mask);glReadBuffer((GLenum)old);bind_framebuffer(L_READ,(GLuint)draw_read);read_end(&state);
            swprintf(path,32768,L"%lswall-supplement.pgm",folder);f=_wfopen(path,L"wb");if(f){ok=(fprintf(f,"P5\n%d %d\n255\n",live.width,live.height)>0)&&ok;for(int y=live.height-1;y>=0;y--)ok=(fwrite(mask+(size_t)y*live.width,1,(size_t)live.width,f)==(size_t)live.width)&&ok;fclose(f);}else ok=false;
        }
        read_begin(&state,true);glReadPixels(0,0,live.width,live.height,GL_RGBA,GL_UNSIGNED_BYTE,scene);read_end(&state);swprintf(path,32768,L"%lsscene.bmp",folder);ok=write_bmp(path,scene,live.width,live.height,-2)&&ok;
        swprintf(path,32768,L"%lsdraws.csv",folder);f=_wfopen(path,L"wb");if(f){fputs("Program,AreaScope,PathScope,StandardMaskBound,ThrowMaskBound\n",f);for(unsigned i=0;i<wall_probe.count;i++)fprintf(f,"%d,%u,%u,%d,%d\n",wall_probe.draws[i].program,wall_probe.draws[i].area,wall_probe.draws[i].path,wall_probe.draws[i].standard,wall_probe.draws[i].trajectory);fclose(f);}else ok=false;
    }
    free(mask);free(scene);api->Log("Wall coverage probe %s in %ls",ok?"saved":"partially saved",folder);return ok;
}
