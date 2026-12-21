#pragma once
// Included in the host's emulator namespace after Adapter and the shared input state.
namespace gl
{
    Adapter<asi_overlay::OpenGLOverlay> adapter;
    SafetyHookInline gdiSwap, wglSwap, destroy;
    HGLRC owner{};

    BOOL swap(HDC dc, SafetyHookInline& original)
    {
        if (drawing) return original.unsafe_call<BOOL>(dc);
        drawing = true;
        {
            std::unique_lock lock(drawMutex, std::try_to_lock);
            auto window = WindowFromDC(dc);
            auto current = wglGetCurrentContext();
            if (lock && current && wglGetCurrentDC() == dc && window && IsWindowVisible(window))
            {
                if (owner != current)
                {
                    if (owner) adapter.detach();
                    owner = current;
                    log("OpenGL window context.");
                }
                lastPresent = nativePresent = GetTickCount64();
                adapter.present(window, [&](auto& ui)
                {
                    ui.Present(dc, module);
                    static bool reported{};
                    if (!reported && ui.IsOpen())
                    {
                        reported = true;
                        log("OpenGL overlay open.");
                    }
                });
            }
        }
        auto result = original.unsafe_call<BOOL>(dc);
        drawing = false;
        return result;
    }

    BOOL WINAPI gdi(HDC dc) { return swap(dc, gdiSwap); }
    BOOL WINAPI wgl(HDC dc) { return swap(dc, wglSwap); }

    BOOL WINAPI removeContext(HGLRC rc)
    {
        {
            std::lock_guard lock(drawMutex);
            if (rc && rc == owner)
            {
                adapter.detach();
                owner = nullptr;
            }
        }
        return destroy.unsafe_call<BOOL>(rc);
    }

    void install()
    {
        auto library = GetModuleHandleW(L"opengl32.dll");
        gdiSwap = safetyhook::create_inline(GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "SwapBuffers"), gdi);
        wglSwap = safetyhook::create_inline(GetProcAddress(library, "wglSwapBuffers"), wgl);
        destroy = safetyhook::create_inline(GetProcAddress(library, "wglDeleteContext"), removeContext);
    }
}

namespace vk
{
    Adapter<asi_overlay::VulkanOverlay> adapter;
    SafetyHookInline instanceProc, deviceProc;
    VkInstance instance{};
    VkPhysicalDevice physical{};
    VkDevice device{};
    VkQueue graphics{};
    uint32_t family{};
    VkSurfaceKHR surface{};
    HWND window{};
    VkSwapchainKHR chain{};
    VkExtent2D extent{};
    VkFormat format{};
    VkImageUsageFlags usage{};
    std::vector<VkImage> images;

    PFN_vkVoidFunction load(const char* name, void*)
    {
        if (device)
            if (auto proc = deviceProc.unsafe_call<PFN_vkVoidFunction>(device, name)) return proc;
        return instanceProc.unsafe_call<PFN_vkVoidFunction>(instance, name);
    }

    // The loader and the driver's device dispatch may have different entry points.
    // Always forward through the one returned by the previous resolver.
    template<int Path> struct Dispatch
    {
        static inline PFN_vkCreateWin32SurfaceKHR surfaceNext{};
        static inline PFN_vkCreateDevice deviceNext{};
        static inline PFN_vkCreateSwapchainKHR chainNext{};
        static inline PFN_vkQueuePresentKHR presentNext{};
        static inline PFN_vkDestroySwapchainKHR freeChainNext{};
        static inline PFN_vkDestroyDevice freeDeviceNext{};

        static VkResult VKAPI_CALL createSurface(VkInstance inst, const VkWin32SurfaceCreateInfoKHR* info,
            const VkAllocationCallbacks* alloc, VkSurfaceKHR* out)
        {
            auto result = surfaceNext(inst, info, alloc, out);
            if (result == VK_SUCCESS)
            {
                std::lock_guard lock(drawMutex);
                instance = inst;
                surface = *out;
                window = info->hwnd;
            }
            return result;
        }

        static VkResult VKAPI_CALL createDevice(VkPhysicalDevice gpu, const VkDeviceCreateInfo* info,
            const VkAllocationCallbacks* alloc, VkDevice* out)
        {
            auto result = deviceNext(gpu, info, alloc, out);
            if (result != VK_SUCCESS) return result;
            std::lock_guard lock(drawMutex);
            if (!instance || (device && device != *out)) return result;
            auto props = PFN_vkGetPhysicalDeviceQueueFamilyProperties(load("vkGetPhysicalDeviceQueueFamilyProperties", nullptr));
            auto get = deviceProc.unsafe_call<PFN_vkGetDeviceQueue>(*out, "vkGetDeviceQueue");
            if (!props || !get) return result;
            uint32_t count{};
            props(gpu, &count, nullptr);
            std::vector<VkQueueFamilyProperties> families(count);
            props(gpu, &count, families.data());
            for (uint32_t i = 0; i < info->queueCreateInfoCount; ++i)
            {
                auto& q = info->pQueueCreateInfos[i];
                if (q.flags || q.queueFamilyIndex >= count || !(families[q.queueFamilyIndex].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
                physical = gpu;
                device = *out;
                family = q.queueFamilyIndex;
                get(device, family, 0, &graphics);
                break;
            }
            return result;
        }

        static VkResult VKAPI_CALL createChain(VkDevice dev, const VkSwapchainCreateInfoKHR* info,
            const VkAllocationCallbacks* alloc, VkSwapchainKHR* out)
        {
            auto result = chainNext(dev, info, alloc, out);
            if (result != VK_SUCCESS) return result;
            std::lock_guard lock(drawMutex);
            if (dev != device || surface != info->surface || !(info->imageUsage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) ||
                info->imageArrayLayers != 1 || (info->flags & VK_SWAPCHAIN_CREATE_PROTECTED_BIT_KHR)) return result;
            auto get = PFN_vkGetSwapchainImagesKHR(load("vkGetSwapchainImagesKHR", nullptr));
            uint32_t count{};
            if (!get || get(dev, *out, &count, nullptr) || !count) return result;
            std::vector<VkImage> next(count);
            if (get(dev, *out, &count, next.data())) return result;
            adapter.ui.BeforeReset();
            chain = *out;
            extent = info->imageExtent;
            format = info->imageFormat;
            usage = info->imageUsage;
            images = std::move(next);
            log("Vulkan swapchain.");
            return result;
        }

        static void VKAPI_CALL freeChain(VkDevice dev, VkSwapchainKHR old, const VkAllocationCallbacks* alloc)
        {
            {
                std::lock_guard lock(drawMutex);
                if (old && old == chain && dev == device)
                {
                    adapter.ui.BeforeReset();
                    chain = nullptr;
                    images.clear();
                }
            }
            freeChainNext(dev, old, alloc);
        }

        static void VKAPI_CALL freeDevice(VkDevice dev, const VkAllocationCallbacks* alloc)
        {
            {
                std::lock_guard lock(drawMutex);
                if (dev && dev == device)
                {
                    adapter.detach();
                    chain = nullptr;
                    graphics = nullptr;
                    device = nullptr;
                    images.clear();
                }
            }
            freeDeviceNext(dev, alloc);
        }

        static VkResult VKAPI_CALL presentImage(VkQueue queue, const VkPresentInfoKHR* info)
        {
            if (drawing || info->swapchainCount != 1) return presentNext(queue, info);
            VkPresentInfoKHR local = *info;
            VkSemaphore done{};
            drawing = true;
            {
                std::unique_lock lock(drawMutex, std::try_to_lock);
                if (lock && chain && chain == info->pSwapchains[0] && queue == graphics && IsWindowVisible(window))
                {
                    lastPresent = nativePresent = GetTickCount64();
                    adapter.present(window, [&](auto& ui)
                    {
                        asi_overlay::VulkanOverlay::Target target{ instance, physical, device, graphics, family,
                            chain, format, extent, images, load, nullptr, usage };
                        done = ui.Present(window, module, target, info->pImageIndices[0],
                            { info->pWaitSemaphores, info->waitSemaphoreCount }, queue);
                    });
                }
            }
            if (done)
            {
                static bool reported{};
                if (!reported)
                {
                    reported = true;
                    log("Vulkan overlay submitted.");
                }
                local.waitSemaphoreCount = 1;
                local.pWaitSemaphores = &done;
            }
            auto result = presentNext(queue, &local);
            drawing = false;
            return result;
        }

        static PFN_vkVoidFunction resolve(const char* name, PFN_vkVoidFunction proc)
        {
            if (!proc) return nullptr;
#define EMU_VK_BIND(symbol, next, hook) \
            if (!strcmp(name, #symbol)) \
            { \
                next = reinterpret_cast<PFN_##symbol>(proc); \
                return reinterpret_cast<PFN_vkVoidFunction>(hook); \
            }
            EMU_VK_BIND(vkCreateWin32SurfaceKHR, surfaceNext, createSurface)
            EMU_VK_BIND(vkCreateDevice, deviceNext, createDevice)
            EMU_VK_BIND(vkCreateSwapchainKHR, chainNext, createChain)
            EMU_VK_BIND(vkQueuePresentKHR, presentNext, presentImage)
            EMU_VK_BIND(vkDestroySwapchainKHR, freeChainNext, freeChain)
            EMU_VK_BIND(vkDestroyDevice, freeDeviceNext, freeDevice)
#undef EMU_VK_BIND
            return proc;
        }
    };

    PFN_vkVoidFunction VKAPI_CALL getDevice(VkDevice dev, const char* name)
    {
        return Dispatch<1>::resolve(name, deviceProc.unsafe_call<PFN_vkVoidFunction>(dev, name));
    }

    PFN_vkVoidFunction VKAPI_CALL getInstance(VkInstance inst, const char* name)
    {
        auto proc = instanceProc.unsafe_call<PFN_vkVoidFunction>(inst, name);
        if (!proc) return nullptr;
        if (!strcmp(name, "vkGetDeviceProcAddr")) return PFN_vkVoidFunction(getDevice);
        if (inst && !strcmp(name, "vkCreateDevice"))
        {
            std::lock_guard lock(drawMutex);
            if (!device) instance = inst;
        }
        return Dispatch<0>::resolve(name, proc);
    }

    void install()
    {
        // Keep the loader resident across renderer changes and capability probes.
        auto library = LoadLibraryW(L"vulkan-1.dll");
        if (!library) return;
        deviceProc = safetyhook::create_inline(GetProcAddress(library, "vkGetDeviceProcAddr"), getDevice);
        if (deviceProc) instanceProc = safetyhook::create_inline(GetProcAddress(library, "vkGetInstanceProcAddr"), getInstance);
        if (!instanceProc) log("Vulkan dispatch unavailable.");
    }
}

void installPresenters()
{
    gl::install();
    vk::install();
}
