#pragma once
#if defined(DEBUG) && defined(_DEBUG) && !defined(NDEBUG) && !defined(WFP_CONSOLE_DEBUG)
#define WFP_CONSOLE_DEBUG 1
#endif
