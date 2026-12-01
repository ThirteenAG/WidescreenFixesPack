#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../source/loading_geometry.h"
static void eq(float a,float b){assert(fabsf(a-b)<0.02f);}
int main(void){
    float scale;
    assert(!loading_scale(1440,0,1440,&scale)); /* native 4:3 */
    assert(!loading_scale(1920,0,1920,&scale)); /* already fills screen */
    assert(!loading_scale(1920,0,1440,&scale)); /* non-centered layout */
    assert(!loading_scale(1920,0,0,&scale));
    assert(!loading_scale(1920,NAN,1440,&scale));
    assert(!loading_scale(INFINITY,0,1440,&scale));
    const float widths[]={1920,2560,3440,3840,5120,7680};
    const float heights[]={1080,1440,1440,2160,1440,2160};
    for(int i=0;i<6;i++){
        float native=heights[i]*4.0f/3.0f,x=(widths[i]-native)/2;
        assert(loading_scale(widths[i],x,native,&scale));
        HorizontalGeometry h={x,native,0},v=loading_transform(h,x,scale);
        eq(v.x,0);eq(v.width,widths[i]);eq(v.relative_x,0);
        printf("PASS: %.0fx%.0f -> factor %.6f\n",widths[i],heights[i],scale);
    }
    /* Actual runtime geometry from memdumps.zip, 2560x1440. */
    assert(loading_scale(2560,320,1920.000122f,&scale));
    HorizontalGeometry body={800,1440,480.0000305f};
    HorizontalGeometry left={315.200012f,676.800049f,-4.80000019f};
    HorizontalGeometry result=loading_transform(body,320,scale);
    eq(result.x,640);eq(result.width,1920);eq(result.x+result.width,2560);
    result=loading_transform(left,320,scale);
    eq(result.x,-6.4f);eq(result.width,902.4f);
    /* A fresh draw always consumes the original snapshot, not last frame's output. */
    for(int i=0;i<10000;i++){result=loading_transform(body,320,scale);eq(result.x,640);eq(result.width,1920);}
    puts("PASS: captured geometry, unchanged/full-width/invalid layouts, repeat mapping");
    return 0;
}
