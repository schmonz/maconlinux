/* Run from Minerale with a disposable Finder window frontmost in MOL.
 * Check the window protocol before exercising the real WM shortcut. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    Display *d = XOpenDisplay(NULL);
    Window w;
    int revert, count, supported = 0;
    XClassHint hint = {0};
    Atom *protocols = NULL;

    if (!d) return 2;
    XGetInputFocus(d, &w, &revert);
    if (w == None || w == PointerRoot || !XGetClassHint(d, w, &hint)
        || strcmp(hint.res_class, "Mol")) {
        fputs("Focus the MOL guest first\n", stderr);
        return 2;
    }
    XFree(hint.res_name);
    XFree(hint.res_class);
    Atom del = XInternAtom(d, "WM_DELETE_WINDOW", False);
    if (XGetWMProtocols(d, w, &protocols, &count)) {
        for (int i = 0; i < count; ++i) supported |= protocols[i] == del;
        XFree(protocols);
    }
    if (!supported) {
        fputs("No WM_DELETE_WINDOW, refusing to send Cmd-W\n", stderr);
        return 1;
    }
    KeyCode cmd = XKeysymToKeycode(d, XK_Super_L);
    KeyCode key = XKeysymToKeycode(d, XK_w);
    if (!cmd || !key) return 2;
    XTestFakeKeyEvent(d, cmd, True, 0);
    XTestFakeKeyEvent(d, key, True, 100);
    XTestFakeKeyEvent(d, key, False, 100);
    XTestFakeKeyEvent(d, cmd, False, 100);
    XSync(d, False);
    XCloseDisplay(d);
    puts("Check that the Finder window closed and the same MOL process survived.");
    return 0;
}
