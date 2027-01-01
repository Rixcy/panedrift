#import <AppKit/AppKit.h>
#include "../core/layout.hpp"

std::string displayID(NSScreen *screen);
pd::Format displayFormat(NSScreen *screen);

@interface PDSnapper : NSObject
- (void)setSettings:(const pd::Settings&)settings;
- (void)setEnabled:(BOOL)enabled;
@property(readonly) BOOL shortcutConflict;
@end
