#import <AppKit/AppKit.h>

int shownTitleBarButtons(void *nsView)
{
    NSWindow *window = [(__bridge NSView *)nsView window];
    const NSWindowButton buttons[] = {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton};
    int shown = 0;
    for (int i = 0; i < 3; ++i) {
        NSButton *button = [window standardWindowButton:buttons[i]];
        if (button && !button.hidden)
            shown |= 1 << i;
    }
    return shown;
}
