#pragma once


#include <string>
#include <juce_core/juce_core.h>

#ifdef __cplusplus
extern "C++" {
#endif

void OSLog(const std::string& msg);
#ifdef __cplusplus
}
#endif
