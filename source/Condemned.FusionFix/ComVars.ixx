module;

#include <stdafx.h>

export module ComVars;

export struct INI
{
    int WindowMode;
    bool SkipIntro;
} IniFile;

export GameRef<void*> interfaceManager;
export GameRef<void*> provider;
export GameRef<void*> overlayFirst;
export GameRef<void*> overlaySecond;
export GameRef<void*> connection;
export GameRef<void*> gameState;
