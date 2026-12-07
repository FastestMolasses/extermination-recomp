/* mac_platform_test.m — the macOS window layer's input (em_platform_mac.m)
 * with a hidden window and synthesized key events (no window is shown):
 * letters by physical position (an AZERTY "a" on the US Q key is L1's 'q'),
 * other keys, Command / Option as the gait modifiers, the shell's quit
 * request as EM_EVENT_QUIT, Escape in a checkout.
 *   make test-mac-platform
 */
#import <Cocoa/Cocoa.h>
#include "em_platform.h"
#include "platform/mac/em_mac_shell.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void post_key(NSEventType type, unsigned short code, NSString *chars, NSEventModifierFlags mods)
{
    NSEvent *e = [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:mods timestamp:0
                              windowNumber:0 context:nil characters:chars charactersIgnoringModifiers:chars
                                 isARepeat:NO keyCode:code];
    [NSApp postEvent:e atStart:NO];
}

static void post_flags(NSEventModifierFlags mods)
{
    CGEventRef cg = CGEventCreate(NULL);
    CGEventSetType(cg, kCGEventFlagsChanged);
    CGEventSetFlags(cg, (CGEventFlags)mods);
    NSEvent *e = [NSEvent eventWithCGEvent:cg];
    CFRelease(cg);
    [NSApp postEvent:e atStart:NO];
}

/* The next key event the poll yields (skipping none of the others). */
static EmEvent next(EmWindow *w)
{
    EmEvent ev = {0};
    for (int i = 0; i < 100; ++i)
        if (em_window_poll(w, &ev)) return ev;
    ev.type = EM_EVENT_NONE;
    return ev;
}

int main(void)
{
    setenv("EM_HEADLESS", "1", 1);
    @autoreleasepool {
        EmWindow *w = em_window_create("test", 64, 48);
        assert(w);
        struct { unsigned short code; NSString *chars; int want; } k[] = {
            {0x0C, @"a", 'q'},   /* AZERTY: "a" on the US Q key -> L1 */
            {0x00, @"q", 'a'},   /* AZERTY: "q" on the US A key -> stick left */
            {0x0D, @"z", 'w'},   /* AZERTY: "z" on the US W key -> stick up */
            {0x28, @"k", 'k'},   /* K -> CROSS */
            {0x12, @"&", '1'},   /* AZERTY: "&" on the US 1 key -> L2 */
            {0x31, @" ", EM_KEY_SPACE},
            {0x24, @"\r", EM_KEY_RETURN},
            {0x33, @"\x7f", EM_KEY_BACKSPACE},
            {0x7E, @"", EM_KEY_UP},
        };
        for (size_t i = 0; i < sizeof k / sizeof k[0]; ++i) {
            post_key(NSEventTypeKeyDown, k[i].code, k[i].chars, 0);
            EmEvent ev = next(w);
            if (ev.type != EM_EVENT_KEY_DOWN || ev.key != k[i].want) {
                fprintf(stderr, "FAIL key code 0x%02X: type %d key %d, want %d\n", k[i].code, ev.type, ev.key,
                        k[i].want);
                return 1;
            }
            post_key(NSEventTypeKeyUp, k[i].code, k[i].chars, 0);
            ev = next(w);
            assert(ev.type == EM_EVENT_KEY_UP && ev.key == k[i].want);
        }
        printf("PASS keys by position (AZERTY letters and digits), named keys\n");

        post_flags(NSEventModifierFlagCommand);
        EmEvent ev = next(w);
        assert(ev.type == EM_EVENT_KEY_DOWN && ev.key == EM_KEY_CMD);
        post_flags(0);
        ev = next(w);
        assert(ev.type == EM_EVENT_KEY_UP && ev.key == EM_KEY_CMD);
        post_flags(NSEventModifierFlagOption);
        ev = next(w);
        assert(ev.type == EM_EVENT_KEY_DOWN && ev.key == EM_KEY_ALT);
        post_flags(0);
        ev = next(w);
        assert(ev.type == EM_EVENT_KEY_UP && ev.key == EM_KEY_ALT);
        printf("PASS Command / Option as key events\n");

        em_mac_shell_request_quit();
        ev = next(w);
        assert(ev.type == EM_EVENT_QUIT);
        printf("PASS the shell's quit request\n");

        /* A checkout (no EM_DATA_DIR, not a bundle): Escape is a key, the
         * frame loop quits on it (em_frame.c). */
        post_key(NSEventTypeKeyDown, 0x35, @"\033", 0);
        ev = next(w);
        assert(ev.type == EM_EVENT_KEY_DOWN && ev.key == EM_KEY_ESCAPE);
        printf("PASS Escape in a checkout\n");
        em_window_destroy(w);
    }
    return 0;
}
