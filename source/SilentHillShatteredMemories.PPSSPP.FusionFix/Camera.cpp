#include "Game.hpp"
#include "Shared/Console/Debug/Config.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif

namespace shsm
{
    namespace
    {
        SafetyMipsInline viewHook;
        injector::hook_back<int(bool, uintptr_t, float, float)> setView;

        // The tangent is half the width of a 16:9 view; the game derives the
        // height from it. A wider screen shows more at the sides and a narrower one
        // more above and below, so the phone in Harry's hand always fits. The
        // camera's frustum culling uses the same view window.
        int SetView(bool wide, uintptr_t camera, float tangent, float zoom)
        {
            const float widening = targetAspect / nativeAspect;
            if (widening < 1.0f)
                tangent /= widening;
#ifdef WFP_CONSOLE_DEBUG
            debug::tangent = tangent * fovFactor * widening;
#endif
            const int result = setView.fun(wide, camera, tangent * fovFactor, zoom);
            constexpr unsigned viewWindow = 104, inverseViewWindow = 112;
            at<float>(camera + viewWindow) *= widening;
            at<float>(camera + inverseViewWindow) /= widening;
            return result;
        }
    } // namespace

    void InstallCamera()
    {
        viewHook = safetymips::create_inline(sites::setView, SetView);
        setView.fun = viewHook.original<decltype(setView.fun)>();
#ifdef WFP_CONSOLE_DEBUG
        if (!debug::install())
            logger.WriteF("Debug camera: not found\n");
#endif
    }
} // namespace shsm
