#pragma once
#ifdef ASI_OVERLAY
namespace GTA1Debug
{
    bool Block();
    void Tick();
    void View(int&, int&, int&, double);
    bool Message(HWND, UINT, WPARAM, LPARAM, LRESULT&);
    HDC Begin(HWND, HDC, int, int);
    void End(HWND, HDC, HDC);
}
#endif
