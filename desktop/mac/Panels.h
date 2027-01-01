#import "Snapper.h"

@interface PDLayouts : NSWindowController
- (instancetype)initWithSnapper:(PDSnapper *)snapper toggleAction:(SEL)toggle;
- (void)refreshDisplays;
- (void)showStatus:(NSString *)status needsPermission:(BOOL)needsPermission paused:(BOOL)paused;
@end
