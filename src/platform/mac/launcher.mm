#import <Cocoa/Cocoa.h>
#import <CommonCrypto/CommonDigest.h>
#import <CoreText/CoreText.h>
#include "platform/mac/launcher.h"
#include "platform/mac/self.h"
#include "platform/mac/window.h"
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;

namespace {
    NSColor* rgb(int c, double a = 1) { return [NSColor colorWithSRGBRed:(c >> 16) / 255. green:(c >> 8 & 255) / 255. blue:(c & 255) / 255. alpha:a]; }
    constexpr int kDark = 0x0f1923, kRed = 0xff4655, kCream = 0xece8e1, kGreen = 0x3dd6a7;
    NSFont* heavy(double size) { return [NSFont systemFontOfSize:size weight:NSFontWeightHeavy width:NSFontWidthCondensed]; }

    NSString* const kShape = @"^0x[0-9a-fA-F]{64}$";
    NSString* ofFile(const fs::path& p) { return [NSString stringWithContentsOfFile:@(p.c_str()) encoding:NSUTF8StringEncoding error:nil] ?: @""; }

    // As it is written in the settings: 0x and 64 digits. What is copied from a page may come without 0x, or with more around it.
    NSString* clean(NSString* text) {
        text = [text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if ([text hasPrefix:@"VAL_AES_KEY="]) text = [text substringFromIndex:12];
        text = [text stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@" \"'`"]];
        if ([text hasPrefix:@"0X"]) text = [@"0x" stringByAppendingString:[text substringFromIndex:2]];
        if (text.length == 64 && ![text hasPrefix:@"0x"]) text = [@"0x" stringByAppendingString:text];
        return text;
    }
    bool isKey(NSString* text) { return [text rangeOfString:kShape options:NSRegularExpressionSearch].location != NSNotFound; }

    NSString* savedKey() {
        for (NSString* line in [ofFile(mac::home() / ".env") componentsSeparatedByString:@"\n"])
            if ([line hasPrefix:@"VAL_AES_KEY="]) return clean(line);
        return @"";
    }

    // Only the line of the key changes, and only this user can read the file.
    bool save(NSString* key) {
        const fs::path file = mac::home() / ".env";
        NSMutableArray<NSString*>* lines = [NSMutableArray array];
        for (NSString* line in [ofFile(file) componentsSeparatedByString:@"\n"])
            if (line.length && ![line hasPrefix:@"VAL_AES_KEY="]) [lines addObject:line];
        [lines insertObject:[@"VAL_AES_KEY=" stringByAppendingString:key] atIndex:0];
        if (![[lines componentsJoinedByString:@"\n"] containsString:@"\nVAL_MAPPINGS="]) [lines addObject:@"VAL_MAPPINGS=local/valorant.usmap"];
        NSData* all = [[[lines componentsJoinedByString:@"\n"] stringByAppendingString:@"\n"] dataUsingEncoding:NSUTF8StringEncoding];
        const fs::path fresh = mac::home() / ".env.part";
        std::error_code e;
        fs::remove(fresh, e);
        if (![NSFileManager.defaultManager createFileAtPath:@(fresh.c_str()) contents:all attributes:@{NSFilePosixPermissions: @0600}]) return false;
        fs::rename(fresh, file, e);
        return !e;
    }

    // Half of the files would be read as half of a map, and stay so.
    bool isComplete() {
        std::error_code e;
        bool whole = false, half = false;
        for (const auto& f : fs::directory_iterator(mac::home() / "valorant/.manifest", e)) {
            whole |= f.path().extension() == ".complete";
            half |= f.path().extension() == ".progress";
        }
        return whole && !half && fs::exists(mac::home() / "local/valorant.usmap", e);
    }

    NSTextField* label(NSString* text, NSRect place, NSFont* font, NSColor* color) {
        NSTextField* t = [NSTextField wrappingLabelWithString:text];
        t.frame = place;
        t.font = font;
        t.textColor = color;
        t.selectable = NO;
        return t;
    }
}

// A button with a corner cut, as the ones of the game.
@interface CutButton : NSControl
@property (nonatomic) NSString* title;
@property (nonatomic) BOOL plain;
@end
@implementation CutButton { BOOL over_, down_; }
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    for (NSTrackingArea* a in self.trackingAreas.copy) [self removeTrackingArea:a];
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:self.bounds options:NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow owner:self userInfo:nil]];
}
- (void)setTitle:(NSString*)t { _title = t; self.needsDisplay = YES; self.accessibilityLabel = t; }
- (void)setPlain:(BOOL)p { _plain = p; self.needsDisplay = YES; }
- (BOOL)isAccessibilityElement { return YES; }
- (NSAccessibilityRole)accessibilityRole { return NSAccessibilityButtonRole; }
- (BOOL)accessibilityPerformPress { [self sendAction:self.action to:self.target]; return YES; }
- (void)mouseEntered:(NSEvent*)e { over_ = YES; self.needsDisplay = YES; }
- (void)mouseExited:(NSEvent*)e { over_ = NO; self.needsDisplay = YES; }
- (void)mouseDown:(NSEvent*)e { down_ = YES; self.needsDisplay = YES; }
- (void)mouseUp:(NSEvent*)e {
    down_ = NO;
    self.needsDisplay = YES;
    if (self.enabled && NSPointInRect([self convertPoint:e.locationInWindow fromView:nil], self.bounds)) [self sendAction:self.action to:self.target];
}
- (void)drawRect:(NSRect)r {
    const NSRect b = self.bounds;
    const double cut = 14, w = b.size.width, h = b.size.height;
    NSBezierPath* p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(0, h)];
    [p lineToPoint:NSMakePoint(w, h)];
    [p lineToPoint:NSMakePoint(w, cut)];
    [p lineToPoint:NSMakePoint(w - cut, 0)];
    [p lineToPoint:NSMakePoint(0, 0)];
    [p closePath];
    const double lit = !self.enabled ? .35 : 1;
    if (_plain) {
        [rgb(kCream, over_ ? .18 : .08) setFill];
        [p fill];
    } else {
        [(down_ ? rgb(0xd93746) : over_ ? rgb(0xff5f6c) : rgb(kRed, lit)) setFill];
        [p fill];
    }
    NSDictionary* how = @{NSFontAttributeName: heavy(_plain ? 15 : 22), NSForegroundColorAttributeName: rgb(kCream, lit), NSKernAttributeName: @1.2};
    const NSSize s = [_title sizeWithAttributes:how];
    [_title drawAtPoint:NSMakePoint((w - s.width) / 2, (h - s.height) / 2) withAttributes:how];
}
@end

@interface Backdrop : NSView
@property (nonatomic) double part;  // of the bar; below 0 there is none
@end
@implementation Backdrop
- (void)setPart:(double)p { _part = p; self.needsDisplay = YES; }
- (BOOL)mouseDownCanMoveWindow { return YES; }
- (void)drawRect:(NSRect)r {
    const double w = self.bounds.size.width, h = self.bounds.size.height;
    [[[NSGradient alloc] initWithStartingColor:rgb(0x14212d) endingColor:rgb(0x0b131b)] drawInRect:self.bounds angle:-70];
    // the red blade of the right side, with the letters of the icon on it
    const auto blade = [&](double at, double wide, NSColor* c) {
        NSBezierPath* p = [NSBezierPath bezierPath];
        [p moveToPoint:NSMakePoint(at + 150, h)];
        [p lineToPoint:NSMakePoint(at + 150 + wide, h)];
        [p lineToPoint:NSMakePoint(at + wide, 0)];
        [p lineToPoint:NSMakePoint(at, 0)];
        [p closePath];
        [c setFill];
        [p fill];
    };
    blade(w - 330, 420, rgb(kRed));
    blade(w - 356, 12, rgb(kRed, .55));
    blade(w - 380, 6, rgb(kCream, .25));
    NSBezierPath* p = [NSBezierPath bezierPath];
    const auto line = [&](std::initializer_list<NSPoint> all) {
        bool first = true;
        for (const NSPoint q : all) {
            const NSPoint at = NSMakePoint(w - 268 + q.x * .52, 408 - q.y * .52);
            first ? [p moveToPoint:at] : [p lineToPoint:at];
            first = false;
        }
        [p closePath];
    };
    line({{76, 150}, {132, 150}, {176, 284}, {220, 150}, {276, 150}, {204, 362}, {148, 362}});
    line({{232, 362}, {304, 150}, {352, 150}, {364, 262}, {412, 150}, {460, 150}, {436, 362}, {384, 362}, {396, 256}, {350, 362}, {322, 362}, {310, 256}, {284, 362}});
    [rgb(kDark) setFill];
    [p fill];
    if (_part < 0) return;
    const double x = 48, y = 212, wide = w - 470;
    [rgb(kCream, .14) setFill];
    NSRectFill(NSMakeRect(x, y, wide, 6));
    [rgb(_part >= 1 ? kGreen : kRed) setFill];
    NSRectFill(NSMakeRect(x, y, wide * std::min(1., _part), 6));
}
@end

@interface Launcher : NSObject <NSWindowDelegate, NSTextFieldDelegate>
@property BOOL plays;
@end

@implementation Launcher {
    NSWindow* window_;
    Backdrop* back_;
    NSTextField *title_, *says_, *more_, *field_, *numbers_;
    CutButton *go_, *other_;
    NSTask* task_;
    NSMutableString* rest_;
    id awake_;
    enum { AsksKey, Works, Stopped, Done } state_;
    double size_, got_, from_, since_, heard_;
    NSString* version_;
    BOOL refused_;
}

- (void)make {
    mac::startApplication();
    const NSRect place = NSMakeRect(0, 0, 940, 540);
    window_ = [[NSWindow alloc] initWithContentRect:place styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskFullSizeContentView
        backing:NSBackingStoreBuffered defer:NO];
    window_.title = @"Val-Macos";
    window_.titleVisibility = NSWindowTitleHidden;
    window_.titlebarAppearsTransparent = YES;
    window_.movableByWindowBackground = YES;
    window_.releasedWhenClosed = NO;
    window_.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    window_.delegate = self;
    back_ = [[Backdrop alloc] initWithFrame:place];
    back_.part = -1;
    window_.contentView = back_;
    [back_ addSubview:label(@"VAL-MACOS", NSMakeRect(48, 456, 400, 24), heavy(16), rgb(kRed))];
    title_ = label(@"", NSMakeRect(46, 378, 560, 62), heavy(50), rgb(kCream));
    says_ = label(@"", NSMakeRect(48, 306, 500, 62), [NSFont systemFontOfSize:14], rgb(kCream, .85));
    field_ = [[NSTextField alloc] initWithFrame:NSMakeRect(48, 240, 500, 26)];
    field_.font = [NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightRegular];
    field_.placeholderString = @"0x…";
    field_.textColor = rgb(kCream);
    field_.backgroundColor = rgb(0x0a1219);
    field_.bezelStyle = NSTextFieldSquareBezel;
    field_.focusRingType = NSFocusRingTypeNone;
    field_.cell.scrollable = YES;
    field_.cell.wraps = NO;
    field_.cell.usesSingleLineMode = YES;
    field_.delegate = self;
    field_.target = self;
    field_.action = @selector(enter);
    field_.accessibilityLabel = @"AES key";
    numbers_ = label(@"", NSMakeRect(48, 176, 500, 22), [NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium], rgb(kCream));
    more_ = label(@"", NSMakeRect(48, 22, 500, 38), [NSFont systemFontOfSize:12], rgb(kCream, .55));
    go_ = [[CutButton alloc] initWithFrame:NSMakeRect(48, 84, 220, 54)];
    go_.target = self;
    go_.action = @selector(press);
    other_ = [[CutButton alloc] initWithFrame:NSMakeRect(284, 84, 180, 54)];
    other_.plain = YES;
    other_.target = self;
    other_.action = @selector(pressOther);
    for (NSView* v in @[title_, says_, field_, numbers_, more_, go_, other_]) [back_ addSubview:v];
}

- (void)open {
    [self make];
    if (!savedKey().length) [self askKey:nil];
    else if (isComplete()) [self finish];
    else [self work];
    [window_ center];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activate];
    [window_ makeKeyAndOrderFront:nil];
}

- (void)askKey:(NSString*)wrong {
    state_ = AsksKey;
    back_.part = -1;
    title_.stringValue = @"YOUR AES KEY";
    says_.stringValue = wrong ?: @"Paste the AES key of the current version of VALORANT. It opens the files the game reads its maps, agents and skins from. Val-Macos does not come with it, and it stays on this Mac.";
    says_.textColor = wrong ? rgb(0xff7a85) : rgb(kCream, .85);
    field_.hidden = NO;
    if (!field_.stringValue.length) field_.stringValue = savedKey();
    numbers_.stringValue = @"";
    go_.title = @"START";
    other_.hidden = !isComplete();
    other_.title = @"BACK";
    more_.stringValue = @"Then the files of VALORANT are downloaded from the servers of Riot: 32 GB, once. Keep 50 GB free.";
    [window_ makeFirstResponder:field_];
    [self controlTextDidChange:[NSNotification notificationWithName:@"" object:nil]];
}

- (void)controlTextDidChange:(NSNotification*)n {
    NSString* k = clean(field_.stringValue);
    go_.enabled = isKey(k);
    go_.needsDisplay = YES;
    numbers_.textColor = go_.enabled ? rgb(kGreen) : rgb(kCream, .55);
    numbers_.stringValue = !k.length ? @"0x and 64 hexadecimal digits" : go_.enabled ? @"The key looks right"
        : [NSString stringWithFormat:@"0x and 64 hexadecimal digits: there are %ld", long(k.length) - ([k hasPrefix:@"0x"] ? 2 : 0)];
}

- (void)enter { if (go_.enabled && state_ == AsksKey) [self press]; }

- (void)press {
    switch (state_) {
        case AsksKey:
            if (!save(clean(field_.stringValue))) return [self askKey:@"The key could not be saved. Is there space left on the disk?"];
            return [self work];
        case Works:
            [task_ terminate];
            return [self stopped:@"It goes on from here, even if you close Val-Macos." title:@"PAUSED" wrong:NO];
        case Stopped: return [self work];
        case Done:
            self.plays = YES;
            [NSApp stopModal];
    }
}

- (void)pressOther {
    if (state_ == AsksKey) return [self finish];
    if (state_ == Done) return [self work];
    field_.stringValue = savedKey();
    [self askKey:nil];
}

- (void)calm:(NSString*)title {
    field_.hidden = YES;
    title_.stringValue = title;
    says_.textColor = rgb(kCream, .85);
    numbers_.textColor = rgb(kCream);
    go_.enabled = YES;
}

- (void)work {
    state_ = Works;
    [self calm:@"DOWNLOADING"];
    says_.stringValue = @"Trying the key…";
    numbers_.stringValue = @"";
    more_.stringValue = @"You can close Val-Macos: it goes on from where it was the next time.";
    back_.part = 0;
    go_.title = @"PAUSE";
    other_.hidden = YES;
    size_ = got_ = 0;
    since_ = 0;
    refused_ = NO;
    rest_ = [NSMutableString string];
    awake_ = [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiated reason:@"The files of VALORANT are being downloaded"];
    NSTask* task = task_ = [NSTask new];
    task.executableURL = [NSURL fileURLWithPath:@((mac::resources() / "extractor/extractor").c_str())];
    task.arguments = @[@"download", @(mac::home().c_str())];
    NSMutableDictionary* all = NSProcessInfo.processInfo.environment.mutableCopy;
    for (const std::string& v : mac::readerSettings()) all[@(v.substr(0, v.find('=')).c_str())] = @(v.substr(v.find('=') + 1).c_str());
    task.environment = all;
    NSPipe* pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = NSFileHandle.fileHandleWithNullDevice;
    __weak Launcher* me = self;
    pipe.fileHandleForReading.readabilityHandler = ^(NSFileHandle* f) {
        NSData* d = f.availableData;
        if (!d.length) f.readabilityHandler = nil;
        NSString* s = [[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding] ?: @"";
        const BOOL ends = !d.length;
        dispatch_async(dispatch_get_main_queue(), ^{ [me hear:s of:task ends:ends]; });
    };
    NSError* e = nil;
    if (![task launchAndReturnError:&e]) [self stopped:[@"The reader did not start: " stringByAppendingString:e.localizedDescription ?: @""] title:@"IT STOPPED" wrong:YES];
}

- (void)hear:(NSString*)text of:(NSTask*)task ends:(BOOL)ends {
    if (task != task_ || state_ != Works) return;
    [rest_ appendString:text];
    for (NSRange r; (r = [rest_ rangeOfString:@"\n"]).location != NSNotFound;) {
        NSArray<NSString*>* l = [[rest_ substringToIndex:r.location] componentsSeparatedByString:@"\t"];
        [rest_ deleteCharactersInRange:NSMakeRange(0, r.location + 1)];
        NSString *what = l[0], *more = l.count > 1 ? l[1] : @"";
        if ([what isEqual:@"VERSION"]) version_ = [more stringByReplacingOccurrencesOfString:@"release-" withString:@""];
        else if ([what isEqual:@"SIZE"]) {
            size_ = more.doubleValue;
            says_.stringValue = [NSString stringWithFormat:@"The key is right. Downloading the files of VALORANT %@, from the servers of Riot.", version_ ?: @""];
        } else if ([what isEqual:@"GOT"]) [self got:more.doubleValue];
        else if ([what isEqual:@"KEY"]) {
            [self rests];
            field_.stringValue = savedKey();
            return [self askKey:more];
        } else if ([what isEqual:@"SPACE"]) return [self stopped:[more stringByAppendingString:@" Free some space on the disk and try again."] title:@"NOT ENOUGH SPACE" wrong:YES];
        else if ([what isEqual:@"FAILED"]) return [self stopped:more title:@"IT STOPPED" wrong:YES];
        else if ([what isEqual:@"READY"]) {
            [self rests];
            return [self finish];
        }
    }
    if (ends) [self stopped:@"The download ended by surprise. Try again: it goes on from here." title:@"IT STOPPED" wrong:YES];
}

- (void)got:(double)bytes {
    const double now = NSProcessInfo.processInfo.systemUptime;
    if (!since_) since_ = now, from_ = bytes;
    got_ = bytes;
    back_.part = size_ > 0 ? got_ / size_ : 0;
    const double speed = now - since_ > 2 ? (got_ - from_) / (now - since_) : 0;
    NSString* time = @"";
    if (speed > 1000) {
        const int left = int((size_ - got_) / speed);
        time = left > 90 ? [NSString stringWithFormat:@"   ·   %.0f MB/s   ·   %d min left", speed / 1e6, (left + 59) / 60] : [NSString stringWithFormat:@"   ·   %.0f MB/s   ·   almost there", speed / 1e6];
    }
    numbers_.stringValue = [NSString stringWithFormat:@"%.1f of %.1f GB%@", got_ / 1e9, size_ / 1e9, time];
    // the speed is the one of the last minute, not of the whole download
    if (now - heard_ > 60) heard_ = now, since_ = now - 2.1, from_ = got_ - speed * 2.1;
}

- (void)rests {
    if (awake_) [NSProcessInfo.processInfo endActivity:awake_];
    awake_ = nil;
    task_ = nil;
}

- (void)stopped:(NSString*)why title:(NSString*)title wrong:(BOOL)wrong {
    [self rests];
    state_ = Stopped;
    [self calm:title];
    says_.stringValue = why;
    if (wrong) says_.textColor = rgb(0xff7a85);
    go_.title = wrong ? @"TRY AGAIN" : @"CONTINUE";
    other_.hidden = NO;
    other_.title = @"CHANGE THE KEY";
}

- (void)finish {
    state_ = Done;
    [self calm:@"READY TO PLAY"];
    back_.part = 1;
    std::string version;
    std::ifstream(mac::home() / "local/version.txt") >> version;
    NSString* of = [@(version.c_str()) stringByReplacingOccurrencesOfString:@"release-" withString:@""];
    says_.stringValue = [NSString stringWithFormat:@"The files of VALORANT %@ are on this Mac.", of];
    numbers_.stringValue = @"";
    more_.stringValue = @"To see this window again, hold Option (⌥) while Val-Macos opens: after a new version of VALORANT, that is where it is downloaded.";
    go_.title = @"PLAY";
    other_.hidden = NO;
    other_.title = @"CHECK FOR NEW FILES";
}

- (BOOL)windowShouldClose:(NSWindow*)w {
    [task_ terminate];
    [self rests];
    [NSApp stopModal];
    return YES;
}

// Pictures of the window in the folder of VAL_LAUNCHER, without showing it: for the tests.
- (void)draw:(NSString*)folder {
    const auto picture = [&](NSString* name) {
        NSBitmapImageRep* b = [back_ bitmapImageRepForCachingDisplayInRect:back_.bounds];
        [back_ cacheDisplayInRect:back_.bounds toBitmapImageRep:b];
        [[b representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[folder stringByAppendingPathComponent:name] atomically:YES];
    };
    [self askKey:nil];
    picture(@"key.png");
    field_.stringValue = [@"0x" stringByPaddingToLength:66 withString:@"0" startingAtIndex:0];
    [self askKey:@"This key does not open VALORANT 13.11. Each version may have a new one."];
    picture(@"wrong.png");
    [self work];
    for (const NSTimeInterval end = NSDate.timeIntervalSinceReferenceDate + 14; state_ == Works && NSDate.timeIntervalSinceReferenceDate < end;)
        [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.1]];
    picture(@"work.png");
    if (state_ == Works) [self press];
    picture(@"stopped.png");
    [self finish];
    picture(@"ready.png");
}

- (BOOL)run {
    [self open];
    NSMenuItem* quit = NSApp.mainMenu.itemArray[0].submenu.itemArray.lastObject;
    quit.target = window_;
    quit.action = @selector(performClose:);
    [NSApp runModalForWindow:window_];
    quit.target = nil;
    quit.action = @selector(terminate:);
    [window_ orderOut:nil];
    window_.delegate = nil;
    return self.plays;
}
@end

bool mac::settle() {
    NSString* here = NSBundle.mainBundle.bundlePath;
    if (![here hasSuffix:@".app"] || !([here containsString:@"/AppTranslocation/"] || [here containsString:@"/Downloads/"] || [here hasPrefix:@"/Volumes/"])) return true;
    startApplication();
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activate];
    NSAlert* a = [NSAlert new];
    a.messageText = @"Move Val-Macos to Applications?";
    a.informativeText = @"It can only bring its new versions by itself from there.";
    [a addButtonWithTitle:@"Move and open"];
    [a addButtonWithTitle:@"Not now"];
    if ([a runModal] != NSAlertFirstButtonReturn) return true;
    NSString* there = @"/Applications/Val-Macos.app";
    NSFileManager* files = NSFileManager.defaultManager;
    NSError* e = nil;
    if ([files fileExistsAtPath:there] && ![files trashItemAtURL:[NSURL fileURLWithPath:there] resultingItemURL:nil error:&e]) return say(e.localizedDescription.UTF8String, "It could not be moved"), true;
    if (![files copyItemAtPath:here toPath:there error:&e]) return say(e.localizedDescription.UTF8String, "It could not be moved"), true;
    int code = 0;
    for (const int p = start("/usr/bin/xattr", {"-dr", "com.apple.quarantine", there.UTF8String}); p > 0 && !ended(p, code);) usleep(20000);
    start("/usr/bin/open", {"-n", there.UTF8String});
    return false;
}

bool mac::launcher(bool asked) {
    std::error_code e;
    fs::create_directories(home() / "play", e);
    asked |= (NSEvent.modifierFlags & NSEventModifierFlagOption) != 0;
    if (!asked && isComplete() && isKey(savedKey())) return true;
    @autoreleasepool {
        Launcher* l = [Launcher new];
        if (const char* folder = std::getenv("VAL_LAUNCHER")) {
            [l make];
            [l draw:@(folder)];
            return false;
        }
        return [l run];
    }
}

// The ones who played with Wine have these written as on Windows, where a line ends with one letter more. Here it would be part of what it says: the
// agent "Wushu" and that letter is nobody.
static void endLines(const fs::path& file) {
    std::ifstream f(file, std::ios::binary);
    std::string all((std::istreambuf_iterator<char>(f)), {});
    if (!std::erase(all, '\r')) return;
    const fs::path fresh = fs::path(file) += ".part";
    std::error_code e;
    std::ofstream to(fresh, std::ios::binary);
    to << all;
    to.close();
    if (to) fs::rename(fresh, file, e);
}

void mac::unpack() {
    std::error_code e;
    for (const char* file : {"data/loadout.txt", "data/profile.txt", "play/settings.ini"}) endLines(home() / file);
    const fs::path to = home() / "drills", list = home() / "build/drills.txt";
    fs::create_directories(to, e);
    fs::create_directories(list.parent_path(), e);
    const auto sumOf = [](const fs::path& file) {
        NSData* d = [NSData dataWithContentsOfFile:@(file.c_str())];
        unsigned char h[CC_SHA1_DIGEST_LENGTH];
        CC_SHA1(d.bytes, CC_LONG(d.length), h);
        std::string r;
        for (const unsigned char c : h) r += "0123456789abcdef"[c >> 4], r += "0123456789abcdef"[c & 15];
        return r;
    };
    std::map<std::string, std::string> before, now;
    {
        std::ifstream f(list);
        for (std::string name, sum; f >> name >> sum;) before[name] = sum;
    }
    for (const auto& f : fs::directory_iterator(resources() / "drills", e)) {
        const std::string name = f.path().filename().string();
        const auto old = before.find(name);
        const bool there = fs::exists(to / name, e);
        now[name] = sumOf(f.path());
        // it is new, or the one of the version before, as it came. What the player changed or deleted stays so
        if (old == before.end() ? !there : there && old->second != now[name] && sumOf(to / name) == old->second) fs::copy_file(f.path(), to / name, fs::copy_options::overwrite_existing, e);
    }
    if (now == before || now.empty()) return;
    std::ofstream f(list);
    for (const auto& [name, sum] : now) f << name << ' ' << sum << '\n';
}
