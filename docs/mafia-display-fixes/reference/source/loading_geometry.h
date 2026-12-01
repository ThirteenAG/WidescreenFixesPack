/* Render-only horizontal mapping. Coordinates are engine pixels, not desktop pixels. */
#ifndef LOADING_GEOMETRY_H
#define LOADING_GEOMETRY_H
typedef struct { float x, width, relative_x; } HorizontalGeometry;
static int loading_scale(float renderer_width, float root_x, float root_width, float *scale) {
    /* Only expand a centered, narrower canvas. Comparisons reject NaN/Inf. */
    if (!(renderer_width >= 1.0f && renderer_width <= 65536.0f &&
          root_width >= 1.0f && root_width < renderer_width - 1.0f && root_x >= 0.0f)) return 0;
    float center_error = 2.0f * root_x + root_width - renderer_width;
    if (!(center_error >= -2.0f && center_error <= 2.0f)) return 0;
    *scale = renderer_width / root_width;
    return *scale >= 1.0f && *scale <= 16.0f;
}
static HorizontalGeometry loading_transform(HorizontalGeometry before, float root_x, float scale) {
    HorizontalGeometry after;
    after.x = (before.x - root_x) * scale;
    after.width = before.width * scale;
    after.relative_x = after.x;
    return after;
}
#endif
