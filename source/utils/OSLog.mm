#include <juce_core/juce_core.h>

#if JUCE_MAC || JUCE_IOS
#import <Foundation/Foundation.h>
#endif

void OSLog(const std::string &msg)
{
#if JUCE_MAC || JUCE_IOS
    NSLog(@"%@", [NSString stringWithUTF8String:msg.c_str()]);
#else
    DBG(msg);
#endif
}
