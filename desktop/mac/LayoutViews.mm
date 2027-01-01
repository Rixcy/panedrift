#import "LayoutViews.h"

NSColor *accent() { return [NSColor colorWithSRGBRed:1 green:0.39 blue:0.22 alpha:1]; }

static NSRect rect(pd::Rect r) { return NSMakeRect(r.x, r.y, r.w, r.h); }

static void panel(NSRect box, CGFloat radius, NSColor *color, NSColor *border = nil, CGFloat width = 1) {
    NSBezierPath *path = [NSBezierPath bezierPathWithRoundedRect:box xRadius:radius yRadius:radius];
    [color setFill];
    [path fill];
    if (border) {
        [border setStroke];
        path.lineWidth = width;
        [path stroke];
    }
}

static void text(NSString *value, CGFloat x, CGFloat y, CGFloat size, NSColor *color,
                 NSFontWeight weight, BOOL centered = YES) {
    NSDictionary *attributes = @{NSFontAttributeName:[NSFont systemFontOfSize:size weight:weight],
                                 NSForegroundColorAttributeName:color};
    NSSize extent = [value sizeWithAttributes:attributes];
    if (centered) x -= extent.width / 2;
    [value drawAtPoint:NSMakePoint(x, y - extent.height / 2) withAttributes:attributes];
}

static void drawTiles(const pd::Zones& zones, pd::Rect bounds, NSColor *color) {
    for (size_t i = 0; i < zones.size(); ++i) {
        auto tile = pd::frame(zones[i], bounds);
        tile.w = std::max(1, tile.w - 2);
        tile.h = std::max(1, tile.h - 2);
        panel(rect(tile), 1.8, i ? [color colorWithAlphaComponent:0.62] : color);
    }
}

NSImage *thumbnail(pd::Zones zones) {
    NSImage *image = [NSImage imageWithSize:NSMakeSize(27, 17) flipped:YES drawingHandler:^BOOL(NSRect bounds) {
        drawTiles(zones, {0,0,int(NSWidth(bounds)) + 2,int(NSHeight(bounds)) + 2}, NSColor.blackColor);
        return YES;
    }];
    [image setTemplate:YES];
    return image;
}

@implementation PDPreset {
    NSTrackingArea *_tracking;
    BOOL _hover;
}
- (BOOL)isFlipped { return YES; }
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_tracking) [self removeTrackingArea:_tracking];
    _tracking = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseEnteredAndExited |
        NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)mouseEntered:(NSEvent *)event { _hover = YES; self.needsDisplay = YES; }
- (void)mouseExited:(NSEvent *)event { _hover = NO; self.needsDisplay = YES; }
- (void)drawRect:(NSRect)dirtyRect {
    const BOOL activity = self.tag >= 0 && self.tag < pd::activityCount;
    const BOOL selected = self.state == NSControlStateValueOn;
    NSColor *peach = [NSColor colorWithSRGBRed:1 green:0.53 blue:0.38 alpha:1];
    NSColor *color = selected ? peach : NSColor.labelColor;
    NSColor *white = NSColor.whiteColor;
    NSColor *fill = selected ? [accent() colorWithAlphaComponent:0.15] :
        [white colorWithAlphaComponent:self.highlighted ? 0.16 : _hover ? 0.09 : 0.032];
    if (selected || !activity || _hover || self.highlighted) {
        panel(NSInsetRect(self.bounds, 0.5, 0.5), 9, fill,
              selected ? [accent() colorWithAlphaComponent:0.6] : [white colorWithAlphaComponent:0.095]);
    }
    NSColor *tint = selected ? accent() : [NSColor colorWithSRGBRed:0.62 green:0.64 blue:0.70 alpha:1];
    const CGFloat cx = NSMidX(self.bounds), cy = NSMidY(self.bounds);
    if (self.image) {
        NSImage *icon = [self.image imageWithSymbolConfiguration:
            [NSImageSymbolConfiguration configurationWithPaletteColors:@[color]]];
        NSSize size = icon.size;
        NSRect box = NSMakeRect((activity ? 23 : cx) - size.width / 2, (activity ? cy : 21) - size.height / 2,
                                size.width, size.height);
        [icon drawInRect:box fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    }
    if (activity) {
        text(self.title, 44, cy, 14, color, NSFontWeightMedium, NO);
        if (!zones.empty()) drawTiles(zones, pd::fitPreview({int(NSWidth(self.bounds)) - 51, int(cy) - 11, 40, 24}, work), tint);
    } else {
        drawTiles(zones, {int(cx) - 16, 10, 34, 23}, tint);
        text(self.title, cx, 45, 12, color, NSFontWeightRegular);
    }
}
@end

@implementation PDCanvas
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (pd::Rect)board { return pd::fitPreview({0,0,int(NSWidth(self.bounds)),int(NSHeight(self.bounds))}, work); }

- (void)resetCursorRects {
    const auto board = self.board;
    [self addCursorRect:rect(board) cursor:NSCursor.crosshairCursor];
    for (const auto& zone : editor.zones) [self addCursorRect:rect(pd::frame(zone, board)) cursor:NSCursor.openHandCursor];
    if (editor.selected >= 0) [self addCursorRect:rect(editor.handle(board)) cursor:NSCursor.crosshairCursor];
}

- (void)drawRect:(NSRect)dirtyRect {
    const auto board = self.board;
    NSColor *white = NSColor.whiteColor;
    if (NSWidth(self.bounds) - board.w > 24 || NSHeight(self.bounds) - board.h > 24) {
        panel(NSInsetRect(self.bounds, 0.5, 0.5), 13, [NSColor.blackColor colorWithAlphaComponent:0.2],
              [white colorWithAlphaComponent:0.12]);
        [[white colorWithAlphaComponent:0.14] setFill];
        for (int x = 11; x < NSWidth(self.bounds); x += 18) for (int y = 10; y < NSHeight(self.bounds); y += 18)
            [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x, y, 1.5, 1.5)] fill];
    }
    [[NSBezierPath bezierPathWithRoundedRect:rect(board) xRadius:13 yRadius:13] addClip];
    NSImage *image = [NSImage imageNamed:@"valley"];
    auto source = pd::fitPreview({0,0,int(image.size.width),int(image.size.height)}, board);
    source.x = (int(image.size.width) - source.w) * 4 / 5;
    [image drawInRect:rect(board) fromRect:rect(source) operation:NSCompositingOperationSourceOver
             fraction:1 respectFlipped:YES hints:nil];
    [[NSColor.blackColor colorWithAlphaComponent:editor.zones.empty() ? 0.46 : 0.15] setFill];
    NSRectFillUsingOperation(rect(board), NSCompositingOperationSourceOver);
    if (editor.dragging() || editor.zones.empty()) {
        [[white colorWithAlphaComponent:0.55] setFill];
        for (int x = 1; x < pd::columns; ++x) for (int y = 1; y < pd::rows; ++y) {
            auto p = pd::frame({x,y,1,1}, board);
            [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x-1,p.y-1,2,2)] fill];
        }
    }
    if (editor.zones.empty()) {
        NSString *prompt = board.w < 235 ? @"Drag to draw" : @"Drag to draw your first zone";
        const CGFloat cx = NSMidX(self.bounds), cy = NSMidY(self.bounds), width = std::min(220, board.w - 8);
        panel(NSMakeRect(cx - width / 2, cy - 20, width, 40), 10, [NSColor colorWithWhite:0.08 alpha:0.88]);
        text(prompt, cx, cy, 14, white, NSFontWeightMedium);
        return;
    }
    NSColor *tint = pd::valid(editor.zones) ? accent() : NSColor.systemRedColor;
    const int previewGap = (gap * board.w + work.w / 2) / work.w;
    for (int i = 0; i < int(editor.zones.size()); ++i) {
        const bool selected = i == editor.selected;
        const auto zone = editor.zones[i];
        const auto r = pd::frame(zone, board, previewGap);
        const CGFloat inset = std::min({3, r.w / 6, r.h / 6});
        const auto box = NSInsetRect(rect(r), inset, inset);
        NSColor *fill = selected ? [NSColor colorWithSRGBRed:0.19 green:0.09 blue:0.13 alpha:0.38] :
                                   [NSColor colorWithSRGBRed:0.04 green:0.08 blue:0.17 alpha:0.45];
        panel(box, 9, fill, selected ? tint : [white colorWithAlphaComponent:0.68], selected ? 2 : 1);
        const auto cx = NSMidX(box), cy = NSMidY(box), w = NSWidth(box), h = NSHeight(box);
        if (selected && std::min(w, h) > 26) {
            [tint setStroke];
            NSBezierPath *grip = [NSBezierPath bezierPath];
            grip.lineWidth = 2;
            grip.lineCapStyle = NSLineCapStyleRound;
            for (int n : {11, 16}) {
                [grip moveToPoint:NSMakePoint(NSMaxX(box)-n, NSMaxY(box)-6)];
                [grip lineToPoint:NSMakePoint(NSMaxX(box)-6, NSMaxY(box)-n)];
            }
            [grip stroke];
        }
        NSString *number = @(i + 1).stringValue;
        if (std::min(w, h) < 42) {
            if (std::min(w, h) >= 10) text(number, cx, cy, 11, white, NSFontWeightSemibold);
            continue;
        }
        const bool role = activity && !editor.dragging() && w > 80 && h > 68;
        const bool horizontal = activity && !editor.dragging() && w > 160 && h >= 46 && h < 100;
        const bool details = w > 100 && h >= 100;
        const CGFloat x = horizontal ? cx - 41 : cx;
        const CGFloat y = horizontal ? cy : cy - (role ? 14 : 0) - (details ? 10 : 0);
        panel(NSMakeRect(x - 17, y - 17, 34, 34), 10, selected ? accent() : [NSColor.blackColor colorWithAlphaComponent:0.5],
              [white colorWithAlphaComponent:0.52], 0.75);
        text(number, x, y, 18, white, NSFontWeightSemibold);
        if (horizontal || role) text(@(activity->roles[i]), horizontal ? cx - 12 : cx, horizontal ? cy - 9 : y + 34,
                                     15, white, NSFontWeightSemibold, !horizontal);
        if (horizontal || details) {
            auto target = pd::frame(zone, work, gap);
            NSString *size = [NSString stringWithFormat:@"%d × %d pt", target.w, target.h];
            text(size, horizontal ? cx - 12 : cx, horizontal ? cy + 10 : y + (role ? 54 : 34),
                 12, white, NSFontWeightRegular, !horizontal);
        }
    }
}

- (void)mouseDown:(NSEvent *)event {
    [self.window makeFirstResponder:self];
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    if (editor.begin(self.board, int(p.x), int(p.y))) self.needsDisplay = YES;
}
- (void)mouseDragged:(NSEvent *)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    editor.move(self.board, int(p.x), int(p.y));
    self.needsDisplay = YES;
}
- (void)mouseUp:(NSEvent *)event {
    if (editor.dragging() && !editor.end()) NSBeep();
    self.changed();
}
- (void)keyDown:(NSEvent *)event {
    const int count = int(editor.zones.size());
    const int number = event.charactersIgnoringModifiers.intValue;
    if (event.keyCode == 51 || event.keyCode == 117) editor.erase();
    else if (event.keyCode == 53 && editor.dragging()) editor.end(true);
    else if (editor.dragging() || !count) return;
    else if (number > 0 && number <= count) editor.selected = number - 1;
    else if (event.keyCode == 123 || event.keyCode == 126) editor.selected = (editor.selected + count - 1) % count;
    else if (event.keyCode == 124 || event.keyCode == 125) editor.selected = (editor.selected + 1) % count;
    else { [super keyDown:event]; return; }
    self.changed();
}
@end
