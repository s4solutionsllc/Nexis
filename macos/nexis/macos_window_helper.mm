#import <AppKit/AppKit.h>
#include "macos_window_helper.h"

void nexis_macos_set_window_dark(void *nsView, int dark)
{
    if (!nsView)
        return;
    NSView *view = (__bridge NSView *)nsView;
    NSWindow *window = [view window];
    if (!window)
        return;
    [window setAppearance:[NSAppearance appearanceNamed:
        dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]];
}

void nexis_macos_hide_minimize_zoom_buttons(void *nsView)
{
    if (!nsView)
        return;
    NSWindow *window = [(__bridge NSView *)nsView window];
    [[window standardWindowButton:NSWindowMiniaturizeButton] setHidden:YES];
    [[window standardWindowButton:NSWindowZoomButton] setHidden:YES];
}

int nexis_macos_prefers_reduced_motion(void)
{
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion] ? 1 : 0;
}
