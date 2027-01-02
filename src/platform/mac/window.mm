#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <GameController/GameController.h>
#import <QuartzCore/CAMetalLayer.h>
#include "platform/mac/window.h"
#include <utility>

@interface GameView : NSView
@end
@interface GameWindow : NSWindow
@end
@interface GameDelegate : NSObject <NSWindowDelegate, NSApplicationDelegate>
@end

namespace {
    GameWindow* window;
    GameView* view;
    GameDelegate* delegate;
    bool captured = false;
    // A mouse tells its own counts, before macOS speeds them up (GCMouse). It may stop telling them in the middle of a match, as one without a
    // cable that sleeps, or never do it, as a trackpad: what macOS says of the movement is kept aside, and counts when nothing else came.
    struct Motion {
        static constexpr double kPatience = .06;  // seconds that the movement of macOS waits for the one of the mouse
        bool raw = false;
        double rawAt = -1, heldSince = -1;
        float x = 0, y = 0;  // kept aside
    } motion;
    void listenToAll();

    void movesRaw(float dx, float dy) {
        motion.raw = true;
        motion.rawAt = CACurrentMediaTime();
        motion.x = motion.y = 0;
        motion.heldSince = -1;
        if (captured) mac::onMove(dx, dy);
    }

    void movesOfSystem(float dx, float dy) {
        if (!motion.raw) return mac::onMove(dx, dy);
        const double now = CACurrentMediaTime();
        if (now - motion.rawAt < Motion::kPatience) return;  // the same movement, told twice
        if (motion.heldSince < 0) motion.heldSince = now;
        motion.x += dx;
        motion.y += dy;
    }

    // Once per frame: nothing came from the mouse itself and the cursor did move.
    void trustSystem() {
        if (motion.heldSince < 0 || CACurrentMediaTime() - motion.heldSince < Motion::kPatience) return;
        motion.raw = false;
        motion.heldSince = -1;
        if (captured) mac::onMove(std::exchange(motion.x, 0.f), std::exchange(motion.y, 0.f));
        listenToAll();  // it may be another one by now
    }

    // From the keys of the Mac, which are places of the keyboard, to the codes of the settings.
    int codeOf(unsigned short k) {
        static const unsigned char all[128]{
            'A', 'S', 'D', 'F', 'H', 'G', 'Z', 'X', 'C', 'V', 0xE2, 'B', 'Q', 'W', 'E', 'R', 'Y', 'T', '1', '2', '3', '4', '6', '5', 0xBB, '9', '7', 0xBD, '8', '0',
            0xDD, 'O', 'U', 0xDB, 'I', 'P', 0x0D, 'L', 'J', 0xDE, 'K', 0xBA, 0xDC, 0xBC, 0xBF, 'N', 'M', 0xBE, 0x09, 0x20, 0xC0, 0x08, 0, 0x1B, 0x5C, 0x5B,
            0xA0, 0x14, 0xA4, 0xA2, 0xA1, 0xA5, 0xA3, 0, 0x80, 0x6E, 0, 0x6A, 0, 0x6B, 0, 0x90, 0, 0, 0, 0x6F, 0x0D, 0, 0x6D, 0x81, 0x82, 0xBB, 0x60, 0x61, 0x62,
            0x63, 0x64, 0x65, 0x66, 0x67, 0x83, 0x68, 0x69, 0, 0, 0, 0x74, 0x75, 0x76, 0x72, 0x77, 0x78, 0, 0x7A, 0, 0x7C, 0x7F, 0x7D, 0, 0x79, 0, 0x7B, 0, 0x7E,
            0x2D, 0x24, 0x21, 0x2E, 0x73, 0x23, 0x71, 0x22, 0x70, 0x25, 0x27, 0x28, 0x26, 0};
        return k < 128 ? all[k] : 0;
    }

    // The letter keys go by what is printed on them, as the settings say them: on an AZERTY keyboard, Z is where W is on the others.
    int keyOf(unsigned short place) {
        const int k = codeOf(place);
        const bool letter = (k >= 'A' && k <= 'Z') || k >= 0xBA;
        if (!letter) return k;
        TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
        const auto data = source ? static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData)) : nullptr;
        UniChar c[4]{};
        UniCharCount n = 0;
        UInt32 dead = 0;
        if (data) UCKeyTranslate(reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(data)), place, kUCKeyActionDisplay, 0, LMGetKbdType(), kUCKeyTranslateNoDeadKeysMask, &dead, 4, &n, c);
        if (source) CFRelease(source);
        if (n == 1 && c[0] >= 'a' && c[0] <= 'z') return c[0] - 'a' + 'A';
        return k;
    }

    void listen(GCMouse* m) {
        m.handlerQueue = dispatch_get_main_queue();
        m.mouseInput.mouseMovedHandler = ^(GCMouseInput*, float dx, float dy) {
            movesRaw(dx, -dy);
        };
    }

    void listenToAll() {
        for (GCMouse* m in GCMouse.mice) listen(m);
    }

    void handle(NSEvent* e) {
        switch (e.type) {
            case NSEventTypeKeyDown:
                if (e.modifierFlags & NSEventModifierFlagCommand) {
                    if ([e.charactersIgnoringModifiers isEqualToString:@"q"]) return mac::onClose();
                    if ([e.charactersIgnoringModifiers isEqualToString:@"m"]) return [window miniaturize:nil];
                }
                mac::onKey(keyOf(e.keyCode), true, e.isARepeat);
                if (!(e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) && e.characters.length) {
                    const unichar c = [e.characters characterAtIndex:0];
                    if (c >= 32 && c != 127 && (c < 0xF700 || c > 0xF8FF)) mac::onText(e.characters.UTF8String);
                }
                return;
            case NSEventTypeKeyUp: return mac::onKey(keyOf(e.keyCode), false, false);
            case NSEventTypeFlagsChanged: {
                const int k = codeOf(e.keyCode);
                static constexpr struct { int key; NSUInteger bit; } kBits[]{{0xA0, NX_DEVICELSHIFTKEYMASK}, {0xA1, NX_DEVICERSHIFTKEYMASK}, {0xA2, NX_DEVICELCTLKEYMASK}, {0xA3, NX_DEVICERCTLKEYMASK},
                    {0xA4, NX_DEVICELALTKEYMASK}, {0xA5, NX_DEVICERALTKEYMASK}, {0x5B, NX_DEVICELCMDKEYMASK}, {0x5C, NX_DEVICERCMDKEYMASK}, {0x14, NSEventModifierFlagCapsLock}};
                for (const auto& b : kBits)
                    if (b.key == k) mac::onKey(k, (e.modifierFlags & b.bit) != 0, false);
                return;
            }
            case NSEventTypeMouseMoved: case NSEventTypeLeftMouseDragged: case NSEventTypeRightMouseDragged: case NSEventTypeOtherMouseDragged: {
                if (captured) {
                    movesOfSystem(float(e.deltaX), float(e.deltaY));
                    return;
                }
                int x, y;
                mac::cursor(x, y);
                return mac::onCursor(float(x), float(y));
            }
            case NSEventTypeLeftMouseDown: case NSEventTypeLeftMouseUp:
                if (!captured) {
                    int x, y;
                    mac::cursor(x, y);
                    mac::onCursor(float(x), float(y));
                }
                return mac::onButton(1, e.type == NSEventTypeLeftMouseDown);
            case NSEventTypeRightMouseDown: case NSEventTypeRightMouseUp:
                if (!captured) {
                    int x, y;
                    mac::cursor(x, y);
                    mac::onCursor(float(x), float(y));
                }
                return mac::onButton(2, e.type == NSEventTypeRightMouseDown);
            case NSEventTypeOtherMouseDown: case NSEventTypeOtherMouseUp: {
                static constexpr int kOthers[]{4, 5, 6};
                if (!captured) {
                    int x, y;
                    mac::cursor(x, y);
                    mac::onCursor(float(x), float(y));
                }
                if (e.buttonNumber >= 2 && e.buttonNumber <= 4) mac::onButton(kOthers[e.buttonNumber - 2], e.type == NSEventTypeOtherMouseDown);
                return;
            }
            case NSEventTypeScrollWheel: {
                const float y = float(e.hasPreciseScrollingDeltas ? e.scrollingDeltaY / 40 : e.scrollingDeltaY);
                if (y != 0) mac::onWheel(y);
                return;
            }
            default: return;
        }
    }
}

@implementation GameView
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isOpaque { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (CALayer*)makeBackingLayer { return [CAMetalLayer layer]; }
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }
@end

@implementation GameWindow
- (BOOL)canBecomeKeyWindow { return YES; }
- (BOOL)canBecomeMainWindow { return YES; }
@end

@implementation GameDelegate
- (void)windowDidBecomeKey:(NSNotification*)n { mac::onFocus(true); }
- (void)windowDidResignKey:(NSNotification*)n { mac::onFocus(false); }
- (BOOL)windowShouldClose:(NSWindow*)w { mac::onClose(); return NO; }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)a { mac::onClose(); return NSTerminateCancel; }
- (void)resized {
    int w, h;
    mac::size(w, h);
    if (w > 0 && h > 0) mac::onSize(w, h);
}
- (void)windowDidResize:(NSNotification*)n { [self resized]; }
- (void)windowDidChangeBackingProperties:(NSNotification*)n { [self resized]; }
@end

void mac::startApplication() {
    if (NSApp.mainMenu) return;
    // after a crash macOS would ask whether to open the windows again, and wait for the answer before anything shows
    [NSUserDefaults.standardUserDefaults registerDefaults:@{@"ApplePersistenceIgnoreState": @YES, @"NSQuitAlwaysKeepsWindows": @NO}];
    [NSApplication sharedApplication];
    NSMenu* bar = [NSMenu new];
    NSMenu* own = [NSMenu new];
    [own addItemWithTitle:@"Hide Val-Macos" action:@selector(hide:) keyEquivalent:@"h"];
    [own addItemWithTitle:@"Quit Val-Macos" action:@selector(terminate:) keyEquivalent:@"q"];
    // without it, nothing can be pasted in the field of the key
    NSMenu* edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    [bar addItemWithTitle:@"" action:nil keyEquivalent:@""].submenu = own;
    [bar addItemWithTitle:@"Edit" action:nil keyEquivalent:@""].submenu = edit;
    NSApp.mainMenu = bar;
    [NSApp finishLaunching];
}

void* mac::openWindow(bool full) {
    mac::startApplication();
    delegate = [GameDelegate new];
    NSApp.delegate = delegate;
    NSScreen* screen = NSScreen.mainScreen;
    const NSRect place = full ? screen.frame : NSMakeRect(80, 120, 1280, 720);
    window = [[GameWindow alloc] initWithContentRect:place styleMask:full ? NSWindowStyleMaskBorderless : NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO];
    window.title = @"Val-Macos";
    window.releasedWhenClosed = NO;
    window.acceptsMouseMovedEvents = YES;
    window.backgroundColor = NSColor.blackColor;
    window.delegate = delegate;
    window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    view = [[GameView alloc] initWithFrame:NSMakeRect(0, 0, place.size.width, place.size.height)];
    view.wantsLayer = YES;
    view.layer.contentsScale = window.backingScaleFactor;
    window.contentView = view;
    [window makeFirstResponder:view];
    listenToAll();
    [NSNotificationCenter.defaultCenter addObserverForName:GCMouseDidConnectNotification object:nil queue:nil usingBlock:^(NSNotification* n) { listen(n.object); }];
    return (__bridge void*)view;
}

void mac::showWindow(bool inFront) {
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    if (!inFront) return [window orderBack:nil];
    if (!(window.styleMask & NSWindowStyleMaskTitled)) NSApp.presentationOptions = NSApplicationPresentationHideDock | NSApplicationPresentationHideMenuBar;
    [NSApp activate];
    [window makeKeyAndOrderFront:nil];
}

void mac::pump() {
    @autoreleasepool {
        while (NSEvent* e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES]) {
            const bool key = e.type == NSEventTypeKeyDown || e.type == NSEventTypeKeyUp;
            if (e.window == window || e.type == NSEventTypeFlagsChanged || (captured && !e.window)) handle(e);
            // a key that nobody of the system takes makes it beep
            if (!key) [NSApp sendEvent:e];
        }
    }
    trustSystem();
}

void mac::waitForScreen(bool yes) {
    static bool now = false;
    if (yes == now) return;
    now = yes;
    if ([view.layer isKindOfClass:CAMetalLayer.class]) static_cast<CAMetalLayer*>(view.layer).displaySyncEnabled = yes;
}

void mac::capture(bool yes) {
    if (yes == captured) return;
    if (yes && window && view) {
        const NSRect box = [window convertRectToScreen:[view convertRect:view.bounds toView:nil]];
        if (!NSPointInRect(NSEvent.mouseLocation, box)) {
            const CGFloat screenH = NSScreen.screens.firstObject ? NSScreen.screens.firstObject.frame.size.height : box.size.height;
            CGWarpMouseCursorPosition(CGPointMake(NSMidX(box), screenH - NSMidY(box)));
        }
    }
    captured = yes;
    CGAssociateMouseAndMouseCursorPosition(!yes);
    yes ? [NSCursor hide] : [NSCursor unhide];
}

bool mac::isInFront() { return window.keyWindow; }

void mac::size(int& wide, int& tall) {
    const NSSize s = [view convertSizeToBacking:view.bounds.size];
    wide = int(s.width);
    tall = int(s.height);
}

void mac::cursor(int& x, int& y) {
    const NSPoint p = [view convertPoint:[window convertPointFromScreen:NSEvent.mouseLocation] fromView:nil];
    const CGFloat k = window.backingScaleFactor;
    x = int(p.x * k);
    y = int((view.bounds.size.height - p.y) * k);
}

float mac::scale() { return window ? float(window.backingScaleFactor) : 1; }

void mac::say(const char* text, const char* title) {
    NSAlert* a = [NSAlert new];
    a.messageText = @(title);
    a.informativeText = @(text);
    [a runModal];
}

void mac::open(const char* path) { [NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:@(path)]]; }

bool mac::trash(const char* path) { return [NSFileManager.defaultManager trashItemAtURL:[NSURL fileURLWithPath:@(path)] resultingItemURL:nil error:nil]; }

unsigned mac::letterOf(int key) {
    for (unsigned short k = 0; k < 128; k++) {
        if (codeOf(k) != key) continue;
        TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
        const auto data = source ? static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData)) : nullptr;
        UniChar c[4]{};
        UniCharCount n = 0;
        UInt32 dead = 0;
        if (data) UCKeyTranslate(reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(data)), k, kUCKeyActionDisplay, 0, LMGetKbdType(), kUCKeyTranslateNoDeadKeysMask, &dead, 4, &n, c);
        if (source) CFRelease(source);
        return n == 1 ? c[0] : 0;
    }
    return 0;
}

// DXMT asks whoever shows the window for the layer it draws on, by these names.
extern "C" {
    struct Shown { void *hwnd, *window, *view, *client; };
    static Shown* shownOf(void* view_) {
        static Shown s;
        s = {view_, (__bridge void*)window, view_, view_};
        return &s;
    }
    static void letGo(Shown*) {}
    static void* layerView(void* v, void* device) {
        GameView* of = (__bridge GameView*)v;
        CAMetalLayer* layer = static_cast<CAMetalLayer*>(of.layer);
        layer.device = (__bridge id<MTLDevice>)device;
        layer.opaque = YES;
        layer.displaySyncEnabled = NO;  // the limiter of the game says how fast it goes
        layer.allowsNextDrawableTimeout = YES;
        return v;
    }
    static void* layerOf(void* v) { return (__bridge void*)((__bridge GameView*)v).layer; }
    static void releaseView(void*) {}
    __attribute__((visibility("default"), used)) struct {
        void* init; Shown* (*get)(void*); void (*release)(Shown*); void *cocoa, *create, *drop;
        void* (*makeView)(void*, void*); void* (*layer)(void*); void (*releaseView)(void*); void* main;
    } macdrv_functions{nullptr, shownOf, letGo, nullptr, nullptr, nullptr, layerView, layerOf, releaseView, nullptr};
}
