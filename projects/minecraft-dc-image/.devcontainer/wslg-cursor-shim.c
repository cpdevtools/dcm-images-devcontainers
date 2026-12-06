/*
 * WSLg does not forward an *empty* X cursor to Windows: a game that hides the
 * pointer keeps the Windows arrow drawn on top of it. Any non-empty cursor is
 * forwarded, so this shim swaps the two "blank cursor" idioms games use for a
 * one-pixel cursor:
 *
 *   SDL  (Minecraft 26+)  XCreatePixmapCursor with an all-zero mask
 *   GLFW (older versions) XcursorImageLoadCursor with an all-transparent image
 *
 * Both libraries dlopen libX11/libXcursor and resolve them with
 * dlsym(handle, ...), which LD_PRELOAD symbol interposition does not reach.
 * So this interposes dlsym itself and hands back wrappers for those two names;
 * every other lookup passes straight through.
 *
 * Links against libc only -- it is preloaded into every process, so the X
 * functions it needs are resolved through the caller's own handle.
 *
 * WSLG_CURSOR_SHIM_DEBUG=1 logs each substitution to stderr.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xcursor/Xcursor.h>

typedef Cursor (*create_pixmap_cursor_fn)(Display *, Pixmap, Pixmap, XColor *, XColor *, unsigned int, unsigned int);
typedef Cursor (*image_load_cursor_fn)(Display *, const XcursorImage *);

static void *(*real_dlsym)(void *, const char *);
static create_pixmap_cursor_fn real_create_pixmap_cursor;
static image_load_cursor_fn real_image_load_cursor;
static void *x11_handle;

static void debug(const char *what) {
    static int enabled = -1;
    if (enabled < 0) enabled = getenv("WSLG_CURSOR_SHIM_DEBUG") != NULL;
    if (enabled) fprintf(stderr, "wslg-cursor-shim: %s -> one-pixel cursor\n", what);
}

/* handle is whatever the caller resolved the wrapped function from; libX11 is
 * either that library or one of its dependencies, so its symbols are in reach. */
static void *x11(void *handle, const char *name) { return real_dlsym(handle, name); }

static Cursor one_pixel_cursor(Display *d, void *handle) {
    Pixmap (*create_bitmap)(Display *, Drawable, const char *, unsigned int, unsigned int) = x11(handle, "XCreateBitmapFromData");
    int (*free_pixmap)(Display *, Pixmap) = x11(handle, "XFreePixmap");
    create_pixmap_cursor_fn create = real_create_pixmap_cursor ? real_create_pixmap_cursor : (create_pixmap_cursor_fn)x11(handle, "XCreatePixmapCursor");
    if (!create_bitmap || !free_pixmap || !create) return None;

    char one = 1;
    Pixmap dot = create_bitmap(d, DefaultRootWindow(d), &one, 1, 1);
    XColor grey = {.red = 0x8000, .green = 0x8000, .blue = 0x8000, .flags = DoRed | DoGreen | DoBlue};
    Cursor cursor = create(d, dot, dot, &grey, &grey, 0, 0);
    free_pixmap(d, dot);
    return cursor;
}

static int mask_is_empty(Display *d, Pixmap mask) {
    Status (*get_geometry)(Display *, Drawable, Window *, int *, int *, unsigned int *, unsigned int *, unsigned int *, unsigned int *) =
        x11(x11_handle, "XGetGeometry");
    XImage *(*get_image)(Display *, Drawable, int, int, unsigned int, unsigned int, unsigned long, int) = x11(x11_handle, "XGetImage");
    if (!mask || !get_geometry || !get_image) return 0;

    Window root;
    int x, y;
    unsigned int w, h, border, depth;
    if (!get_geometry(d, mask, &root, &x, &y, &w, &h, &border, &depth)) return 0;
    if (depth != 1 || w > 64 || h > 64) return 0;

    XImage *image = get_image(d, mask, 0, 0, w, h, 1, XYPixmap);
    if (!image) return 0;
    int empty = 1;
    for (unsigned int j = 0; j < h && empty; j++)
        for (unsigned int i = 0; i < w; i++)
            if (XGetPixel(image, i, j)) {
                empty = 0;
                break;
            }
    XDestroyImage(image);
    return empty;
}

static Cursor shim_create_pixmap_cursor(Display *d, Pixmap source, Pixmap mask, XColor *fg, XColor *bg, unsigned int x, unsigned int y) {
    if (mask_is_empty(d, mask)) {
        Cursor cursor = one_pixel_cursor(d, x11_handle);
        if (cursor != None) {
            debug("empty pixmap cursor");
            return cursor;
        }
    }
    return real_create_pixmap_cursor(d, source, mask, fg, bg, x, y);
}

static void *xcursor_handle;

static Cursor shim_image_load_cursor(Display *d, const XcursorImage *image) {
    if (image && image->pixels) {
        size_t n = (size_t)image->width * image->height, i = 0;
        while (i < n && (image->pixels[i] >> 24) == 0) i++;
        if (i == n) {
            Cursor cursor = one_pixel_cursor(d, xcursor_handle);
            if (cursor != None) {
                debug("transparent image cursor");
                return cursor;
            }
        }
    }
    return real_image_load_cursor(d, image);
}

void *dlsym(void *handle, const char *name) {
    if (!real_dlsym) {
        /* dlsym is versioned; ask for it by each version glibc has shipped it under. */
        static const char *const versions[] = {"GLIBC_2.34", "GLIBC_2.2.5", "GLIBC_2.17", NULL};
        for (int i = 0; versions[i] && !real_dlsym; i++)
            real_dlsym = (void *(*)(void *, const char *))dlvsym(RTLD_NEXT, "dlsym", versions[i]);
        if (!real_dlsym) return NULL;
    }

    void *symbol = real_dlsym(handle, name);
    if (!symbol || handle == RTLD_NEXT || handle == RTLD_DEFAULT) return symbol;

    if (strcmp(name, "XCreatePixmapCursor") == 0) {
        real_create_pixmap_cursor = (create_pixmap_cursor_fn)symbol;
        x11_handle = handle;
        return (void *)shim_create_pixmap_cursor;
    }
    if (strcmp(name, "XcursorImageLoadCursor") == 0) {
        real_image_load_cursor = (image_load_cursor_fn)symbol;
        xcursor_handle = handle;
        return (void *)shim_image_load_cursor;
    }
    return symbol;
}
