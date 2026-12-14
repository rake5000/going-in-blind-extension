#pragma once
#include <math.h>

/* Native GLSL multiplies row vectors: world * view * projection.
   GL returns each matrix in column-major storage. Invert the combined
   matrix in double precision; upload in the same column-major order. */
static bool map_clip_inverse(const GLfloat view[16],const GLfloat projection[16],
                             GLfloat out[16]){
    double a[4][8]={{0}};
    for(int r=0;r<4;r++){
        for(int c=0;c<4;c++){
            for(int k=0;k<4;k++)a[r][c]+=(double)view[k*4+r]*projection[c*4+k];
            if(!isfinite(a[r][c]))return false;
        }
        a[r][r+4]=1.0;
    }
    for(int c=0;c<4;c++){
        int pivot=c;
        for(int r=c+1;r<4;r++)if(fabs(a[r][c])>fabs(a[pivot][c]))pivot=r;
        if(fabs(a[pivot][c])<1e-12)return false;
        if(pivot!=c)for(int k=0;k<8;k++){double tmp=a[c][k];a[c][k]=a[pivot][k];a[pivot][k]=tmp;}
        double scale=a[c][c];for(int k=0;k<8;k++)a[c][k]/=scale;
        for(int r=0;r<4;r++)if(r!=c){
            double f=a[r][c];for(int k=0;k<8;k++)a[r][k]-=f*a[c][k];
        }
    }
    for(int r=0;r<4;r++)for(int c=0;c<4;c++){
        out[c*4+r]=(GLfloat)a[r][c+4];
        if(!isfinite(out[c*4+r]))return false;
    }
    return true;
}
