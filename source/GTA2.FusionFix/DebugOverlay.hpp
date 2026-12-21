#pragma once
#ifdef ASI_OVERLAY
namespace GTA2Debug
{
    void Install();
    bool Message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result);
    bool Block();
    void Player(void* player);
    bool View(int* position);
}
#endif
