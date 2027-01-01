#import "Panels.h"
#import "LayoutViews.h"

static constexpr int editorWidth = 964, editorHeight = 650;

@interface PDContent : NSView
@end

@implementation PDContent
- (BOOL)isFlipped { return YES; }
@end

static NSWindow *panel() {
    NSRect frame = NSMakeRect(0, 0, editorWidth, editorHeight);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskFullSizeContentView;
    NSWindow *window = [[NSWindow alloc] initWithContentRect:frame styleMask:style
        backing:NSBackingStoreBuffered defer:NO];
    window.contentView = [[PDContent alloc] initWithFrame:frame];
    window.title = @"Panedrift";
    window.releasedWhenClosed = NO;
    window.backgroundColor = [NSColor colorWithSRGBRed:0.086 green:0.09 blue:0.106 alpha:1];
    window.titleVisibility = NSWindowTitleHidden;
    window.titlebarAppearsTransparent = YES;
    [window center];
    return window;
}

static NSTextField *label(NSView *view, NSString *text, NSRect frame, CGFloat size = 13, BOOL bold = NO) {
    NSTextField *field = [NSTextField labelWithString:text];
    field.font = [NSFont systemFontOfSize:size weight:bold ? NSFontWeightSemibold : NSFontWeightRegular];
    field.textColor = bold ? NSColor.labelColor : NSColor.secondaryLabelColor;
    field.lineBreakMode = NSLineBreakByTruncatingTail;
    field.frame = frame;
    [view addSubview:field];
    return field;
}

static NSButton *button(NSView *view, NSString *title, NSRect frame, id target, SEL action, NSString *symbol = nil) {
    NSButton *control = [NSButton buttonWithTitle:title target:target action:action];
    control.frame = frame;
    if (symbol) {
        control.image = [NSImage imageWithSystemSymbolName:symbol accessibilityDescription:nil];
        control.imagePosition = title.length ? NSImageLeading : NSImageOnly;
    }
    [view addSubview:control];
    return control;
}

static NSString *displayInfo(NSScreen *screen) {
    return [NSString stringWithFormat:@"%d × %d pt    ·    %@", int(NSWidth(screen.frame)),
            int(NSHeight(screen.frame)), @(pd::formatName(displayFormat(screen)))];
}

@interface PDLayouts () <NSWindowDelegate, NSMenuDelegate>
@end

@implementation PDLayouts {
    PDSnapper *_snapper;
    pd::Settings _settings;
    NSPopUpButton *_screen, *_saved;
    NSSlider *_slider;
    NSSwitch *_snapping;
    NSTextField *_resolution, *_title, *_hint, *_badge, *_gap, *_count, *_empty, *_status, *_gesture, *_shortcut;
    PDCanvas *_canvas;
    NSButton *_remove, *_saveAs, *_apply, *_permission;
    NSButton *_columns, *_rows, *_erase, *_clear, *_reset;
    PDPreset *_presets[pd::presetCount + 1];
    std::string _display;
    pd::Format _format;
    int _layout;
}

- (instancetype)initWithSnapper:(PDSnapper *)snapper toggleAction:(SEL)toggle {
    if (!(self = [super initWithWindow:panel()])) return nil;
    _snapper = snapper;
    NSString *saved = [NSUserDefaults.standardUserDefaults stringForKey:@"Layouts"];
    if (saved) _settings = pd::Settings::decode(saved.UTF8String).value_or(pd::Settings{});
    NSView *root = self.window.contentView;
    root.autoresizesSubviews = NO;
    [self addSidebar:root];
    _screen = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(247, 24, 214, 33) pullsDown:NO];
    _screen.target = self;
    _screen.action = @selector(selectDisplay:);
    _screen.menu.delegate = self;
    [_screen setAccessibilityLabel:@"Display"];
    [root addSubview:_screen];
    _resolution = label(root, @"", NSMakeRect(478, 31, 315, 22), 14);
    label(root, @"Snapping", NSMakeRect(821, 31, 72, 22), 13, YES);
    _snapping = [[NSSwitch alloc] initWithFrame:NSMakeRect(898, 26, 40, 27)];
    _snapping.target = NSApp.delegate;
    _snapping.action = toggle;
    [_snapping setAccessibilityLabel:@"Snapping"];
    [root addSubview:_snapping];
    for (int y : {71, 583}) {
        NSBox *rule = [[NSBox alloc] initWithFrame:NSMakeRect(222, y, 742, 1)];
        rule.boxType = NSBoxSeparator;
        [root addSubview:rule];
    }
    _title = label(root, @"", NSMakeRect(248, 86, 326, 35), 26, YES);
    NSView *pill = [[PDContent alloc] initWithFrame:NSMakeRect(0, 92, 68, 21)];
    pill.wantsLayer = YES;
    pill.layer.cornerRadius = 10.5;
    [root addSubview:pill];
    _badge = label(pill, @"", NSMakeRect(0, 3, 68, 17), 12, YES);
    _badge.alignment = NSTextAlignmentCenter;
    _hint = label(root, @"", NSMakeRect(248, 122, 466, 21), 14);
    label(root, @"Window gap", NSMakeRect(721, 103, 86, 22));
    _slider = [NSSlider sliderWithValue:0 minValue:0 maxValue:pd::maxGap target:self action:@selector(setGap:)];
    _slider.frame = NSMakeRect(804, 98, 95, 26);
    _slider.trackFillColor = accent();
    [_slider setAccessibilityLabel:@"Window gap in points"];
    [root addSubview:_slider];
    _gap = label(root, @"", NSMakeRect(898, 103, 42, 22), 13, YES);
    _gap.alignment = NSTextAlignmentRight;
    _canvas = [[PDCanvas alloc] initWithFrame:NSMakeRect(248, 155, 690, 370)];
    __weak PDLayouts *weakSelf = self;
    _canvas.changed = ^{ [weakSelf redraw]; };
    [_canvas setAccessibilityElement:YES];
    [_canvas setAccessibilityRole:NSAccessibilityGroupRole];
    [_canvas setAccessibilityHelp:@"Use arrows or numbers to select a zone and Delete to remove it."];
    [root addSubview:_canvas];
    self.window.initialFirstResponder = _canvas;
    _columns = button(root, @"Split columns", NSMakeRect(245, 538, 146, 32), self, @selector(split:), @"rectangle.split.2x1");
    _rows = button(root, @"Split rows", NSMakeRect(395, 538, 124, 32), self, @selector(split:), @"rectangle.split.1x2");
    _erase = button(root, @"Remove zone", NSMakeRect(523, 538, 137, 32), self, @selector(erase:), @"trash");
    _count = label(root, @"", NSMakeRect(667, 545, 84, 22));
    _count.alignment = NSTextAlignmentCenter;
    _clear = button(root, @"Clear all", NSMakeRect(758, 538, 85, 32), self, @selector(clear:));
    _reset = button(root, @"Reset", NSMakeRect(847, 538, 94, 32), self, @selector(reset:), @"arrow.counterclockwise");
    _gesture = label(root, @"Shift-drag to snap. Add Control to span zones.", NSMakeRect(248, 596, 429, 21), 13, YES);
    _shortcut = label(root, @"Control + Option + 1–9 to snap, or 0 to restore.", NSMakeRect(248, 617, 429, 21));
    _status = label(root, @"", NSMakeRect(248, 607, 426, 22));
    _status.textColor = [NSColor colorWithSRGBRed:1 green:0.66 blue:0.5 alpha:1];
    _permission = button(root, @"Open Settings…", NSMakeRect(541, 600, 138, 32), self, @selector(requestAccess:));
    _saveAs = button(root, @"Save as…", NSMakeRect(682, 594, 119, 44), self, @selector(apply:), @"bookmark");
    _saveAs.controlSize = NSControlSizeLarge;
    _apply = button(root, @"Apply layout", NSMakeRect(805, 594, 136, 44), self, @selector(apply:));
    _apply.controlSize = NSControlSizeLarge;
    _apply.keyEquivalent = @"\r";
    _apply.bezelColor = accent();
    self.window.delegate = self;
    [self refreshDisplays];
    return self;
}

- (void)addSidebar:(NSView *)root {
    NSView *rail = [[PDContent alloc] initWithFrame:NSMakeRect(0, 0, 222, editorHeight)];
    rail.wantsLayer = YES;
    rail.layer.backgroundColor = [NSColor colorWithSRGBRed:0.115 green:0.12 blue:0.141 alpha:1].CGColor;
    [root addSubview:rail];
    NSImage *mark = [[NSImage imageNamed:@"mark"] copy];
    [mark setTemplate:NO];
    NSImageView *logo = [NSImageView imageViewWithImage:mark];
    logo.imageScaling = NSImageScaleProportionallyUpOrDown;
    logo.frame = NSMakeRect(22, 48, 29, 25);
    [rail addSubview:logo];
    label(rail, @"Panedrift", NSMakeRect(59, 47, 145, 30), 21, YES);
    label(rail, @"BY ACTIVITY", NSMakeRect(21, 101, 174, 18), 11);
    label(rail, @"CLASSIC LAYOUTS", NSMakeRect(21, 364, 174, 18), 11);
    label(rail, @"SAVED LAYOUTS", NSMakeRect(21, 539, 174, 18), 11);
    NSArray *icons = @[@"square.grid.2x2", @"gamecontroller", @"chevron.left.forwardslash.chevron.right",
                       @"book", @"dot.radiowaves.left.and.right"];
    for (int i = 0; i <= pd::presetCount; ++i) {
        const int n = i - pd::activityCount;
        const BOOL blank = i == pd::presetCount;
        NSRect frame = n < 0 ? NSMakeRect(14, 124 + 45 * i, 194, 42) : NSMakeRect(14 + 66 * (n % 3), 390 + 68 * (n / 3), 62, 61);
        PDPreset *choice = [[PDPreset alloc] initWithFrame:frame];
        choice.title = blank ? @"Blank" : @(_settings.name(i).c_str());
        choice.tag = blank ? -1 : i;
        choice.target = self;
        choice.action = @selector(selectLayout:);
        [choice setButtonType:NSButtonTypePushOnPushOff];
        choice.bordered = NO;
        if (blank || n < 0) {
            NSImage *icon = [NSImage imageWithSystemSymbolName:blank ? @"plus" : icons[i] accessibilityDescription:nil];
            choice.image = [icon imageWithSymbolConfiguration:
                [NSImageSymbolConfiguration configurationWithPointSize:15 weight:NSFontWeightRegular]];
        }
        [choice setAccessibilityLabel:choice.title];
        _presets[i] = choice;
        [rail addSubview:choice];
    }
    _empty = label(rail, @"Use “Save as” to keep a copy.", NSMakeRect(21, 565, 193, 25));
    _saved = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(13, 562, 155, 34) pullsDown:NO];
    _saved.target = self;
    _saved.action = @selector(selectLayout:);
    [_saved setAccessibilityLabel:@"Saved layouts"];
    [rail addSubview:_saved];
    _remove = button(rail, @"", NSMakeRect(172, 562, 37, 34), self, @selector(deleteLayout:), @"trash");
    [_remove setAccessibilityLabel:@"Delete saved layout"];
    _remove.toolTip = @"Delete this custom layout";
}

- (void)showStatus:(NSString *)status needsPermission:(BOOL)needsPermission paused:(BOOL)paused {
    _status.stringValue = status;
    _gesture.hidden = _shortcut.hidden = status.length > 0;
    _permission.hidden = !needsPermission;
    _snapping.enabled = !needsPermission;
    _snapping.state = paused || needsPermission ? NSControlStateValueOff : NSControlStateValueOn;
    [self redraw];
}

- (void)requestAccess:(id)sender {
    NSDictionary *options = @{(__bridge id)kAXTrustedCheckOptionPrompt: @YES};
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)options);
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];
}

- (BOOL)edited {
    const auto& zones = _canvas->editor.zones;
    return _layout < 0 ? !zones.empty() : zones != _settings.layoutZones(_layout, _format);
}

- (BOOL)applied {
    const auto profile = _settings.profile(_display);
    return !self.edited && _layout == profile.layout && _slider.intValue == profile.gap;
}

- (void)fitWindow {
    NSWindow *window = self.window;
    NSScreen *screen = window.screen ?: NSScreen.mainScreen;
    if (!screen) return;
    const auto area = NSInsetRect(screen.visibleFrame, 5, 5);
    CGFloat scale = std::min({1.0, NSWidth(area) / editorWidth, NSHeight(area) / editorHeight});
    NSSize size = NSMakeSize(floor(editorWidth * scale), floor(editorHeight * scale));
    if (NSEqualSizes(window.frame.size, size)) return;
    [window setContentSize:size];
    window.contentView.bounds = NSMakeRect(0, 0, editorWidth, editorHeight);
    NSRect frame = window.frame;
    [window setFrameOrigin:NSMakePoint(std::clamp(NSMinX(frame), NSMinX(area), NSMaxX(area) - NSWidth(frame)),
                                       std::clamp(NSMinY(frame), NSMinY(area), NSMaxY(area) - NSHeight(frame)))];
}

- (void)windowDidChangeScreen:(NSNotification *)note { [self fitWindow]; }

- (void)refreshDisplays {
    [self fitWindow];
    [_screen removeAllItems];
    int index = 1;
    for (NSScreen *display in NSScreen.screens) {
        [_screen addItemWithTitle:[NSString stringWithFormat:@"%d · %@", index++, display.localizedName]];
        _screen.lastItem.image = [NSImage imageWithSystemSymbolName:@"display" accessibilityDescription:nil];
        _screen.lastItem.representedObject = display;
        if (displayID(display) == _display) [_screen selectItem:_screen.lastItem];
    }
    [self selectDisplay:nil];
    [_snapper setSettings:_settings];
}

- (void)menuNeedsUpdate:(NSMenu *)menu {
    if (@available(macOS 14.4, *)) {
        for (NSMenuItem *item in menu.itemArray) {
            NSScreen *screen = item.representedObject;
            const auto profile = _settings.profile(displayID(screen));
            item.subtitle = [NSString stringWithFormat:@"%@    ·    %@", displayInfo(screen), @(_settings.name(profile.layout).c_str())];
        }
    }
}

- (BOOL)discardPreview:(NSString *)message {
    NSAlert *alert = [NSAlert new];
    alert.messageText = message;
    [alert addButtonWithTitle:@"Keep editing"];
    [alert addButtonWithTitle:@"Discard"];
    return [alert runModal] == NSAlertSecondButtonReturn;
}

- (void)selectDisplay:(id)sender {
    NSScreen *display = _screen.selectedItem.representedObject;
    if (!display) {
        _canvas->work = {0,0,1280,720};
        _display.clear();
        _resolution.stringValue = @"No display detected";
        [self redraw];
        return;
    }
    const auto key = displayID(display);
    const BOOL draft = self.edited || _slider.intValue != _settings.profile(_display).gap;
    if (sender && key != _display && draft && ![self discardPreview:@"Discard your changes and switch displays?"]) {
        for (NSMenuItem *item in _screen.itemArray) if (displayID(item.representedObject) == _display) [_screen selectItem:item];
        return;
    }
    _canvas->editor.end(true);
    const auto format = displayFormat(display);
    const BOOL reload = key != _display;
    const BOOL adapt = _format != format && _layout >= 0 && _layout < pd::activityCount && !self.edited;
    _display = key;
    _format = format;
    _resolution.stringValue = displayInfo(display);
    _canvas->work = {0,0,int(NSWidth(display.visibleFrame)),int(NSHeight(display.visibleFrame))};
    for (int i = 0; i < pd::presetCount; ++i) {
        _presets[i]->work = _canvas->work;
        _presets[i]->zones = _settings.layoutZones(i, format);
        _presets[i].needsDisplay = YES;
    }
    if (reload) [self reset:nil];
    else if (adapt) [self loadLayout:_layout];
    else [self redraw];
}

- (void)reset:(id)sender {
    const auto profile = _settings.profile(_display);
    _slider.intValue = profile.gap;
    _saved.hidden = _remove.hidden = _settings.saved.empty();
    _empty.hidden = !_settings.saved.empty();
    [_saved removeAllItems];
    [_saved addItemWithTitle:@"Choose layout"];
    _saved.autoenablesItems = NO;
    _saved.lastItem.enabled = NO;
    for (const auto& layout : _settings.saved) {
        NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@(layout.name.c_str()) action:nil keyEquivalent:@""];
        item.image = thumbnail(layout.zones);
        [_saved.menu addItem:item];
    }
    [self loadLayout:profile.layout];
}

- (void)selectLayout:(NSControl *)sender {
    int index = sender == _saved ? pd::presetCount + int(_saved.indexOfSelectedItem) - 1 : int(sender.tag);
    if ((index == _layout && index >= 0) || (self.edited && ![self discardPreview:@"Discard your unsaved zone changes?"])) {
        [self redraw];
        return;
    }
    [self loadLayout:index];
}

- (void)loadLayout:(int)index {
    _layout = index;
    _canvas->editor = index < 0 ? pd::Editor() : pd::Editor(_settings.layoutZones(index, _format));
    [self.window makeFirstResponder:_canvas];
    [self setGap:nil];
}

- (void)setGap:(id)sender {
    _canvas->gap = _slider.intValue;
    _gap.stringValue = [NSString stringWithFormat:@"%d pt", _slider.intValue];
    [self redraw];
}

- (void)redraw {
    for (PDPreset *choice : _presets) choice.state = choice.tag == _layout ? NSControlStateValueOn : NSControlStateValueOff;
    const BOOL custom = _layout >= pd::presetCount;
    [_saved selectItemAtIndex:custom ? _layout - pd::presetCount + 1 : 0];
    _remove.enabled = custom;
    const auto& editor = _canvas->editor;
    _canvas->activity = _layout >= 0 && _layout < pd::activityCount && !self.edited ? &pd::activities[_layout] : nullptr;
    _canvas.needsDisplay = YES;
    [self.window invalidateCursorRectsForView:_canvas];
    _title.stringValue = _layout < 0 ? @"New layout" : @(_settings.name(_layout).c_str());
    const BOOL applied = self.applied;
    const BOOL active = applied && _snapping.state == NSControlStateValueOn;
    [_badge.superview setFrameOrigin:NSMakePoint(261 + std::min(_title.intrinsicContentSize.width, NSWidth(_title.frame)), 92)];
    _badge.stringValue = active ? @"•  Active" : !applied ? @"Preview" : _snapping.enabled ? @"Paused" : @"Saved";
    _badge.textColor = active ? [NSColor colorWithSRGBRed:0.48 green:0.9 blue:0.71 alpha:1] : NSColor.secondaryLabelColor;
    _badge.superview.layer.backgroundColor = [(active ? NSColor.systemGreenColor : NSColor.whiteColor) colorWithAlphaComponent:0.11].CGColor;
    _hint.stringValue = _canvas->activity ? @(_canvas->activity->hint) : editor.zones.empty() ?
        @"Drag on the display to create your first zone." : @"Drag to draw or move. Pull the lower-right corner to resize.";
    _count.stringValue = [NSString stringWithFormat:@"%zu %@", editor.zones.size(), editor.zones.size() == 1 ? @"zone" : @"zones"];
    [_canvas setAccessibilityLabel:editor.selected < 0 ? @"Empty grid" :
        [NSString stringWithFormat:@"Zone %d of %zu", editor.selected + 1, editor.zones.size()]];
    auto zone = editor.selected >= 0 ? editor.zones[editor.selected] : pd::Rect{};
    _columns.enabled = zone.w > 1 && editor.zones.size() < pd::maxZones;
    _rows.enabled = zone.h > 1 && editor.zones.size() < pd::maxZones;
    _erase.enabled = _clear.enabled = !editor.zones.empty();
    _reset.enabled = !applied;
    _apply.title = applied ? @"Done" : @"Apply layout";
    _apply.enabled = _saveAs.enabled = pd::valid(editor.zones) && !_display.empty();
}

- (void)split:(NSButton *)sender {
    if (!_canvas->editor.split(sender == _columns)) NSBeep();
    [self redraw];
}
- (void)erase:(id)sender { _canvas->editor.erase(); [self redraw]; }
- (void)clear:(id)sender { _canvas->editor = pd::Editor(); [self redraw]; }

- (void)persist {
    [NSUserDefaults.standardUserDefaults setObject:@(_settings.encode().c_str()) forKey:@"Layouts"];
    [_snapper setSettings:_settings];
    [self reset:nil];
}

- (void)deleteLayout:(id)sender {
    NSAlert *alert = [NSAlert new];
    alert.messageText = [NSString stringWithFormat:@"Delete “%@”?", _saved.titleOfSelectedItem];
    alert.informativeText = @"Displays that use this layout will return to Everyday.";
    [alert addButtonWithTitle:@"Delete"];
    [alert addButtonWithTitle:@"Cancel"];
    if ([alert runModal] == NSAlertFirstButtonReturn && _settings.remove(_layout)) [self persist];
}

- (void)apply:(NSButton *)sender {
    const auto& editor = _canvas->editor;
    if (!pd::valid(editor.zones) || editor.dragging() || _display.empty()) return;
    if (sender == _apply && self.applied) { [self.window orderOut:nil]; return; }
    int index = _layout;
    if (sender == _saveAs || (index < pd::presetCount && self.edited)) {
        NSAlert *alert = [NSAlert new];
        alert.messageText = @"Save a custom layout";
        alert.informativeText = @"Name this layout to use it on any display.";
        NSTextField *name = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 264, 25)];
        name.placeholderString = @"Layout name";
        alert.accessoryView = name;
        alert.window.initialFirstResponder = name;
        [alert addButtonWithTitle:@"Save and apply"];
        [alert addButtonWithTitle:@"Cancel"];
        const auto display = _display;
        if ([alert runModal] != NSAlertFirstButtonReturn || _display != display) return;
        NSString *text = [name.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        BOOL taken = NO;
        for (int i = 0; i < _settings.count(); ++i) if ([text caseInsensitiveCompare:@(_settings.name(i).c_str())] == NSOrderedSame) taken = YES;
        if (text.length == 0 || text.length > 48 || taken) {
            NSAlert *error = [NSAlert new];
            error.messageText = @"Use a unique name of 1 to 48 characters.";
            [error runModal];
            return;
        }
        index = _settings.count();
        _settings.saved.push_back({text.UTF8String, editor.zones});
    } else if (index >= pd::presetCount) {
        _settings.saved[index - pd::presetCount].zones = editor.zones;
    }
    _settings.displays[_display] = {index, _slider.intValue};
    [self persist];
}
@end
