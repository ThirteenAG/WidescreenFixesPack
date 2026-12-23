module;

#include "stdafx.h"

export module Engine;

// What several modules need from the game's engine: its window and picture size, and the Flash movies its menus and
// HUD are made of (Scaleform GFx 4)
export namespace Engine
{
    GameRef<HWND> hWindow;
    GameRef<int> nScreenWidth;
    GameRef<int> nScreenHeight;
    GameRef<bool> bFullscreen;
    GameRef<float> fAspectRatio;

    constexpr float WideAspect = 16.0f / 9.0f;

    // The address a RIP-relative operand refers to; trailing: bytes of the instruction after the operand
    template<typename T>
    T* Operand(void* displacement, int trailing = 0)
    {
        auto address = static_cast<uint8_t*>(displacement);
        return reinterpret_cast<T*>(address + 4 + trailing + *reinterpret_cast<int32_t*>(address));
    }

    template<typename T>
    T& Field(void* object, size_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    float AspectRatio()
    {
        return *fAspectRatio.get_ptr();
    }
}

export namespace Flash
{
    struct Movie;

    struct Value
    {
        enum Type : uint32_t
        {
            Undefined = 0,
            Boolean = 2,
            Number = 5,
            String = 6,
            Managed = 0x40,
        };

        void* links[2]{};
        void* object = nullptr;
        uint32_t type = Undefined;
        union
        {
            double number = 0.0;
            bool boolean;
            const char* string;
        };
        uint64_t aux = 0;

        Value() = default;
        Value(double value) : type(Number), number(value) {}
        Value(int value) : type(Number), number(value) {}
        Value(bool value) : type(Boolean), number(0.0) { boolean = value; }
        Value(const char* value) : type(String), string(value) {}
        Value(const Value&) = default;
    };
    static_assert(sizeof(Value) == 0x30);

    using GetVariableFn = bool (*)(Movie* movie, Value* value, const char* path);
    using SetVariableFn = bool (*)(Movie* movie, const char* path, const Value* value, int type);
    using InvokeFn = bool (*)(Movie* movie, const char* method, Value* result, const Value* arguments, uint32_t count);
    GetVariableFn GetVariable = nullptr;
    SetVariableFn SetVariable = nullptr;
    InvokeFn Invoke = nullptr;

    // Frees what a returned string or object holds
    void Release(Value& value)
    {
        if (value.type & Value::Managed)
        {
            using ReleaseFn = void (*)(void* object, Value* value, void* data);
            (*static_cast<ReleaseFn**>(value.object))[2](value.object, &value, const_cast<char*>(value.string));
        }
        value.object = nullptr;
        value.type = Value::Undefined;
    }

    std::optional<double> Number(Movie* movie, const char* path)
    {
        Value value;
        GetVariable(movie, &value, path);
        std::optional<double> number;
        if (value.type == Value::Number)
            number = value.number;
        Release(value);
        return number;
    }

    bool Boolean(Movie* movie, const char* path)
    {
        Value value;
        GetVariable(movie, &value, path);
        const bool result = value.type == Value::Boolean && value.boolean;
        Release(value);
        return result;
    }

    void Set(Movie* movie, const char* path, const Value& value)
    {
        constexpr int Sticky = 1;
        SetVariable(movie, path, &value, Sticky);
    }

    void Call(Movie* movie, const char* method, std::initializer_list<Value> arguments = {})
    {
        Invoke(movie, method, nullptr, arguments.begin(), uint32_t(arguments.size()));
    }

    // The movie a menu screen or the HUD shows
    Movie* Of(void* screen)
    {
        constexpr size_t Renderable = 0x60;
        constexpr size_t MovieObject = 0x140;
        auto renderable = Engine::Field<void*>(screen, Renderable);
        return renderable ? Engine::Field<Movie*>(renderable, MovieObject) : nullptr;
    }
}

export namespace Engine
{
    void Init()
    {
        auto setWindow = hook::pattern("48 89 5C 24 08 57 48 83 EC 50 8B F9");
        hWindow.SetAddress(Operand<HWND>(setWindow.get_first(0xF)));

        // The new picture size, then: is a new swap chain asked for, fullscreen or not
        auto size = hook::pattern("89 35 ? ? ? ? 89 3D ? ? ? ? 44 38 35 ? ? ? ?");
        nScreenWidth.SetAddress(Operand<int>(size.get_first(2)));
        nScreenHeight.SetAddress(Operand<int>(size.get_first(8)));
        bFullscreen.SetAddress(Operand<bool>(size.get_first(0x18)));

        auto correctFov = hook::pattern("48 83 EC 38 0F 29 74 24 20 0F 28 F0 F3 0F 10 05 ? ? ? ?");
        fAspectRatio.SetAddress(Operand<float>(correctFov.get_first(0x36)));

        Flash::GetVariable = reinterpret_cast<Flash::GetVariableFn>(hook::pattern("48 8B 49 18 48 8B 01 48 FF A0 88 01 00 00").get_first());
        Flash::SetVariable = reinterpret_cast<Flash::SetVariableFn>(hook::pattern("48 8B 49 18 48 8B 01 48 FF A0 80 01 00 00").get_first());
        Flash::Invoke = reinterpret_cast<Flash::InvokeFn>(hook::pattern("48 8B 49 18 4C 8B 11 49 FF A2 C0 01 00 00").get_first());
    }
}
