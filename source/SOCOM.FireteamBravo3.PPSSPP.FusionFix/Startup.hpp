#pragma once
namespace Startup
{
inline bool skipPressStart{ true };
inline constexpr const char* dispatchSignature = "3C 00 04 8E 00 00 A5 8F 10 00 84 24 00 00 86 84 04 00 AC C7 04 00 87 8C 21 20 06 02 09 F8 E0 00 08 00 AD C7";
inline SafetyMipsMid dispatchHook;
inline SafetyMipsInline noticeHook;
inline injector::hook_back<int(const char*)> notice;
inline int Notice(const char* key)
{
    if (options.skipIntro && (std::strcmp(key, "text_autosave_warning") == 0 ||
        std::strcmp(key, "text_profile_loaded") == 0 ||
        std::strcmp(key, "text_create_new_profile") == 0))
        return 0;
    return notice.fun(key);
}
inline void Install()
{
    const auto noticeCall = Hud::Required("? ? A5 24 ? ? 05 3C 25 20 00 02 ? ? ? ? ? ? A5 24 ? ? 24 8E 01 00 05 34", 12);
    const uintptr_t wrapper = injector::GetBranchDestination(noticeCall).as_int();
    const uintptr_t noticeSite = injector::GetBranchDestination(wrapper + 8).as_int();
    noticeHook = safetymips::create_inline(noticeSite, Notice);
    notice.fun = noticeHook.original<decltype(notice.fun)>();
    if (!skipPressStart)
        return;
    safetymips::Options scalar;
    scalar.preserve = PSP_HOOK_SAVE_FPU;
    // Each screen runs this loop on the menu's own coroutine, and profile creation waits
    // there for further screens. Press Start through it: calling the title screen's handler
    // from the render thread left both threads waiting for each other without a profile.
    dispatchHook = safetymips::create_mid(Hud::Required(dispatchSignature), [](SafetyMipsContext& regs)
    {
        const auto name = *reinterpret_cast<const char* const*>(uintptr_t(regs.s0) + 4);
        if (std::strcmp(name, "StartScreen") == 0)
            *reinterpret_cast<uint32_t*>(uintptr_t(regs.sp)) = 0x40;
    }, scalar);
}
}
