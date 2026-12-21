#pragma once
#ifdef ASI_OVERLAY
namespace RdrDebug
{
    void Init();
    void Shutdown();
    void Mouse(float& x, float& y, float& wheel, bool* buttons);
}
#endif
