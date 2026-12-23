#include "Game.hpp"
extern "C"
{
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
}

// Movies are decoded into main memory and shown from there directly. On other
// aspects the frame is drawn, in proportion, into the game's display buffer.
namespace mcdub
{
    namespace
    {
        struct Vertex
        {
            float u, v, x, y, z;
        };
        alignas(64) uint32_t list[256];
        alignas(64) PspGeContext saved;
        alignas(16) Vertex vertices[2];
        bool initialized;

        int ShowFrame(void* frame, int stride, int format, int sync)
        {
            RefreshAspect();
            const auto fit = ScreenTransform::around(240.0f, 136.0f, 1.0f);
            if (!fit.active || sceGeDrawSync(0) < 0 || sceGeSaveContext(&saved) < 0)
                return sceDisplaySetFrameBuf(frame, stride, format, sync);
            if (!initialized)
            {
                sceGuInit();
                initialized = true;
            }
            vertices[0] = {0.0f, 0.0f, fit.bx, fit.by, 0.0f};
            vertices[1] = {480.0f, 272.0f, fit.bx + 480.0f * fit.ax, fit.by + 272.0f * fit.ay, 0.0f};
            sceKernelDcacheWritebackRange(vertices, sizeof(vertices));
            sceGuStart(GU_DIRECT, list);
            sceGuDrawBuffer(GU_PSM_8888, nullptr, 512);
            sceGuOffset(2048 - 240, 2048 - 136);
            sceGuViewport(2048, 2048, 480, 272);
            sceGuScissor(0, 0, 480, 272);
            sceGuEnable(GU_SCISSOR_TEST);
            for (const int state : {GU_DEPTH_TEST, GU_ALPHA_TEST, GU_BLEND, GU_STENCIL_TEST, GU_CULL_FACE, GU_LIGHTING,
                                    GU_FOG, GU_COLOR_TEST, GU_COLOR_LOGIC_OP, GU_DITHER})
                sceGuDisable(state);
            sceGuPixelMask(0);
            sceGuClearColor(0xFF000000);
            sceGuClear(GU_COLOR_BUFFER_BIT);
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_8888, 0, 0, 0);
            sceGuTexImage(0, 512, 512, stride, frame);
            sceGuTexFlush();
            sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            sceGuTexWrap(GU_CLAMP, GU_CLAMP);
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, nullptr, vertices);
            sceGuFinish();
            sceGuSync(0, 0);
            sceGeRestoreContext(&saved);
            return sceDisplaySetFrameBuf(sceGeEdramGetAddr(), 512, PSP_DISPLAY_PIXEL_FORMAT_8888, sync);
        }
    } // namespace

    void InstallMovie()
    {
        injector::MakeCALL(pattern.get_first("80 20 04 00 21 20 04 02 0C 00 84 8C 00 02 05 34 03 00 06 34", 20), ShowFrame);
    }
} // namespace mcdub
