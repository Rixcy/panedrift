#import "Panels.h"

@interface PDApp : NSObject <NSApplicationDelegate, NSMenuDelegate>
@end

@implementation PDApp {
    NSStatusItem *_item;
    PDSnapper *_snapper;
    PDLayouts *_layouts;
    BOOL _paused;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSMenu *main = [NSMenu new];
    NSMenu *app = [NSMenu new];
    [app addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    [app addItemWithTitle:@"Quit Panedrift" action:@selector(terminate:) keyEquivalent:@"q"];
    [main addItemWithTitle:@"Panedrift" action:nil keyEquivalent:@""].submenu = app;
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    [main addItemWithTitle:@"Edit" action:nil keyEquivalent:@""].submenu = edit;
    NSApp.mainMenu = main;

    _item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    NSImage *icon = [NSImage imageNamed:@"mark"];
    icon.size = NSMakeSize(18, 16);
    [icon setTemplate:YES];
    _item.button.image = icon;
    _item.button.toolTip = @"Panedrift";
    _item.menu = [NSMenu new];
    _item.menu.delegate = self;

    _snapper = [PDSnapper new];
    _layouts = [[PDLayouts alloc] initWithSnapper:_snapper toggleAction:@selector(toggle:)];
    [self updateSnapping];
    if (!AXIsProcessTrusted()) [self showPanel:nil];
}

- (void)applicationDidChangeScreenParameters:(NSNotification *)notification { [_layouts refreshDisplays]; }
- (void)applicationDidBecomeActive:(NSNotification *)notification { [self updateSnapping]; }
- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)visible {
    [self showPanel:nil];
    return YES;
}

- (void)updateSnapping {
    if (!_layouts) return;
    BOOL trusted = AXIsProcessTrusted();
    [_snapper setEnabled:trusted && !_paused];
    NSString *message = @"";
    if (!trusted) message = @"Allow Panedrift in Accessibility settings.";
    else if (_paused) message = @"Snapping is paused. Turn it on to use your layouts.";
    else if (_snapper.shortcutConflict) message = @"A shortcut is already in use. You can still Shift-drag windows.";
    [_layouts showStatus:message needsPermission:!trusted paused:_paused];
}

- (void)showPanel:(id)sender {
    [self updateSnapping];
    [NSApp activateIgnoringOtherApps:YES];
    [_layouts.window makeKeyAndOrderFront:nil];
}

- (void)toggle:(id)sender {
    _paused = !_paused;
    [self updateSnapping];
}

- (void)menuNeedsUpdate:(NSMenu *)menu {
    [self updateSnapping];
    [menu removeAllItems];
    [menu addItemWithTitle:@"Window layouts…" action:@selector(showPanel:) keyEquivalent:@""].target = self;
    [menu addItemWithTitle:_paused ? @"Resume snapping" : @"Pause snapping" action:@selector(toggle:) keyEquivalent:@""].target = self;
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"Quit Panedrift" action:@selector(terminate:) keyEquivalent:@"q"];
}
@end

int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        app.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        PDApp *delegate = [PDApp new];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
