#pragma once
#include <GL/gl.h>
static void (APIENTRY *bind_framebuffer)(GLenum,GLuint);
static void (APIENTRY *bind_buffer)(GLenum,GLuint);
static bool capture_load(void){
    if(!wglGetCurrentContext())return false;
    bind_framebuffer=(void*)wglGetProcAddress("glBindFramebuffer");
    bind_buffer=(void*)wglGetProcAddress("glBindBuffer");
    return (uintptr_t)bind_framebuffer>3&&(intptr_t)bind_framebuffer!=-1&&
           (uintptr_t)bind_buffer>3&&(intptr_t)bind_buffer!=-1;
}
typedef struct {GLint read,buffer,pack,alignment,row_length,skip_rows,skip_pixels;} ReadState;
static void read_begin(ReadState *s,bool color){
    GLint draw;glGetIntegerv(0x8ca6,&draw);glGetIntegerv(0x8caa,&s->read);
    bind_framebuffer(0x8ca8,(GLuint)draw);glGetIntegerv(GL_READ_BUFFER,&s->buffer);
    if(color){
        GLint target;if(draw)glGetIntegerv(0x8825,&target);
        else {GLboolean twice;glGetBooleanv(GL_DOUBLEBUFFER,&twice);target=twice?GL_BACK:GL_FRONT;}
        glReadBuffer((GLenum)target);
    }
    glGetIntegerv(0x88ed,&s->pack);bind_buffer(0x88eb,0);
    glGetIntegerv(GL_PACK_ALIGNMENT,&s->alignment);glGetIntegerv(GL_PACK_ROW_LENGTH,&s->row_length);
    glGetIntegerv(GL_PACK_SKIP_ROWS,&s->skip_rows);glGetIntegerv(GL_PACK_SKIP_PIXELS,&s->skip_pixels);
    glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);
}
static void read_end(const ReadState *s){
    glPixelStorei(GL_PACK_ALIGNMENT,s->alignment);glPixelStorei(GL_PACK_ROW_LENGTH,s->row_length);
    glPixelStorei(GL_PACK_SKIP_ROWS,s->skip_rows);glPixelStorei(GL_PACK_SKIP_PIXELS,s->skip_pixels);
    bind_buffer(0x88eb,(GLuint)s->pack);glReadBuffer((GLenum)s->buffer);bind_framebuffer(0x8ca8,(GLuint)s->read);
}
static bool write_bmp(const wchar_t *path,const unsigned char *pixels,int w,int h,int bit){
    /* bit -2 = RGBA scene, -1 = raw stencil grayscale, >=0 = one stencil bit. */
    size_t count=(size_t)w*h;if(w<=0||h<=0||count>0x3fffffffu)return false;
    uint32_t *bgra=malloc(count*4);if(!bgra)return false;
    for(size_t i=0;i<count;i++){
        if(bit==-2){const unsigned char *p=pixels+i*4;bgra[i]=0xff000000u|((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2];}
        else {unsigned char v=bit<0?pixels[i]:((pixels[i]&(1u<<bit))?255:0);bgra[i]=0xff000000u|((uint32_t)v*0x10101u);}
    }
    BITMAPFILEHEADER file={0};BITMAPINFOHEADER info={0};
    file.bfType=0x4d42;file.bfOffBits=sizeof file+sizeof info;file.bfSize=file.bfOffBits+(DWORD)(count*4);
    info.biSize=sizeof info;info.biWidth=w;info.biHeight=h;info.biPlanes=1;info.biBitCount=32;info.biSizeImage=(DWORD)(count*4);
    FILE *f=_wfopen(path,L"wb");bool ok=false;
    if(f){ok=fwrite(&file,sizeof file,1,f)==1&&fwrite(&info,sizeof info,1,f)==1&&fwrite(bgra,4,count,f)==count;fclose(f);}
    free(bgra);return ok;
}
