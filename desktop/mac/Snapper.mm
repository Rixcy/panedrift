#import "Snapper.h"
#import <ApplicationServices/ApplicationServices.h>
#import <Carbon/Carbon.h>
#include <deque>

std::string displayID(NSScreen *screen) {
    NSNumber *identifier = screen.deviceDescription[@"NSScreenNumber"];
    CFUUIDRef uuid = CGDisplayCreateUUIDFromDisplayID(identifier.unsignedIntValue);
    if (!uuid) return identifier.stringValue.UTF8String;
    NSString *name = CFBridgingRelease(CFUUIDCreateString(nullptr, uuid));
    CFRelease(uuid);
    return name.UTF8String;
}

pd::Format displayFormat(NSScreen *screen) {
    const NSSize size = screen.frame.size;
    return pd::screenFormat(int(size.width), int(size.height));
}

// AppKit uses a bottom-left origin. AX and the layout engine use top-left.
static pd::Rect workArea(NSScreen *screen) {
    NSRect r = screen.visibleFrame;
    return {int(NSMinX(r)), int(NSMaxY(NSScreen.screens.firstObject.frame) - NSMaxY(r)),
            int(r.size.width), int(r.size.height)};
}

static id attribute(id object, CFStringRef name) {
    CFTypeRef result = nullptr;
    if (!object || AXUIElementCopyAttributeValue((__bridge AXUIElementRef)object, name, &result) != kAXErrorSuccess)
        return nil;
    return CFBridgingRelease(result);
}

static id windowAt(int x, int y) {
    id system = CFBridgingRelease(AXUIElementCreateSystemWide());
    AXUIElementRef raw = nullptr;
    if (AXUIElementCopyElementAtPosition((__bridge AXUIElementRef)system, x, y, &raw) != kAXErrorSuccess) return nil;
    id item = CFBridgingRelease(raw);
    return [attribute(item, kAXRoleAttribute) isEqual:NSAccessibilityWindowRole]
        ? item : attribute(item, kAXWindowAttribute);
}

static std::optional<pd::Rect> windowFrame(id window) {
    if (!window) return std::nullopt;
    id position = attribute(window, kAXPositionAttribute);
    id size = attribute(window, kAXSizeAttribute);
    CGPoint p;
    CGSize s;
    if (!position || !size || !AXValueGetValue((__bridge AXValueRef)position, kAXValueTypeCGPoint, &p) ||
        !AXValueGetValue((__bridge AXValueRef)size, kAXValueTypeCGSize, &s)) return std::nullopt;
    return pd::Rect{int(p.x), int(p.y), int(s.width), int(s.height)};
}

static BOOL movable(id window) {
    if (!window || [attribute(window, CFSTR("AXFullScreen")) boolValue]) return NO;
    AXUIElementRef target = (__bridge AXUIElementRef)window;
    Boolean canMove = false, canResize = false;
    AXUIElementIsAttributeSettable(target, kAXPositionAttribute, &canMove);
    AXUIElementIsAttributeSettable(target, kAXSizeAttribute, &canResize);
    return canMove && canResize;
}

static BOOL place(id window, pd::Rect frame) {
    AXUIElementRef target = (__bridge AXUIElementRef)window;
    CGPoint p = CGPointMake(frame.x, frame.y);
    CGSize s = CGSizeMake(frame.w, frame.h);
    AXValueRef origin = AXValueCreate(kAXValueTypeCGPoint, &p);
    AXValueRef size = AXValueCreate(kAXValueTypeCGSize, &s);
    // First shrink oversized windows to fit the destination. Repeat after
    // moving because the source display can constrain a larger request.
    AXUIElementSetAttributeValue(target, kAXSizeAttribute, size);
    AXError moved = AXUIElementSetAttributeValue(target, kAXPositionAttribute, origin);
    AXError sized = AXUIElementSetAttributeValue(target, kAXSizeAttribute, size);
    CFRelease(origin);
    CFRelease(size);
    return moved == kAXErrorSuccess && sized == kAXErrorSuccess;
}

@interface PDOverlay : NSView {
@public
    pd::Zones zones;
    std::optional<pd::Rect> target;
    int gap;
}
@end

@implementation PDOverlay
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirtyRect {
    const pd::Rect size{0, 0, int(self.bounds.size.width), int(self.bounds.size.height)};
    NSColor *orange = [NSColor colorWithRed:1 green:0.32 blue:0.14 alpha:1];
    for (size_t i = 0; i <= zones.size(); ++i) {
        const bool active = i == zones.size();
        if (active && !target) break;
        auto r = pd::frame(active ? *target : zones[i], size, gap);
        auto box = NSInsetRect(NSMakeRect(r.x, r.y, r.w, r.h), 2, 2);
        NSBezierPath *path = [NSBezierPath bezierPathWithRoundedRect:box xRadius:14 yRadius:14];
        NSColor *tint = active ? orange : NSColor.blackColor;
        [[tint colorWithAlphaComponent:active ? 0.36 : 0.19] setFill];
        [path fill];
        [(active ? orange : [NSColor.whiteColor colorWithAlphaComponent:0.75]) setStroke];
        path.lineWidth = active ? 4 : 1;
        [path stroke];
    }
    for (size_t i = 0; i < zones.size(); ++i) {
        auto r = pd::frame(zones[i], size, gap);
        auto box = NSMakeRect(r.x, r.y, r.w, r.h);
        const bool lit = target && target->joined(zones[i]) == *target;
        NSString *number = @(i + 1).stringValue;
        NSDictionary *attributes = @{NSFontAttributeName:[NSFont systemFontOfSize:24 weight:NSFontWeightMedium],
                                     NSForegroundColorAttributeName:NSColor.whiteColor};
        NSSize text = [number sizeWithAttributes:attributes];
        auto badge = NSMakeRect(NSMidX(box)-24, NSMidY(box)-24, 48, 48);
        [(lit ? orange : [NSColor.blackColor colorWithAlphaComponent:0.62]) setFill];
        [[NSBezierPath bezierPathWithRoundedRect:badge xRadius:14 yRadius:14] fill];
        [number drawAtPoint:NSMakePoint(NSMidX(box)-text.width/2, NSMidY(box)-text.height/2) withAttributes:attributes];
    }
}
@end

struct SavedFrame { __strong id window; pd::Rect frame; };

@interface PDSnapper ()
- (void)hotKey:(UInt32)digit;
@end

static OSStatus handleHotKey(EventHandlerCallRef, EventRef event, void *context) {
    EventHotKeyID key{};
    GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, nullptr, sizeof(key), nullptr, &key);
    if (key.signature != 'PDrf') return eventNotHandledErr;
    [(__bridge PDSnapper *)context hotKey:key.id];
    return noErr;
}

@implementation PDSnapper {
    pd::Settings _settings;
    std::deque<SavedFrame> _history;
    id _monitor;
    EventHotKeyRef _hotKeys[10];
    EventHandlerRef _handler;
    id _dragged;
    pd::Rect _before;
    pd::Selection _selection;
    NSScreen *_display;
    NSPanel *_panel;
    PDOverlay *_overlay;
}

- (instancetype)init {
    if ((self = [super init])) {
        _panel = [[NSPanel alloc] initWithContentRect:NSZeroRect
            styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
            backing:NSBackingStoreBuffered defer:NO];
        _panel.backgroundColor = NSColor.clearColor;
        _panel.opaque = NO;
        _panel.ignoresMouseEvents = YES;
        _panel.hasShadow = NO;
        _panel.hidesOnDeactivate = NO;
        _panel.level = NSPopUpMenuWindowLevel;
        _panel.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorStationary;
        _overlay = [[PDOverlay alloc] initWithFrame:NSZeroRect];
        _panel.contentView = _overlay;
        EventTypeSpec type{kEventClassKeyboard, kEventHotKeyPressed};
        InstallApplicationEventHandler(handleHotKey, 1, &type, (__bridge void *)self, &_handler);
    }
    return self;
}

- (void)hideOverlay {
    _display = nil;
    _selection = {};
    if (_panel.visible) [_panel orderOut:nil];
}

- (void)setSettings:(const pd::Settings&)settings {
    [self hideOverlay];
    _dragged = nil;
    _settings = settings;
    if (_monitor) {
        [self setEnabled:NO];
        [self setEnabled:YES];
    }
}

- (void)setEnabled:(BOOL)enabled {
    if (enabled == (_monitor != nil)) return;
    if (!enabled) {
        [NSEvent removeMonitor:_monitor];
        _monitor = nil;
        _dragged = nil;
        [self hideOverlay];
        for (auto& key : _hotKeys) {
            if (key) UnregisterEventHotKey(key);
            key = nullptr;
        }
        return;
    }
    __weak PDSnapper *weakSelf = self;
    _monitor = [NSEvent addGlobalMonitorForEventsMatchingMask:
        NSEventMaskLeftMouseDown | NSEventMaskLeftMouseDragged | NSEventMaskLeftMouseUp | NSEventMaskFlagsChanged
        handler:^(NSEvent *event){ [weakSelf mouseEvent:event]; }];
    _shortcutConflict = !_monitor || !_handler;
    if (!_monitor || !_handler) return;
    const UInt32 codes[] = {kVK_ANSI_0,kVK_ANSI_1,kVK_ANSI_2,kVK_ANSI_3,kVK_ANSI_4,
                            kVK_ANSI_5,kVK_ANSI_6,kVK_ANSI_7,kVK_ANSI_8,kVK_ANSI_9};
    size_t count = 0;
    for (NSScreen *screen in NSScreen.screens)
        count = std::max(count, _settings.zones(displayID(screen), displayFormat(screen)).size());
    for (UInt32 i = 0; i <= count; ++i) {
        EventHotKeyID identifier{'PDrf', i};
        if (RegisterEventHotKey(codes[i], controlKey | optionKey, identifier, GetApplicationEventTarget(), 0, &_hotKeys[i]) != noErr)
            _shortcutConflict = YES;
    }
}

- (void)snap:(id)window from:(pd::Rect)before to:(pd::Rect)destination {
    if (!place(window, destination)) { NSBeep(); return; }
    for (const auto& saved : _history) if ([saved.window isEqual:window]) return;
    _history.push_back({window, before});
    if (_history.size() > 64) _history.pop_front();
}

- (void)hotKey:(UInt32)digit {
    NSRunningApplication *app = NSWorkspace.sharedWorkspace.frontmostApplication;
    if (!_monitor || !app || app.processIdentifier == NSProcessInfo.processInfo.processIdentifier) return;
    id element = CFBridgingRelease(AXUIElementCreateApplication(app.processIdentifier));
    id window = attribute(element, kAXFocusedWindowAttribute);
    auto before = windowFrame(window);
    if (!before || !movable(window)) return;
    if (!digit) {
        for (auto it = _history.begin(); it != _history.end(); ++it) {
            if (![it->window isEqual:window]) continue;
            if (place(window, it->frame)) _history.erase(it);
            return;
        }
        return;
    }
    NSScreen *best = nil;
    CGFloat largest = 0;
    for (NSScreen *screen in NSScreen.screens) {
        const auto area = workArea(screen);
        auto intersection = NSIntersectionRect(NSMakeRect(before->x,before->y,before->w,before->h),
                                               NSMakeRect(area.x,area.y,area.w,area.h));
        CGFloat pixels = intersection.size.width * intersection.size.height;
        if (pixels > largest) { best = screen; largest = pixels; }
    }
    if (!best) return;
    const auto display = displayID(best);
    const auto& zones = _settings.zones(display, displayFormat(best));
    if (digit <= zones.size()) [self snap:window from:*before to:pd::frame(zones[digit - 1], workArea(best), _settings.profile(display).gap)];
}

- (void)mouseEvent:(NSEvent *)event {
    const bool released = event.type == NSEventTypeLeftMouseUp;
    if (event.type == NSEventTypeFlagsChanged && !_dragged) return;
    NSPoint p = NSEvent.mouseLocation;
    int x = int(p.x), y = int(NSMaxY(NSScreen.screens.firstObject.frame) - p.y);
    if (event.type == NSEventTypeLeftMouseDown) {
        [self hideOverlay];
        _dragged = windowAt(x, y);
        auto initial = windowFrame(_dragged);
        if (initial) _before = *initial;
        else _dragged = nil;
        return;
    }
    if (!_dragged) return;
    id window = _dragged;
    if (released) _dragged = nil;
    if (!(event.modifierFlags & NSEventModifierFlagShift)) { [self hideOverlay]; return; }
    if (!_display) {
        // A selection inside a document or dragging a resize edge must not snap.
        auto now = windowFrame(window);
        if (!now || now->w != _before.w || now->h != _before.h ||
            (std::abs(now->x - _before.x) < 3 && std::abs(now->y - _before.y) < 3) || !movable(window)) return;
    }
    NSScreen *screen = nil;
    for (NSScreen *candidate in NSScreen.screens) if (NSPointInRect(p, candidate.frame)) screen = candidate;
    if (!screen) { [self hideOverlay]; return; }
    if (_display != screen) {
        _selection = {};
        _display = screen;
        const auto display = displayID(screen);
        _overlay->zones = _settings.zones(display, displayFormat(screen));
        _overlay->gap = _settings.profile(display).gap;
        [_panel setFrame:screen.visibleFrame display:NO];
        _overlay.needsDisplay = YES;
    }
    const auto work = workArea(screen);
    const auto zone = _selection.update(_overlay->zones, work, x, y, event.modifierFlags & NSEventModifierFlagControl);
    if (released) {
        [self hideOverlay];
        if (zone) [self snap:window from:_before to:pd::frame(*zone, work, _overlay->gap)];
    } else {
        if (!_panel.visible || !(zone == _overlay->target)) {
            _overlay->target = zone;
            _overlay.needsDisplay = YES;
        }
        if (!_panel.visible) [_panel orderFrontRegardless];
    }
}

- (void)dealloc {
    [self setEnabled:NO];
    if (_handler) RemoveEventHandler(_handler);
}
@end
