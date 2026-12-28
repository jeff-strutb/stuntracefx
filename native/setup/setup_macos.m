/*
 * setup_macos.m: the first launch's window on the Mac (AppKit); the work is setup.c.
 *
 *   1 the player's ROM, checked by MD5 as it is chosen
 *   2 the data made from it, with progress
 *   3 ready: the ROM can be put away; Play
 *
 * After an update there is only 2, and the game starts by itself. The game's own window comes after this one, in the same
 * run of the program: as the engine does, this drains Cocoa's queue itself and never runs [NSApp run]. PORT_NOACTIVATE=1
 * leaves the window behind the others, as the engine's; SRFX_SNAPSHOT=DIR writes each page to DIR as a PNG, shows no
 * window at all, and goes on by itself.
 */
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include "setup.h"

/* ---- the folders ------------------------------------------------------------------------------ */
const char *setup_beside(void) { return NULL; }         /* (in the app it would break its signature) */

const char *setup_home(void)
{
    static char dir[1200];

    if (!dir[0]) {
        @autoreleasepool {
            NSString *base = [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES) firstObject];
            if (!base)
                return NULL;
            snprintf(dir, sizeof dir, "%s/" SETUP_PRODUCT, base.fileSystemRepresentation);
        }
    }
    return dir;
}

/* where the player has the app. One just downloaded and not moved is run by macOS from a read-only copy elsewhere
 * (translocation), whose original it can tell */
static NSURL *app_url(void)
{
    NSURL *app = NSBundle.mainBundle.bundleURL;
    void *sec = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY);
    CFURLRef (*original)(CFURLRef, CFErrorRef *) = sec ? (CFURLRef (*)(CFURLRef, CFErrorRef *))dlsym(sec, "SecTranslocateCreateOriginalPathForURL") : NULL;
    CFURLRef u = original ? original((__bridge CFURLRef)app, NULL) : NULL;

    return u ? (NSURL *)CFBridgingRelease(u) : app;
}

const char *setup_save_beside(void)
{
    static char dir[1200];

    if (!dir[0]) {
        @autoreleasepool {
            NSURL *app = app_url();
            if ([app.pathExtension isEqualToString:@"app"])
                snprintf(dir, sizeof dir, "%s/stunt-race-fx-save", app.URLByDeletingLastPathComponent.path.fileSystemRepresentation);
            else
                snprintf(dir, sizeof dir, "%s/save", NSBundle.mainBundle.executablePath.stringByDeletingLastPathComponent.fileSystemRepresentation);
        }
    }
    return dir;
}

const char *setup_save_system(void)
{
    static char dir[1200];

    if (!dir[0] && setup_home()) {
        setup_dirname(dir, sizeof dir, setup_home());
        snprintf(dir + strlen(dir), sizeof dir - strlen(dir), "/stunt-race-fx");
    }
    return dir;
}

/* the Builder put the app in one of these unless told otherwise */
const char *setup_old_saves(int i)
{
    static char dir[1200];

    snprintf(dir, sizeof dir, "%s/Applications/stunt-race-fx-save", i ? "" : NSHomeDirectory().fileSystemRepresentation);
    return dir;
}

/* ---- the window --------------------------------------------------------------------------------- */
enum { WIDTH = 620, HEIGHT = 380, PAGE_WIDTH = WIDTH - 56 };

static NSString *s_rom;
static int s_ok, s_checking;
static volatile int s_cancel;

static NSTextField *label(NSString *s, CGFloat size, BOOL bold)
{
    NSTextField *t = [NSTextField wrappingLabelWithString:s];
    t.font = bold ? [NSFont boldSystemFontOfSize:size] : [NSFont systemFontOfSize:size];
    t.selectable = YES;
    t.preferredMaxLayoutWidth = PAGE_WIDTH;
    return t;
}

static NSTextField *mono(NSString *s)
{
    NSTextField *t = label(s, 11, NO);
    t.font = [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
    t.textColor = NSColor.secondaryLabelColor;
    return t;
}

static NSStackView *stack(NSUserInterfaceLayoutOrientation way, NSArray<NSView *> *views, CGFloat spacing)
{
    NSStackView *s = [NSStackView stackViewWithViews:views];
    s.orientation = way;
    if (way == NSUserInterfaceLayoutOrientationVertical)
        s.alignment = NSLayoutAttributeLeading;
    s.spacing = spacing;
    return s;
}
#define COLUMN NSUserInterfaceLayoutOrientationVertical
#define ROW NSUserInterfaceLayoutOrientationHorizontal

@interface SrfxSetup : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property (strong) NSWindow *window;
@property (strong) NSTextField *line, *status;
@property (strong) NSButton *go;
@property (strong) NSProgressIndicator *bar;
@property int why, result;                      /* result: -1 while it is open */
@property BOOL working, leaving;
- (void)done:(int)ok error:(NSString *)err;
@end

static void progress(void *ctx, double f, const char *s)
{
    SrfxSetup *me = (__bridge SrfxSetup *)ctx;
    NSString *said = s ? @(s) : nil;
    dispatch_async(dispatch_get_main_queue(), ^{
        me.bar.doubleValue = f;
        if (said && !s_cancel)
            me.status.stringValue = said;
    });
}

static void *work_main(void *arg)
{
    SrfxSetup *me = (__bridge_transfer SrfxSetup *)arg;
    char err[1024] = "", *rom;
    int ok;
    @autoreleasepool {
        rom = s_rom ? strdup(s_rom.fileSystemRepresentation) : NULL;
        ok = setup_work(me.why, rom, progress, (__bridge void *)me, &s_cancel, err, sizeof err);
        free(rom);
        NSString *said = @(err);
        dispatch_async(dispatch_get_main_queue(), ^{ [me done:ok error:said]; });
    }
    return NULL;
}

@implementation SrfxSetup

/* Quit, or the window closed: a setup under way is stopped first, and cleans up after itself */
- (void)leave
{
    if (self.working) {
        self.leaving = YES;
        [self stop:nil];
    } else {
        self.result = 0;
    }
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app { (void)app; [self leave]; return NSTerminateCancel; }
- (BOOL)windowShouldClose:(NSWindow *)w { (void)w; [self leave]; return NO; }

- (NSButton *)button:(NSString *)t action:(SEL)a first:(BOOL)first
{
    NSButton *b = [NSButton buttonWithTitle:t target:self action:a];
    if (first)
        b.keyEquivalent = @"\r";
    return b;
}

- (void)page:(NSArray<NSView *> *)rows buttons:(NSArray<NSButton *> *)buttons then:(SEL)next
{
    NSView *root = [NSView new], *content = stack(COLUMN, rows, 14), *bb = stack(ROW, buttons, 8);
    content.translatesAutoresizingMaskIntoConstraints = NO;
    bb.translatesAutoresizingMaskIntoConstraints = NO;
    [root addSubview:content];
    [root addSubview:bb];
    [NSLayoutConstraint activateConstraints:@[
        [root.widthAnchor constraintEqualToConstant:WIDTH],
        [root.heightAnchor constraintGreaterThanOrEqualToConstant:HEIGHT],
        [content.topAnchor constraintEqualToAnchor:root.topAnchor constant:24],
        [content.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:28],
        [content.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-28],
        [bb.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-20],
        [bb.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-20],
        [content.bottomAnchor constraintLessThanOrEqualToAnchor:bb.topAnchor constant:-16],
    ]];
    self.window.contentView = root;
    [self snapshot:next];
}

/* (SRFX_SNAPSHOT) the page as a PNG; next: what a player would press then */
- (void)snapshot:(SEL)next
{
    static int n;
    NSString *dir = NSProcessInfo.processInfo.environment[@"SRFX_SNAPSHOT"];
    int k = ++n;
    if (!dir)
        return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        NSView *v = self.window.contentView;
        NSBitmapImageRep *rep;
        [v layoutSubtreeIfNeeded];
        rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
        [v.effectiveAppearance performAsCurrentDrawingAppearance:^{
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
            [NSColor.windowBackgroundColor setFill];
            NSRectFill(v.bounds);
            [NSGraphicsContext restoreGraphicsState];
        }];
        [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
            writeToFile:[dir stringByAppendingPathComponent:[NSString stringWithFormat:@"page%02d.png", k]] atomically:YES];
        if (next)
            [self performSelector:next withObject:nil afterDelay:0];
    });
}

/* ---- 1: the ROM ---- */
- (void)ask
{
    NSButton *b = [self button:@"Choose..." action:@selector(choose:) first:NO];
    NSTextField *title = [NSTextField labelWithString:@SETUP_ROM_TITLE];
    title.font = [NSFont boldSystemFontOfSize:13];
    self.line = mono(@"No file chosen");
    self.go = [self button:@"Set Up" action:@selector(setUp:) first:YES];
    [self page:@[ label(@SETUP_ASK_TITLE, 20, YES), label(@SETUP_ASK_TEXT, 13, NO),
                  stack(COLUMN, @[ stack(ROW, @[ title, b ], 8), mono(@"Expected MD5  " SETUP_ROM_MD5), self.line ], 4) ]
       buttons:@[ [self button:@"Quit" action:@selector(quit:) first:NO], self.go ] then:NULL];
    if (s_rom)
        [self check:s_rom];
    [self ready];
}

- (void)ready { self.go.enabled = s_ok && !s_checking; }

- (void)choose:(id)s
{
    NSOpenPanel *p = [NSOpenPanel openPanel];
    (void)s;
    p.message = @SETUP_ROM_TITLE;
    [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) {
        if (r == NSModalResponseOK)
            [self check:p.URL.path];
    }];
}

- (void)check:(NSString *)path
{
    NSString *name = path.lastPathComponent;
    s_rom = path;
    s_ok = 0;
    s_checking++;
    self.line.stringValue = [NSString stringWithFormat:@"%@: checking...", name];
    self.line.textColor = NSColor.secondaryLabelColor;
    [self ready];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        SetupCheck c;
        setup_check_rom(path.fileSystemRepresentation, &c);
        NSString *said = [NSString stringWithFormat:@"%@\nYour file's MD5  %s  %@\n%s", name, c.md5, c.ok ? @"✓ matches" : @"✗ does not match", c.note];
        int ok = c.ok;
        dispatch_async(dispatch_get_main_queue(), ^{
            s_checking--;
            if ([s_rom isEqualToString:path]) {         /* (else another was chosen since) */
                self.line.stringValue = said;
                self.line.textColor = ok ? NSColor.systemGreenColor : NSColor.systemRedColor;
                s_ok = ok;
            }
            [self ready];
            [self snapshot:self.go.enabled ? @selector(setUp:) : @selector(quit:)];
        });
    });
}

/* ---- 2: the data ---- */
- (void)setUp:(id)s { (void)s; self.why = SETUP_ASK; [self work]; }

- (void)work
{
    NSButton *stop = [self button:@"Cancel" action:@selector(stop:) first:NO];
    pthread_attr_t a;
    pthread_t t;
    self.bar = [NSProgressIndicator new];
    self.bar.indeterminate = NO;
    self.bar.minValue = 0;
    self.bar.maxValue = 1;
    [self.bar.widthAnchor constraintEqualToConstant:PAGE_WIDTH].active = YES;
    self.status = label(@"Starting", 13, NO);
    [self page:@[ label(self.why == SETUP_ASK ? @SETUP_WORK_TITLE : @SETUP_AGAIN_TITLE, 20, YES), self.bar, self.status ]
       buttons:self.why == SETUP_ASK ? @[ stop ] : @[] then:NULL];
    s_cancel = 0;
    self.working = YES;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, SETUP_STACK);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_create(&t, &a, work_main, (__bridge_retained void *)self);
    pthread_attr_destroy(&a);
}

- (void)stop:(NSButton *)b
{
    s_cancel = 1;
    b.enabled = NO;
    self.status.stringValue = @"Stopping...";
}

/* ---- 3: the result ---- */
- (void)done:(int)ok error:(NSString *)err
{
    self.working = NO;
    if (self.leaving) {
        self.result = 0;
    } else if (ok && self.why != SETUP_ASK) {
        self.result = 1;
    } else if (ok) {
        [self page:@[ label(@SETUP_DONE_TITLE, 20, YES), label(@SETUP_DONE_TEXT, 13, YES),
                      label(@"Updates of the game do not need it either. The game's data is in this folder:", 13, NO), mono(@(setup_data_dir())),
                      label(@"Your records and settings are in this one, beside the game when it can be written there:", 13, NO), mono(@(setup_save_dir())),
                      label(@SETUP_PLAY_TEXT, 13, NO) ]
           buttons:@[ [self button:@"Quit" action:@selector(quit:) first:NO], [self button:@"Play" action:@selector(play:) first:YES] ]
              then:@selector(play:)];
    } else if (s_cancel) {
        [self ask];
    } else {
        NSTextField *t = label(err, 13, NO);
        t.textColor = NSColor.systemRedColor;
        [self page:@[ label(@SETUP_FAIL_TITLE, 20, YES), t ]
           buttons:@[ [self button:@"Quit" action:@selector(quit:) first:NO],
                      [self button:self.why == SETUP_ASK ? @"Back" : @"Choose the ROM" action:@selector(back:) first:YES] ]
              then:@selector(quit:)];
    }
}

- (void)back:(id)s { (void)s; [self ask]; }
- (void)play:(id)s { (void)s; self.result = 1; }
- (void)quit:(id)s { (void)s; [self leave]; }
@end

int setup_screens(int why)
{
    int result;
    @autoreleasepool {
        SrfxSetup *me = [SrfxSetup new];
        NSMenu *bar = [NSMenu new], *app = [NSMenu new];
        NSMenuItem *item = [NSMenuItem new];
        BOOL hidden = getenv("SRFX_SNAPSHOT") != NULL;
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:hidden ? NSApplicationActivationPolicyProhibited : NSApplicationActivationPolicyRegular];
        NSApp.delegate = me;
        [app addItemWithTitle:@"Quit " SETUP_PRODUCT action:@selector(terminate:) keyEquivalent:@"q"];
        item.submenu = app;
        [bar addItem:item];
        NSApp.mainMenu = bar;
        [NSApp finishLaunching];
        me.result = -1;
        me.why = why;
        me.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, WIDTH, HEIGHT)
                                                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                                  backing:NSBackingStoreBuffered defer:YES];
        me.window.releasedWhenClosed = NO;
        me.window.title = @SETUP_PRODUCT;
        me.window.delegate = me;
        if (setup_given)
            s_rom = @(setup_given);
        if (why != SETUP_ASK)
            [me work];
        else
            [me ask];
        if (!hidden) {
            [me.window center];
            if (getenv("PORT_NOACTIVATE")) {
                [me.window orderBack:nil];
            } else {
                [me.window makeKeyAndOrderFront:nil];
                [NSApp activateIgnoringOtherApps:YES];
            }
        }
        while (me.result < 0) {
            @autoreleasepool {
                NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:0.25]
                                                   inMode:NSDefaultRunLoopMode dequeue:YES];
                if (e)
                    [NSApp sendEvent:e];
                [NSApp updateWindows];
            }
        }
        result = me.result;
        me.window.delegate = nil;
        [me.window orderOut:nil];
        [me.window close];
        NSApp.delegate = nil;                   /* (the engine sets the game's own, and its menu) */
    }
    return result;
}
