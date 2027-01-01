#import <AppKit/AppKit.h>
#include "../core/editor.hpp"

NSColor *accent();
NSImage *thumbnail(pd::Zones zones);

@interface PDPreset : NSButton {
@public
    pd::Zones zones;
    pd::Rect work;
}
@end

@interface PDCanvas : NSView {
@public
    pd::Editor editor;
    pd::Rect work;
    const pd::Activity *activity;
    int gap;
}
@property(copy) void (^changed)(void);
@end
