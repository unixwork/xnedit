/*
 * Copyright 2019 Olaf Wintermann
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#ifdef FSB_ENABLE_PLACES
#include "filedialog_places.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include <time.h>
#include <dirent.h>
#include <fnmatch.h>
#include <errno.h>
#include <inttypes.h>
#include <unistd.h>
#include <fcntl.h>
#if (XmVersion == 2003 && XmUPDATE_LEVEL >= 3 && USE_XFT == 1) || XmVersion > 2003
#include <X11/Xft/Xft.h>
#endif
#include <Xm/PrimitiveP.h>
#include <Xm/XpmP.h>
#include "fileD-pixmaps.xpm"
#include <X11/CoreP.h>

#include "../Microline/XmL/Grid.h"

#include <X11/Xresource.h>
#include <X11/keysym.h>
#include <X11/cursorfont.h>
#include "nedit_malloc.h"
#include "utils.h"
#include "fileUtils.h"
#include "getfiles.h"
#include "misc.h"
#include "textfield.h"
#include "ec_glob.h"
#include "pathutils.h"
#include "unicode.h"

#include "../source/preferences.h"
#include "../source/filter.h"

#include "DialogF.h"

static char *recentPatterns[6];
static const char *const commonPatterns[] = {
    "*", "*.c", "*.h", "*.cpp", "*.py", "*.sh", "*.txt", "*.md"
};
/* Like the new-folder pixmaps these are shared across dialogs. */
typedef struct {
    Pixmap image, mask;
} PlaceImage;

static Pixel panelColor, edgeColor, bevelColor, highlightColor;
static PlaceImage folderIcon, diskIcon, plusIcon, minusIcon, gradient, highlight,
        sortUp, sortDown;

static void load_image(Widget w, PlaceImage *icon, char **xpm, Boolean flatten)
{
    Display *dpy = XtDisplay(w);
    Window root = RootWindowOfScreen(XtScreen(w));
    XpmAttributes attr = {0};
    attr.valuemask = XpmDepth | XpmColormap | XpmSize;
    attr.depth = w->core.depth;
    attr.colormap = w->core.colormap;
    if (XpmCreatePixmapFromData(dpy, root, xpm, &icon->image, &icon->mask, &attr) < 0)
        return;
    /* Extend the gradient with the panel colour so tall buttons don't tile. */
    if (icon == &gradient || icon == &highlight) {
        Pixmap tile = XCreatePixmap(dpy, root, attr.width, 128, attr.depth);
        GC gc = XCreateGC(dpy, tile, 0, NULL);
        XSetForeground(dpy, gc, panelColor);
        XFillRectangle(dpy, tile, gc, 0, 0, attr.width, 128);
        XCopyArea(dpy, icon->image, tile, gc, 0, 0, attr.width, attr.height, 0, 0);
        XFreeGC(dpy, gc);
        XFreePixmap(dpy, icon->image);
        icon->image = tile;
    }
    /* Motif button labels do not take a separate transparency mask. */
    if (flatten && icon->mask) {
        Pixmap tile = XCreatePixmap(dpy, root, attr.width, attr.height, attr.depth);
        GC gc = XCreateGC(dpy, tile, 0, NULL);
        XSetForeground(dpy, gc, panelColor);
        if (gradient.image) {
            XSetTile(dpy, gc, gradient.image);
            XSetTSOrigin(dpy, gc, 0, ((int)attr.height - 32) / 2);
            XSetFillStyle(dpy, gc, FillTiled);
        }
        XFillRectangle(dpy, tile, gc, 0, 0, attr.width, attr.height);
        XSetClipMask(dpy, gc, icon->mask);
        XCopyArea(dpy, icon->image, tile, gc, 0, 0, attr.width, attr.height, 0, 0);
        XFreeGC(dpy, gc);
        XFreePixmap(dpy, icon->image);
        icon->image = tile;
    }
    XpmFreeAttributes(&attr);
}

static void load_places_art(Widget w)
{
    static Boolean loaded;
    if (loaded)
        return;
    loaded = True;
    load_image(w, &gradient, vgradient_xpm, False);
    load_image(w, &highlight, vgradient_highlight_xpm, False);
    load_image(w, &folderIcon, folder_icon_xpm, False);
    load_image(w, &diskIcon, hdd_xpm, True);
    load_image(w, &plusIcon, list_add_xpm, True);
    load_image(w, &minusIcon, list_remove_xpm, True);
    load_image(w, &sortUp, uparrow_xpm, False);
    load_image(w, &sortDown, downarrow_xpm, False);
}

static Pixel dialog_color(Widget w, char *name, Pixel fallback)
{
    Pixel pixel;
    XrmValue from = {strlen(name)+1, name}, to = {sizeof(pixel), (XPointer)&pixel};
    return XtConvertAndStore(w, XmRString, &from, XmRPixel, &to) ? pixel : fallback;
}

/* Save just the resources we override. Re-read them on each entry into
 * Places so a new native color profile is picked up between visits. */
typedef struct ThemeEntry {
    Widget widget;
    Arg *original;
    Cardinal count;
    struct ThemeEntry *next;
} ThemeEntry;

static ThemeEntry *save_theme(ThemeEntry **head, Widget w)
{
    ThemeEntry *entry = NEditCalloc(1, sizeof(*entry));
    entry->widget = w;
    entry->next = *head;
    *head = entry;
    return entry;
}

/* XtGetValues needs a pointer of the resource's actual type. */
#define SAVE_RESOURCE(entry, name, type) do { \
    type value = 0; \
    (entry)->original = NEditRealloc((entry)->original, \
            ((entry)->count + 1) * sizeof(Arg)); \
    XtVaGetValues((entry)->widget, name, &value, NULL); \
    XtSetArg((entry)->original[(entry)->count], name, value); \
    (entry)->count++; \
} while (0)

static void restore_theme(ThemeEntry **head, Boolean restore)
{
    while (*head) {
        ThemeEntry *entry = *head;
        *head = entry->next;
        if (restore)
            XtSetValues(entry->widget, entry->original, entry->count);
        NEditFree(entry->original);
        NEditFree(entry);
    }
}

static void mark_sliders(ThemeEntry **head, Widget container)
{
    Widget bars[2] = {NULL, NULL};
    XtVaGetValues(container, XmNhorizontalScrollBar, &bars[0],
            XmNverticalScrollBar, &bars[1], NULL);
    for (int i = 0; i < 2; i++) {
        if (bars[i]) {
            ThemeEntry *entry = save_theme(head, bars[i]);
            SAVE_RESOURCE(entry, XmNsliderMark, unsigned char);
            XtVaSetValues(bars[i], XmNsliderMark, XmTHUMB_MARK, NULL);
        }
    }
}

static void save_edges(ThemeEntry *entry)
{
    SAVE_RESOURCE(entry, XmNtopShadowColor, Pixel);
    SAVE_RESOURCE(entry, XmNbottomShadowColor, Pixel);
}

static void panel_background(ThemeEntry **head, Widget w)
{
    ThemeEntry *entry = save_theme(head, w);
    SAVE_RESOURCE(entry, XmNbackground, Pixel);
    XtVaSetValues(w, XmNbackground, panelColor, NULL);
}

static void decorate_dialog(ThemeEntry **head, Widget w)
{
    if (XmIsForm(w) || XmIsRowColumn(w) || XmIsDrawingArea(w)) {
        panel_background(head, w);
        /* Path buttons are recreated on navigation. Never retain them. */
        if (XmIsDrawingArea(w))
            return;
        WidgetList children;
        Cardinal count;
        XtVaGetValues(w, XmNchildren, &children, XmNnumChildren, &count, NULL);
        for (Cardinal i = 0; i < count; i++)
            if (XtIsManaged(children[i]))
                decorate_dialog(head, children[i]);
    } else if (XmIsComboBox(w)) {
        ThemeEntry *entry = save_theme(head, w);
        SAVE_RESOURCE(entry, XmNbackground, Pixel);
        SAVE_RESOURCE(entry, XmNshadowThickness, Dimension);
        SAVE_RESOURCE(entry, XmNwidth, Dimension);
        SAVE_RESOURCE(entry, XmNheight, Dimension);
        save_edges(entry);
        Dimension width = w->core.width, height = w->core.height;
        XtVaSetValues(w, XmNbackground, panelColor, XmNshadowThickness, 1,
                XmNtopShadowColor, WhitePixelOfScreen(XtScreen(w)),
                XmNbottomShadowColor, edgeColor, NULL);
        XtVaSetValues(w, XmNwidth, width, XmNheight, height, NULL);
        Widget field = NULL, list = NULL;
        XtVaGetValues(w, XmNtextField, &field, XmNlist, &list, NULL);
        if (field)
            panel_background(head, field);
        if (list) {
            panel_background(head, list);
            mark_sliders(head, XtParent(list));
        }
    } else if (XmIsSeparator(w) || XmIsToggleButton(w) ||
               (XmIsLabel(w) && !XmIsPushButton(w))) {
        ThemeEntry *entry = save_theme(head, w);
        SAVE_RESOURCE(entry, XmNbackground, Pixel);
        SAVE_RESOURCE(entry, XmNforeground, Pixel);
        if (XmIsSeparator(w) || XmIsToggleButton(w)) {
            save_edges(entry);
            XtVaSetValues(w, XmNtopShadowColor, WhitePixelOfScreen(XtScreen(w)),
                    XmNbottomShadowColor, edgeColor, NULL);
        }
        XtVaSetValues(w, XmNbackground, panelColor,
                XmNforeground, BlackPixelOfScreen(XtScreen(w)), NULL);
    }
}

static void shade_hover(Widget w, XtPointer client, XEvent *event, Boolean *dispatch)
{
    if (event->type == EnterNotify || event->type == LeaveNotify)
        XtVaSetValues(w, XmNbackgroundPixmap,
                event->type == EnterNotify ? highlight.image : gradient.image, NULL);
}

static void shade_button(Widget w)
{
    if (highlight.image && gradient.image)
        XtAddEventHandler(w, EnterWindowMask | LeaveWindowMask, False, shade_hover, NULL);
    if (gradient.image)
        XtVaSetValues(w, XmNbackgroundPixmap, gradient.image,
                XmNforeground, BlackPixelOfScreen(XtScreen(w)),
                XmNbackground, panelColor, XmNhighlightThickness, 1,
                XmNhighlightColor, highlightColor, XmNshadowThickness, 1,
                XmNtopShadowColor, WhitePixelOfScreen(XtScreen(w)),
                XmNbottomShadowColor, edgeColor, NULL);
    if (XmIsPushButton(w))
        XtVaSetValues(w, XmNborderWidth, 0,
                XmNdefaultButtonShadowThickness, 0, NULL);
    else if (XmIsToggleButton(w))
        XtVaSetValues(w, XmNmarginHeight, 2, XmNfillOnSelect, False,
                XmNselectColor, panelColor, XmNbottomShadowColor, edgeColor, NULL);
}
typedef struct {
    XmRenderTable normal, bold;
    Pixel originalBlank, originalSelectBg, originalSelectFg, selection;
    Dimension originalHighlightThickness;
    Pixel background, foreground, stripe;
    Colormap colormap;
    Pixel allocated[2];
    int ncolors;
} PlacesStyle;

static const char *placeFolders[] = {"Desktop", "Documents", "Downloads"};

struct PlacesView {
    Widget listItem, detailItem, placesItem;
    PlacesStyle style;
    Widget divider;
    int sidebarWidth;
    int metadataWidth;
    double nameFraction, sizeFraction;
    int dragOffset;
    Widget dirLabel;
    Widget fileLabel;
    Widget recentItems[XtNumber(recentPatterns)], recentTitle;
    Widget shortcuts, addPlace, removePlace;
    ThemeEntry *theme;
    Boolean themeInitialized;
    Widget form, view, menu, newFolder, separator;
    Widget nativeLabel, nativeForm, nativeField, nativeHidden, placesField, placesHidden;
    Dimension placesMargin;
    Widget nativeOK, nativeCancel, placesOK, placesCancel;
    Widget pathFrame, filterForm, options;
    char **bookmarks;
    int fixedPlaces;
    int placeCount;
};

void PlacesResizePath(Widget w, PathBar *p)
{
    /* The frame owns our geometry. Managing buttons can synchronously
     * trigger another resize, especially when the arrows appear. */
    if (p->layingOut || !p->numSegments)
        return;
    p->layingOut = True;
    Dimension width = w->core.width;
    Dimension height = w->core.height;

    Dimension *segW = NEditCalloc(p->numSegments, sizeof(Dimension));

    int gap = p->places ? 2 : 0;
    unsigned int pathWidth = 0;
    for (size_t i = 0; i < p->numSegments; i++) {
        segW[i] = p->pathSegments[i]->core.width;
        pathWidth += segW[i] + gap;
    }
    Boolean arrows = !p->input && pathWidth + 10 > width;

    /* calc max visible widgets */
    int start = 0;
    if(arrows) {
        Dimension vis = p->lw+p->rw;
        for(int i=p->numSegments;i>0;i--) {
            Dimension segWidth = segW[i-1] + gap;
            if(vis + segWidth + 10 > width) {
                start = i;
                arrows = True;
                break;
            }
            vis += segWidth;
        }
    } else {
        p->shift = 0;
    }

    int leftShift = 0;
    if(p->shift < 0) {
        if(start + p->shift < 0) {
            leftShift = start;
            start = 0;
            p->shift = -leftShift;
        } else {
            leftShift = -p->shift; /* negative shift */
            start += p->shift;
        }
    }

    int x = 0;
    if(arrows) {
        XtManageChild(p->left);
        XtManageChild(p->right);
        x = p->lw;
    } else {
        XtUnmanageChild(p->left);
        XtUnmanageChild(p->right);
    }

    for(int i=0;i<p->numSegments;i++) {
        if(i >= start && i < p->numSegments - leftShift && !p->input) {
            Widget segment = p->pathSegments[i];
            XtConfigureWidget(segment, x, 0, segW[i], height, segment->core.border_width);
            x += segW[i] + gap;
            XtManageChild(p->pathSegments[i]);
        } else {
            XtUnmanageChild(p->pathSegments[i]);
        }
    }

    if(arrows) {
        XtConfigureWidget(p->left, 0, 0, p->lw, height, p->left->core.border_width);
        XtConfigureWidget(p->right, x, 0, p->rw, height, p->right->core.border_width);
    }
    NEditFree(segW);
    XtConfigureWidget(p->textfield, 0, 0, width, height, p->textfield->core.border_width);
    p->layingOut = False;
}

void PlacesStylePath(PathBar *bar, const char *path)
{
    if (bar->places) {
        for (int j = 0; j < bar->numSegments; j++) {
            shade_button(bar->pathSegments[j]);
            XtVaSetValues(bar->pathSegments[j], XmNmarginWidth, 4, NULL);
        }
        if (path[0] == '/' && diskIcon.image)
            XtVaSetValues(bar->pathSegments[0], XmNlabelType, XmPIXMAP,
                    XmNlabelPixmap, diskIcon.image, NULL);
    }
    /* Request the natural height when rebuilding the path, never from
     * the resize callback. The frame supplies the actual width. */
    Dimension natural = bar->textfield->core.height;
    for (size_t j = 0; j < bar->numSegments; j++)
        if (bar->pathSegments[j]->core.height > natural)
            natural = bar->pathSegments[j]->core.height;
    if (natural != bar->widget->core.height)
        XtVaSetValues(bar->widget, XmNheight, natural, NULL);
}

static int column_pixels(Widget grid, int col)
{
    return XmLGridColumnWidthInPixels(XmLGridGetColumn(grid, XmCONTENT, col));
}

static int grid_width(Widget grid)
{
    Dimension width, shadow;
    XtVaGetValues(grid, XmNwidth, &width, XmNshadowThickness, &shadow, NULL);
    return (int)width - 2 * shadow - XmLGridVSBWidth(grid) - 2;
}

/* A Name drag divides the remaining space between Size and Modified.
 * A Size drag moves only its shared boundary with Modified. Keep the
 * user's proportions through directory changes and temporary resizes. */
static void fit_places_columns(FileDialogData *data, int dragged)
{
    Widget grid = data->grid;
    int width = grid_width(grid);
    if (width < 3 || !data->places->metadataWidth)
        return;

    /* Relax the minimums together if the pane is unusually narrow. */
    double scale = width < 260 ? (width - 3) / 257.0 : 1.0;
    int minName = 1 + (int)(89 * scale);
    int minSize = 1 + (int)(64 * scale);
    int minDate = 1 + (int)(104 * scale);
    int name = data->places->nameFraction ?
            (int)(width * data->places->nameFraction + 0.5) : width - data->places->metadataWidth;
    if (dragged == 0)
        name = column_pixels(grid, 0);
    name = MAX(minName, MIN(name, width - minSize - minDate));
    int rest = width - name;
    int size = dragged == 1 ? column_pixels(grid, 1) :
            (int)(rest * data->places->sizeFraction + 0.5);
    size = MAX(minSize, MIN(size, rest - minDate));
    if (dragged == 0)
        data->places->nameFraction = (double)name / width;
    if (dragged == 1)
        data->places->sizeFraction = (double)size / rest;

    int widths[] = {name, size, rest - size};
    XtVaSetValues(grid, XmNlayoutFrozen, True, NULL);
    for (int col = 0; col < 3; col++)
        XtVaSetValues(grid, XmNcolumn, col, XmNcolumnWidth, widths[col],
                XmNcolumnSizePolicy, XmCONSTANT, NULL);
    XtVaSetValues(grid, XmNscrollColumn, 0, XmNlayoutFrozen, False, NULL);
}

static void grid_resized(Widget grid, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    XmLGridCallbackStruct *cb = call;
    if (data->selectedview != VIEW_PLACES)
        return;
    if (cb->reason == XmCR_RESIZE_COLUMN && cb->columnType == XmCONTENT)
        fit_places_columns(data, cb->column);
    else if (cb->reason == XmCR_RESIZE_GRID)
        fit_places_columns(data, -1);
}

/* One pair of fonts and one masked folder pixmap per dialog. */
static XmRenderTable places_font(Widget w, Boolean bold)
{
#if (XmVersion == 2003 && XmUPDATE_LEVEL >= 3 && USE_XFT == 1) || XmVersion > 2003
    /* OpenMotif caches named Xft renditions beyond the dialog lifetime.
     * Give each rendition its own Xft reference so its last render table
     * releases the font without going through that cache. */
    Display *dpy = XtDisplay(w);
    const char *style = bold ? "Bold" : "Regular";
    XftFont *xft = XftFontOpen(dpy, XScreenNumberOfScreen(XtScreen(w)),
            FC_FAMILY, FcTypeString, "Sans",
            FC_STYLE, FcTypeString, style,
            FC_SIZE, FcTypeInteger, 10, NULL);
    if (xft) {
        Arg args[2];
        XtSetArg(args[0], XmNfontType, XmFONT_IS_XFT);
        XtSetArg(args[1], XmNxftFont, xft);
        XmRendition font = XmRenditionCreate(w, XmFONTLIST_DEFAULT_TAG, args, 2);
        if (font) {
            XmRenderTable table = XmRenderTableAddRenditions(NULL, &font, 1, XmMERGE_NEW);
            XmRenditionFree(font);
            if (table)
                return table;
        } else {
            XftFontClose(dpy, xft);
        }
    }
#endif
    return XmLRenderTableCopyDefault(w);
}

static Pixel places_color(Display *dpy, PlacesStyle *style, XColor color)
{
    if (!XAllocColor(dpy, style->colormap, &color))
        return style->foreground;
    style->allocated[style->ncolors++] = color.pixel;
    return color.pixel;
}

static void init_places_style(FileDialogData *data)
{
    PlacesStyle *style = &data->places->style;
    Widget grid = data->grid;
    Display *dpy = XtDisplay(grid);
    XtVaGetValues(data->dirlist, XmNbackground, &style->background,
            XmNforeground, &style->foreground, XmNcolormap, &style->colormap, NULL);
    style->normal = places_font(grid, False);
    style->bold = places_font(grid, True);

    /* Tint every other row toward the theme's text color. */
    XColor bg = {.pixel = style->background}, fg = {.pixel = style->foreground};
    XQueryColor(dpy, style->colormap, &bg);
    XQueryColor(dpy, style->colormap, &fg);
    /* Detail shares the grid and should retain its own selection colors. */
    XtVaGetValues(grid, XmNblankBackground, &style->originalBlank,
            XmNhighlightThickness, &style->originalHighlightThickness,
            XmNselectBackground, &style->originalSelectBg,
            XmNselectForeground, &style->originalSelectFg, NULL);
    if (bg.red > 0xd000 && bg.green > 0xd000 && bg.blue > 0xd000 &&
            fg.red < 0x8000 && fg.green < 0x8000 && fg.blue < 0x8000) {
        style->background = WhitePixelOfScreen(XtScreen(grid));
        bg.red = bg.green = bg.blue = 65535;
    }
    XColor blue = {.red=0x6070, .green=0x80a0, .blue=0x9fb0};
    style->selection = places_color(dpy, style, blue);
    XtVaSetValues(data->places->shortcuts, XmNselectBackground, style->selection,
            XmNselectForeground, WhitePixelOfScreen(XtScreen(grid)), NULL);
    bg.red = (19 * bg.red + fg.red) / 20;
    bg.green = (19 * bg.green + fg.green) / 20;
    bg.blue = (19 * bg.blue + fg.blue) / 20;
    style->stripe = places_color(dpy, style, bg);
    if (style->stripe == style->foreground)
        style->stripe = style->background;

}

static void free_places_style(FileDialogData *data)
{
    PlacesStyle *style = &data->places->style;
    if (!style->normal)
        return;
    Display *dpy = XtDisplay(data->grid);
    /* Drop cell references before releasing the two render tables. */
    XmLGridDeleteAllRows(data->grid, XmCONTENT);
    if (style->ncolors)
        XFreeColors(dpy, style->colormap, style->allocated, style->ncolors, 0);
#if (XmVersion == 2003 && XmUPDATE_LEVEL >= 3 && USE_XFT == 1) || XmVersion > 2003
    /* Xft keeps unreferenced fonts in a display-wide cache. Allow eviction
     * while releasing the Places renditions, then reload the X defaults.
     * XNEdit does not install programmatic Xft defaults. */
    FcPattern *policy = FcPatternBuild(NULL,
            XFT_MAX_UNREF_FONTS, FcTypeInteger, 0, NULL);
    if (policy && !XftDefaultSet(dpy, policy)) {
        FcPatternDestroy(policy);
        policy = NULL;
    }
#endif
    XmRenderTableFree(style->normal);
    XmRenderTableFree(style->bold);
#if (XmVersion == 2003 && XmUPDATE_LEVEL >= 3 && USE_XFT == 1) || XmVersion > 2003
    if (policy)
        XftDefaultSet(dpy, NULL);
#endif
}

/* Set ranges while layout is frozen. Only content cells are affected. */
static void style_places_rows(FileDialogData *data, int rows, int folders)
{
    Widget grid = data->grid;
    PlacesStyle *style = &data->places->style;
    if (!rows)
        return;
    XtVaSetValues(grid, XmNrowType, XmCONTENT,
            XmNcellRenderTable, style->normal,
            XmNcellBackground, style->background, XmNcellForeground, style->foreground,
            XmNcellTopBorderType, XmBORDER_NONE, XmNcellBottomBorderType, XmBORDER_NONE,
            XmNcellLeftBorderType, XmBORDER_NONE, XmNcellRightBorderType, XmBORDER_NONE,
            XmNcellMarginTop, 2, XmNcellMarginBottom, 2,
            XmNcellMarginLeft, 6, XmNcellMarginRight, 6, NULL);
    if (rows > 1)
        XtVaSetValues(grid, XmNrowRangeStart, 1, XmNrowRangeEnd, rows-1,
                XmNrowStep, 2, XmNcellBackground, style->stripe, NULL);
    if (folders && folderIcon.image)
        XtVaSetValues(grid, XmNcolumn, 0, XmNrowRangeStart, 0,
                XmNrowRangeEnd, folders-1, XmNcellType, XmICON_CELL,
                XmNcellRenderTable, style->bold, XmNcellPixmap, folderIcon.image,
                XmNcellPixmapMask, folderIcon.mask, NULL);
}

#define DIVIDER_WIDTH 9

/* Limit the visible width without losing the user's choice on a temporary
 * window shrink. The right pane gets all additional horizontal space. */
static int sidebar_width(FileDialogData *data, int requested)
{
    Dimension width;
    XtVaGetValues(data->listform, XmNwidth, &width, NULL);
    int limit = (int)width - DIVIDER_WIDTH - 300;
    if (limit < 100)
        limit = 100;
    return requested < 100 ? 100 : requested > limit ? limit : requested;
}

static void sidebar_event(Widget w, XtPointer client, XEvent *event, Boolean *dispatch)
{
    FileDialogData *data = client;
    if (data->selectedview != VIEW_PLACES)
        return;
    switch (event->type) {
    case EnterNotify: {
        Cursor cursor = XCreateFontCursor(XtDisplay(w), XC_sb_h_double_arrow);
        XDefineCursor(XtDisplay(w), XtWindow(w), cursor);
        XFreeCursor(XtDisplay(w), cursor);
        return;
    }
    case ButtonPress:
        if (event->xbutton.button == Button1)
            data->places->dragOffset = event->xbutton.x;
        return;
    case MotionNotify: {
        Position x, y;
        XtTranslateCoords(data->listform, 0, 0, &x, &y);
        data->places->sidebarWidth = sidebar_width(data,
                event->xmotion.x_root - x - data->places->dragOffset);
        break;
    }
    case ConfigureNotify:
        break;
    default:
        return;
    }
    XtVaSetValues(data->places->divider, XmNleftOffset,
            sidebar_width(data, data->places->sidebarWidth), NULL);
}

static void visit_folder(FileDialogData *data, const char *folder)
{
    /* Rebuilding the grid frees its entries, including the original path. */
    char *path = NEditStrdup(folder);
    FileDialogUpdateDir(data, path);
    if (data->currentPath)
        PathBarSetPath(data->pathBar, data->currentPath);
    NEditFree(path);
    XmProcessTraversal(data->grid, XmTRAVERSE_CURRENT);
}

/* Paint just the header interiors. Grid hit testing, resize handles and
 * keyboard sorting remain owned by Microline. */
static void draw_heading(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    XmLGridCallbackStruct *cb = call;
    if (cb->rowType != XmHEADING || data->selectedview != VIEW_PLACES ||
            !data->places->style.normal ||
            !gradient.image || cb->column < 0 || cb->column > 2)
        return;
    Boolean sidebar = w == data->places->shortcuts;
    XRectangle rect = *cb->drawInfo->cellRect;
    if (rect.width <= 4 || rect.height <= 4)
        return;
    Display *dpy = XtDisplay(w);
    Window win = XtWindow(w);
    GC gc = cb->drawInfo->gc;
    XSetClipRectangles(dpy, gc, 0, 0, cb->clipRect, 1, Unsorted);
    XSetTile(dpy, gc, gradient.image);
    XSetTSOrigin(dpy, gc, rect.x, rect.y);
    XSetFillStyle(dpy, gc, FillTiled);
    XFillRectangle(dpy, win, gc, rect.x+1, rect.y+1, rect.width-2, rect.height-2);
    XSetFillStyle(dpy, gc, FillSolid);
    XSetTSOrigin(dpy, gc, 0, 0);
    XSetForeground(dpy, gc, edgeColor);
    XDrawRectangle(dpy, win, gc, rect.x, rect.y, rect.width-1, rect.height-1);
    XSetForeground(dpy, gc, WhitePixelOfScreen(XtScreen(w)));
    XDrawLine(dpy, win, gc, rect.x+1, rect.y+1, rect.x+rect.width-2, rect.y+1);
    XDrawLine(dpy, win, gc, rect.x+1, rect.y+1, rect.x+1, rect.y+rect.height-2);
    XSetClipMask(dpy, gc, None);
    if (rect.width < 24)
        return;
    static char *titles[] = {"Name", "Size", "Modified"};
    XmString title = XmStringCreateLocalized(sidebar ? "Places" : titles[cb->column]);
    XSetForeground(dpy, gc, BlackPixelOfScreen(XtScreen(w)));
    rect.x += 5;
    rect.width -= 10;
    int column;
    unsigned char order;
    XmLGridGetSort(w, &column, &order);
    if (!sidebar && cb->column == column && order != XmSORT_NONE && rect.width > 20) {
        PlaceImage icon = order == XmSORT_ASCENDING ? sortUp : sortDown;
        if (icon.image)
            XmLPixmapDraw(w, icon.image, icon.mask, 9, 5, XmALIGNMENT_RIGHT,
                    gc, &rect, cb->clipRect);
        rect.width -= 14;
    }
    XmLStringDraw(w, title, XmSTRING_DIRECTION_L_TO_R, data->places->style.normal,
            sidebar ? XmALIGNMENT_CENTER : XmALIGNMENT_LEFT, gc, &rect, cb->clipRect);
    XmStringFree(title);
}

static void shortcut_resize(Widget w, XtPointer client, XtPointer call)
{
    if (call && ((XmLGridCallbackStruct *)call)->reason != XmCR_RESIZE_GRID)
        return;
    Dimension width, shadow;
    XtVaGetValues(w, XmNwidth, &width, XmNshadowThickness, &shadow, NULL);
    int available = width - 2 * shadow;
    if (available > 0)
        XtVaSetValues(w, XmNcolumn, 0, XmNcolumnSizePolicy, XmCONSTANT,
                XmNcolumnWidth, available, NULL);
}

static void shortcut_activate(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    XmLGridCallbackStruct *cb = call;
    if (cb->rowType == XmCONTENT && cb->row >= 0 && cb->row < data->places->placeCount)
        visit_folder(data, data->places->bookmarks[cb->row]);
}

static void add_place(FileDialogData *data, const char *label, char *path)
{
    int row = data->places->placeCount++;
    data->places->bookmarks[row] = path;
    PlaceImage icon = !strcmp(path, "/") ? diskIcon : folderIcon;
    Widget w = data->places->shortcuts;
    XmLGridAddRows(w, XmCONTENT, row, 1);
    XmString str = FSNameCreateLocalized((char *)label);
    if (icon.image)
        XtVaSetValues(w, XmNrow, row, XmNcellType, XmICON_CELL,
                XmNcellPixmap, icon.image, XmNcellPixmapMask, icon.mask, NULL);
    XtVaSetValues(w, XmNrow, row, XmNcellString, str, NULL);
    XmStringFree(str);
}

static void free_places(FileDialogData *data)
{
    if (data->places->placeCount)
        XmLGridDeleteRows(data->places->shortcuts, XmCONTENT, 0, data->places->placeCount);
    while (data->places->placeCount)
        NEditFree(data->places->bookmarks[--data->places->placeCount]);
    NEditFree(data->places->bookmarks);
    data->places->bookmarks = NULL;
}

static int place_index(FileDialogData *data, const char *path)
{
    if (!path)
        return -1;
    size_t n = strlen(path);
    while (n > 1 && path[n-1] == '/')
        n--;
    for (int i = 0; i < data->places->placeCount; i++)
        if (strlen(data->places->bookmarks[i]) == n && !strncmp(path, data->places->bookmarks[i], n))
            return i;
    return -1;
}

/* Resolve the live selection each time. Row data is freed on navigation. */
static const char *bookmark_target(FileDialogData *data)
{
    int row = XmLGridGetSelectedRow(data->grid);
    FileElm *entry = row >= 0 ? FileDialogGridEntry(data, row) : NULL;
    return entry && entry->isDirectory ? entry->path : data->currentPath;
}

static void update_add_place(FileDialogData *data)
{
    const char *target = bookmark_target(data);
    XtSetSensitive(data->places->addPlace, target && place_index(data, target) < 0);
}

static void select_place(FileDialogData *data)
{
    int i = place_index(data, data->currentPath);
    XmLGridDeselectAllRows(data->places->shortcuts, False);
    if (i >= 0)
        XmLGridSelectRow(data->places->shortcuts, i, False);
    update_add_place(data);
    XtSetSensitive(data->places->removePlace, i >= data->places->fixedPlaces);
}

/* User bookmarks are absolute paths, one per line. Keep unavailable
 * directories (for example, unmounted network shares) in the file. */
typedef struct {
    char **paths;
    int count;
} BookmarkList;

static void free_bookmarks(BookmarkList *list)
{
    while (list->count)
        NEditFree(list->paths[--list->count]);
    NEditFree(list->paths);
    list->paths = NULL;
}

static void trim_path(char *path)
{
    size_t len = strlen(path);
    while (len > 1 && path[len-1] == '/')
        path[--len] = '\0';
}

static int read_bookmarks(const char *file, BookmarkList *list)
{
    FILE *in = fopen(file, "r");
    if (!in)
        return errno == ENOENT ? 0 : -1;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t len;
    int error = 0;
    while ((len = getline(&line, &capacity, in)) >= 0) {
        if (len && line[len-1] == '\n')
            line[--len] = '\0';
        if (!len)
            continue;
        if (*line != '/' || memchr(line, '\0', len)) {
            error = EINVAL;
            break;
        }
        trim_path(line);
        list->paths = NEditRealloc(list->paths, (list->count+1) * sizeof(char *));
        list->paths[list->count++] = NEditStrdup(line);
    }
    if (!error && (ferror(in) || !feof(in)))
        error = errno ? errno : EIO;
    free(line);
    fclose(in);
    if (error) {
        free_bookmarks(list);
        errno = error;
        return -1;
    }
    return 0;
}

/* Lock a stable sibling while re-reading and replacing the file. Two
 * editors opened at different times must not overwrite each other's edits. */
static int update_bookmarks(const char *path, Boolean add)
{
    if (path[0] != '/' || strchr(path, '\n'))
        return EINVAL;
    const char *home = GetRCFileName(XNEDIT_HOME);
    if (!home)
        return EIO;
    char *lockfile = ConcatPath(home, ".places.lock");
    char *file = ConcatPath(home, "places");
    char *temp = ConcatPath(home, ".places.XXXXXX");
    BookmarkList list = {0};
    struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    int error = 0;
    int fd = open(lockfile, O_RDWR | O_CREAT, 0600);
    if (fd < 0 || fcntl(fd, F_SETLK, &lock) < 0 || read_bookmarks(file, &list) < 0) {
        error = errno;
        goto done;
    }
    int tmp = mkstemp(temp);
    if (tmp < 0) {
        error = errno;
        goto done;
    }
    FILE *out = fdopen(tmp, "w");
    if (!out) {
        error = errno;
        close(tmp);
    } else {
        Boolean found = False;
        for (int i = 0; i < list.count; i++) {
            if (!strcmp(path, list.paths[i])) {
                if (!add || found)
                    continue;
                found = True;
            }
            if (fprintf(out, "%s\n", list.paths[i]) < 0) {
                error = errno ? errno : EIO;
                break;
            }
        }
        if (!error && add && !found && fprintf(out, "%s\n", path) < 0)
            error = errno ? errno : EIO;
        if (fclose(out) && !error)
            error = errno;
    }
    if (!error && rename(temp, file))
        error = errno;
    if (error)
        unlink(temp);
done:
    if (fd >= 0)
        close(fd);
    free_bookmarks(&list);
    NEditFree(file);
    NEditFree(temp);
    NEditFree(lockfile);
    return error;
}

static void populate_places(FileDialogData *data)
{
    BookmarkList list = {0};
    const char *configDir = GetRCFileName(XNEDIT_HOME);
    if (configDir) {
        char *file = ConcatPath(configDir, "places");
        if (read_bookmarks(file, &list) < 0)
            fprintf(stderr, "XNEdit: cannot read %s: %s\n", file, strerror(errno));
        NEditFree(file);
    }
    Widget w = data->places->shortcuts;
    PlacesStyle *style = &data->places->style;
    XtVaSetValues(w, XmNlayoutFrozen, True, XmNblankBackground, style->background, NULL);
    free_places(data);
    data->places->bookmarks = NEditCalloc(2 + XtNumber(placeFolders) + list.count, sizeof(char *));
    const char *home = GetHomeDir();
    add_place(data, "Home", NEditStrdup(home));
    for (size_t i = 0; i < XtNumber(placeFolders); i++) {
        char *path = ConcatPath(home, placeFolders[i]);
        struct stat st;
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
            add_place(data, placeFolders[i], path);
        else
            NEditFree(path);
    }
    add_place(data, "File System", NEditStrdup("/"));
    data->places->fixedPlaces = data->places->placeCount;
    for (int i = 0; i < list.count; i++) {
        char *path = list.paths[i];
        Boolean builtin = False;
        for (int j = 0; j < data->places->fixedPlaces; j++)
            if (!strcmp(path, data->places->bookmarks[j]))
                builtin = True;
        if (!builtin)
            add_place(data, FileName(path), NEditStrdup(path));
    }
    free_bookmarks(&list);
    XtVaSetValues(w, XmNrowType, XmCONTENT, XmNcellAlignment, XmALIGNMENT_LEFT,
            XmNcellRenderTable, style->normal,
            XmNcellBackground, style->background, XmNcellForeground, style->foreground,
            XmNcellTopBorderType, XmBORDER_NONE, XmNcellBottomBorderType, XmBORDER_NONE,
            XmNcellLeftBorderType, XmBORDER_NONE, XmNcellRightBorderType, XmBORDER_NONE,
            XmNcellMarginTop, 2, XmNcellMarginBottom, 2, XmNcellMarginLeft, 3, NULL);
    /* Separate the two groups without adding a selectable spacer row. */
    if (data->places->placeCount > data->places->fixedPlaces)
        XtVaSetValues(w, XmNrowType, XmCONTENT, XmNrow, data->places->fixedPlaces - 1,
                XmNcellBottomBorderType, XmBORDER_LINE,
                XmNcellBottomBorderColor, edgeColor, XmNcellMarginBottom, 5, NULL);
    shortcut_resize(w, data, NULL);
    XtVaSetValues(w, XmNlayoutFrozen, False, NULL);
    select_place(data);
}

/* Only change the shortcut list. Never create or remove a directory. */
static void edit_place(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    Boolean add = w == data->places->addPlace;
    const char *target = add ? bookmark_target(data) : data->currentPath;
    int index = place_index(data, target);
    if (!target || (add ? index >= 0 : index < data->places->fixedPlaces))
        return;
    char *path = NEditStrdup(target);
    trim_path(path);
    int error = update_bookmarks(path, add);
    NEditFree(path);
    if (error) {
        DialogF(DF_ERR, data->shell, 1, "Places",
                "Could not update the places file: %s", "OK", strerror(error));
        return;
    }
    populate_places(data);
}

static void apply_theme(FileDialogData *data, Boolean places);

static void setup_sidebar(FileDialogData *data)
{
    Boolean places = data->selectedview == VIEW_PLACES;
    Widget scroller = XtParent(data->dirlist);
    apply_theme(data, places);
    if (places) {
        if (!data->places->style.normal)
            init_places_style(data);
        XtUnmanageChild(scroller);
        XtUnmanageChild(data->places->dirLabel);
        XtUnmanageChild(data->places->fileLabel);
        XtVaSetValues(data->places->divider, XmNleftOffset,
                sidebar_width(data, data->places->sidebarWidth), NULL);
        XtManageChild(data->places->divider);
        XtVaSetValues(data->gridcontainer, XmNleftWidget, data->places->divider,
                XmNleftOffset, 0, XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 0, NULL);
        XtManageChild(data->places->shortcuts);
        XtManageChild(data->places->addPlace);
        XtManageChild(data->places->removePlace);
        populate_places(data);
    } else {
        XtUnmanageChild(data->places->shortcuts);
        XtUnmanageChild(data->places->divider);
        XtUnmanageChild(data->places->addPlace);
        XtUnmanageChild(data->places->removePlace);
        XtManageChild(data->places->dirLabel);
        XtManageChild(data->places->fileLabel);
        XtManageChild(scroller);
        XtVaSetValues(data->gridcontainer, XmNleftWidget, data->dirlist,
                XmNleftOffset, WIDGET_SPACING, XmNtopAttachment, XmATTACH_WIDGET,
                XmNtopWidget, data->places->dirLabel, XmNtopOffset, WIDGET_SPACING, NULL);
    }
    if (data->places->style.normal) {
        XtVaSetValues(data->grid, XmNblankBackground,
                places ? data->places->style.background : data->places->style.originalBlank,
                XmNhighlightThickness, places ? 0 : data->places->style.originalHighlightThickness,
                XmNselectBackground, places ? data->places->style.selection : data->places->style.originalSelectBg,
                XmNselectForeground, places ? WhitePixelOfScreen(XtScreen(data->grid))
                                            : data->places->style.originalSelectFg,
                XmNrowType, XmHEADING, XmNrow, 0,
                XmNrowSizePolicy, places ? XmCONSTANT : XmVARIABLE,
                XmNrowHeight, places ? 29 : 1, NULL);
        XtVaSetValues(data->places->shortcuts, XmNrowType, XmHEADING, XmNrow, 0,
                XmNrowSizePolicy, XmCONSTANT, XmNrowHeight, 29, NULL);
    }
}
/* Keep a bounded history for this editor process. */
static void remember_pattern(const char *pattern)
{
    if (!pattern || !*pattern || !strcmp(pattern, "*"))
        return;
    size_t i = 0;
    while (i < XtNumber(recentPatterns) && recentPatterns[i] &&
            strcmp(pattern, recentPatterns[i]))
        i++;
    if (i == XtNumber(recentPatterns))
        i--;
    NEditFree(recentPatterns[i]);
    memmove(recentPatterns + 1, recentPatterns, i * sizeof(char *));
    recentPatterns[0] = NEditStrdup(pattern);
}

static void apply_pattern(Widget w, FileDialogData *data, XtPointer c)
{
    char *pattern = XNETextGetString(data->filter);
    remember_pattern(pattern);
    /* Explicit Filter also picks up files created since the dialog opened. */
    FileDialogUpdateDir(data, data->currentPath);
    /* Folders remain available for navigation, but can fill the viewport. */
    if (pattern && *pattern && strcmp(pattern, "*")) {
        int firstFile = 0;
        for (int i = 0; i < data->dircount; i++)
            if (!data->dirs[i].isHidden)
                firstFile++;
        for (int i = 0; i < data->filecount; i++) {
            if (!data->files[i].isHidden) {
                if (!XmLGridRowIsVisible(data->grid, firstFile))
                    XtVaSetValues(data->grid, XmNscrollRow, firstFile, NULL);
                break;
            }
        }
    }
    XtFree(pattern);
}

static void menu_colors(Widget w)
{
    XtVaSetValues(w, XmNbackground, panelColor,
            XmNforeground, BlackPixelOfScreen(XtScreen(w)),
            XmNtopShadowColor, WhitePixelOfScreen(XtScreen(w)),
            XmNbottomShadowColor, edgeColor, NULL);
}

static void apply_places_colors(FileDialogData *data)
{
    ThemeEntry **head = &data->places->theme;
    Widget form = data->places->form;
    decorate_dialog(head, form);
    panel_background(head, data->listform);
    decorate_dialog(head, data->places->divider);
    panel_background(head, data->pathBar->widget);
    mark_sliders(head, data->grid);
    mark_sliders(head, data->places->shortcuts);

    Widget fields[] = {data->filter, data->name, data->pathBar->textfield};
    for (size_t i = 0; i < XtNumber(fields); i++) {
        Widget w = fields[i];
        if (!w)
            continue;
        ThemeEntry *entry = save_theme(head, w);
        save_edges(entry);
        SAVE_RESOURCE(entry, XmNshadowThickness, Dimension);
        SAVE_RESOURCE(entry, XmNforeground, Pixel);
        SAVE_RESOURCE(entry, XmNbackground, Pixel);
        SAVE_RESOURCE(entry, XmNhighlightColor, Pixel);
        XtVaSetValues(w, XmNtopShadowColor, bevelColor,
                XmNbottomShadowColor, edgeColor, XmNshadowThickness, 1,
                XmNbackground, WhitePixelOfScreen(XtScreen(form)),
                XmNforeground, BlackPixelOfScreen(XtScreen(form)),
                XmNhighlightColor, highlightColor, NULL);
    }

    Widget gadget = XmOptionButtonGadget(data->places->view);
    Widget menus[] = {data->places->menu, data->places->listItem, data->places->detailItem,
                      data->places->placesItem, data->places->view, gadget};
    for (size_t i = 0; i < XtNumber(menus); i++) {
        Widget w = menus[i];
        ThemeEntry *entry = save_theme(head, w);
        SAVE_RESOURCE(entry, XmNbackground, Pixel);
        SAVE_RESOURCE(entry, XmNforeground, Pixel);
        save_edges(entry);
        if (w == gadget) {
            SAVE_RESOURCE(entry, XmNshadowThickness, Dimension);
            XtVaSetValues(w, XmNshadowThickness, 1, NULL);
        }
        menu_colors(w);
    }

    ThemeEntry *entry = save_theme(head, data->places->newFolder);
    save_edges(entry);
    SAVE_RESOURCE(entry, XmNbackgroundPixmap, Pixmap);
    SAVE_RESOURCE(entry, XmNbackground, Pixel);
    SAVE_RESOURCE(entry, XmNforeground, Pixel);
    SAVE_RESOURCE(entry, XmNhighlightThickness, Dimension);
    SAVE_RESOURCE(entry, XmNhighlightColor, Pixel);
    SAVE_RESOURCE(entry, XmNshadowThickness, Dimension);
    SAVE_RESOURCE(entry, XmNborderWidth, Dimension);
    SAVE_RESOURCE(entry, XmNdefaultButtonShadowThickness, Dimension);
    shade_button(data->places->newFolder);

    entry = save_theme(head, data->places->pathFrame);
    SAVE_RESOURCE(entry, XmNshadowThickness, Dimension);
    XtVaSetValues(data->places->pathFrame, XmNshadowThickness, 0, NULL);

    Widget grid = data->grid;
    entry = save_theme(head, grid);
    save_edges(entry);
    SAVE_RESOURCE(entry, XmNshadowThickness, Dimension);
    SAVE_RESOURCE(entry, XmNautoSelect, Boolean);
    SAVE_RESOURCE(entry, XmNglobalPixmapWidth, Dimension);
    SAVE_RESOURCE(entry, XmNglobalPixmapHeight, Dimension);
    SAVE_RESOURCE(entry, XmNiconSpacing, Dimension);
    XtVaSetValues(grid, XmNshadowThickness, 1, XmNtopShadowColor, edgeColor,
            XmNbottomShadowColor, edgeColor, XmNautoSelect, False,
            XmNglobalPixmapWidth, 20, XmNglobalPixmapHeight, 19, XmNiconSpacing, 4, NULL);
    XtVaSetValues(data->places->shortcuts, XmNshadowThickness, 1, XmNtopShadowColor, edgeColor,
            XmNbottomShadowColor, edgeColor, NULL);
}
#undef SAVE_RESOURCE

/* Only cross the theme boundary when entering or leaving Places.
 * Keep the same shell, current directory, save name and encoding controls. */
static void apply_theme(FileDialogData *data, Boolean places)
{
    Boolean initial = !data->places->themeInitialized;
    data->places->themeInitialized = True;
    if (!initial && places == data->pathBar->places)
        return;
    data->pathBar->places = places;
    if (data->ioFilterLabel) {
        XmString label = XmStringCreateSimple(places ? "I/O Filter" : "Filter");
        XtVaSetValues(data->ioFilterLabel, XmNlabelString, label, NULL);
        XmStringFree(label);
    }
    Widget form = data->places->form;
    Widget field = places ? data->places->placesField : data->places->nativeField;
    if (data->filter != field) {
        char *text = XNETextGetString(data->filter);
        XNETextSetString(field, text ? text : "");
        XtFree(text);
        data->filter = field;
    }
    XmToggleButtonSetState(places ? data->places->placesHidden : data->places->nativeHidden,
            data->showHidden, False);
    if (!places && data->places->theme) {
        XtRemoveEventHandler(data->places->newFolder, EnterWindowMask | LeaveWindowMask,
                False, shade_hover, NULL);
        restore_theme(&data->places->theme, True);
    }

    Widget native[] = {data->places->nativeLabel, data->places->nativeForm, data->places->nativeOK,
                       data->places->nativeCancel};
    Widget enhanced[] = {data->places->filterForm, data->places->placesOK, data->places->placesCancel};
    if (places) {
        XtUnmanageChildren(native, XtNumber(native));
        XtManageChildren(enhanced, XtNumber(enhanced));
    } else {
        XtUnmanageChildren(enhanced, XtNumber(enhanced));
        XtManageChildren(native, XtNumber(native));
    }
    data->okBtn = places ? data->places->placesOK : data->places->nativeOK;
    XtVaSetValues(form, XmNdefaultButton, places ? NULL : data->places->nativeOK,
            XmNcancelButton, places ? data->places->placesCancel : data->places->nativeCancel, NULL);
    XtVaSetValues(data->places->separator, XmNbottomWidget, data->okBtn,
            XmNleftAttachment, places ? XmATTACH_NONE : XmATTACH_FORM, NULL);
    XtVaSetValues(data->listform,
            XmNtopWidget, places ? data->places->pathFrame : data->places->nativeForm,
            XmNbottomWidget, places ? data->places->filterForm : data->places->options, NULL);
    if (places) {
        /* The native default button adds a reserved frame to all buttons. */
        XtVaSetValues(data->places->placesOK, XmNdefaultButtonShadowThickness, 0, NULL);
        XtVaSetValues(data->places->placesCancel, XmNdefaultButtonShadowThickness, 0, NULL);
        XtVaSetValues(data->places->placesOK, XmNwidth, 85, XmNheight, 32, NULL);
        XtVaSetValues(data->places->placesCancel, XmNwidth, 85, XmNheight, 32, NULL);
        apply_places_colors(data);
    }
    if (!initial) {
        XtVaSetValues(data->places->placesItem, XmNmarginWidth, places ? data->places->placesMargin : 0, NULL);
        /* A parent breadcrumb can be selected with descendants still
         * visible. Rebuild the same trail without invoking navigation. */
        PathBar *bar = data->pathBar;
        if (bar->path) {
            int selected = bar->selection;
            char *trail = NEditStrdup(bar->path);
            PathBarSetPath(bar, trail);
            NEditFree(trail);
            if (selected >= 0 && selected < bar->numSegments && selected != bar->selection) {
                XmToggleButtonSetState(bar->pathSegments[bar->selection], False, False);
                bar->selection = selected;
                XmToggleButtonSetState(bar->pathSegments[selected], True, False);
                if (data->currentPath)
                    XNETextSetString(bar->textfield, data->currentPath);
            }
        }
    }
}

static void choose_pattern(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    char *pattern = NULL;
    XtVaGetValues(w, XmNuserData, &pattern, NULL);
    if (pattern) {
        XNETextSetString(data->filter, pattern);
        XNETextSetInsertionPosition(data->filter, XNETextGetLastPosition(data->filter));
        apply_pattern(w, data, call);
    }
}

static void show_patterns(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    if (recentPatterns[0])
        XtManageChild(data->places->recentTitle);
    for (size_t i = 0; i < XtNumber(recentPatterns); i++) {
        Widget item = data->places->recentItems[i];
        if (!recentPatterns[i]) {
            XtUnmanageChild(item);
            continue;
        }
        XmString label = XmStringCreateLocalized(recentPatterns[i]);
        XtVaSetValues(item, XmNlabelString, label, XmNuserData, recentPatterns[i], NULL);
        XmStringFree(label);
        XtManageChild(item);
    }
}

static Widget pattern_menu(Widget parent, FileDialogData *data)
{
    Widget bar = XmCreateMenuBar(parent, "patterns", NULL, 0);
    XtVaSetValues(bar, XmNmarginWidth, 0, XmNmarginHeight, 0,
            XmNshadowThickness, 1, XmNtopAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_FORM, NULL);
    menu_colors(bar);
    Widget menu = XmCreatePulldownMenu(bar, "patternMenu", NULL, 0);
    menu_colors(menu);
    Widget cascade = XtVaCreateManagedWidget("Patterns", xmCascadeButtonWidgetClass,
            bar, XmNsubMenuId, menu, XmNshadowThickness, 1, NULL);
    menu_colors(cascade);
    XtAddCallback(cascade, XmNcascadingCallback, show_patterns, data);
    data->places->recentTitle = XmCreateLabel(menu, "Recent", NULL, 0);
    menu_colors(data->places->recentTitle);
    for (size_t i = 0; i < XtNumber(recentPatterns); i++) {
        Widget item = XmCreatePushButton(menu, "recentPattern", NULL, 0);
        menu_colors(item);
        data->places->recentItems[i] = item;
        XtAddCallback(item, XmNactivateCallback, choose_pattern, data);
    }
    Widget title = XtVaCreateManagedWidget("Common", xmLabelWidgetClass, menu, NULL);
    menu_colors(title);
    for (size_t i = 0; i < XtNumber(commonPatterns); i++) {
        XmString label = XmStringCreateLocalized((char *)commonPatterns[i]);
        Widget item = XtVaCreateManagedWidget("pattern", xmPushButtonWidgetClass,
                menu, XmNlabelString, label, XmNuserData, commonPatterns[i], NULL);
        XmStringFree(label);
        menu_colors(item);
        XtAddCallback(item, XmNactivateCallback, choose_pattern, data);
    }
    return bar;
}

Widget PlacesMenu(FileDialogData *data, Widget menu, Widget list, Widget detail,
        int initialView, XtCallbackProc select)
{
    data->places = NEditCalloc(1, sizeof(struct PlacesView));
    data->places->menu = menu;
    data->places->listItem = list;
    data->places->detailItem = detail;
    XtVaSetValues(menu, XmNadjustMargin, False, NULL);
    XmString label = XmStringCreateLocalized("Places");
    XtVaGetValues(detail, XmNmarginWidth, &data->places->placesMargin, NULL);
    data->places->placesItem = XtVaCreateManagedWidget("menuitem", xmPushButtonWidgetClass,
            menu, XmNlabelString, label, XmNmarginWidth,
            initialView == VIEW_PLACES ? data->places->placesMargin : 0, NULL);
    XmStringFree(label);
    XtAddCallback(data->places->placesItem, XmNactivateCallback, select, data);
    return initialView == VIEW_PLACES ? data->places->placesItem :
           initialView == 2 ? detail : list;
}

void PlacesActions(FileDialogData *data, Widget form, Widget cancel,
        XtCallbackProc acceptCB, XtCallbackProc cancelCB)
{
    data->places->form = form;
    XmString str;
    panelColor = dialog_color(form, "#ebe9e5", form->core.background_pixel);
    edgeColor = dialog_color(form, "#ccc8bf", form->core.background_pixel);
    bevelColor = dialog_color(form, "#e5e4df", panelColor);
    highlightColor = dialog_color(form, "#617f9e", BlackPixelOfScreen(XtScreen(form)));
    load_places_art(form);
    data->places->nativeOK = data->okBtn;
    data->places->nativeCancel = cancel;
    data->places->placesOK = XtVaCreateWidget("filedialog_open", xmPushButtonWidgetClass, form,
            XmNbottomAttachment, XmATTACH_FORM, XmNbottomOffset, WINDOW_SPACING,
            XmNrightAttachment, XmATTACH_FORM, XmNrightOffset, WINDOW_SPACING,
            XmNwidth, 85, XmNheight, 32, XmNrecomputeSize, False, NULL);
    str = XmStringCreateLocalized(data->type == FILEDIALOG_OPEN ? "Open" : "Save");
    XtVaSetValues(data->places->placesOK, XmNlabelString, str, NULL);
    XmStringFree(str);
    str = XmStringCreateLocalized("Cancel");
    data->places->placesCancel = XtVaCreateWidget("filedialog_cancel", xmPushButtonWidgetClass, form,
            XmNlabelString, str, XmNbottomAttachment, XmATTACH_FORM,
            XmNbottomOffset, WINDOW_SPACING, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, data->places->placesOK, XmNrightOffset, WIDGET_SPACING,
            XmNwidth, 85, XmNheight, 32, XmNrecomputeSize, False, NULL);
    XmStringFree(str);
    shade_button(data->places->placesOK);
    shade_button(data->places->placesCancel);
    XtAddCallback(data->places->placesOK, XmNactivateCallback, acceptCB, data);
    XtAddCallback(data->places->placesCancel, XmNactivateCallback, cancelCB, data);
}

void PlacesFilter(FileDialogData *data, Widget label, Widget row, Widget hidden,
        Widget options, XtCallbackProc hiddenCB)
{
    data->places->nativeLabel = label;
    data->places->nativeForm = row;
    data->places->nativeHidden = hidden;
    data->places->nativeField = data->filter;
    data->places->options = options;
    Widget form = data->places->form;
    Arg args[8];
    int n;
    XmString str;
    /* One compact row below the listing. */
    Widget filterform = XtVaCreateWidget("filterform", xmFormWidgetClass, form,
            XmNbottomAttachment, XmATTACH_WIDGET, XmNbottomWidget, options,
            XmNbottomOffset, WIDGET_SPACING, XmNleftAttachment, XmATTACH_FORM,
            XmNleftOffset, WINDOW_SPACING, XmNrightAttachment, XmATTACH_FORM,
            XmNrightOffset, WINDOW_SPACING, NULL);
    data->places->addPlace = XtVaCreateWidget("+", xmPushButtonWidgetClass, filterform,
            XmNleftAttachment, XmATTACH_FORM, XmNtopAttachment, XmATTACH_FORM,
            XmNwidth, 32, XmNheight, 32, XmNrecomputeSize, False, NULL);
    data->places->removePlace = XtVaCreateWidget("-", xmPushButtonWidgetClass, filterform,
            XmNleftAttachment, XmATTACH_WIDGET, XmNleftWidget, data->places->addPlace,
            XmNleftOffset, 4, XmNtopAttachment, XmATTACH_FORM,
            XmNwidth, 32, XmNheight, 32, XmNrecomputeSize, False, NULL);
    if (plusIcon.image)
        XtVaSetValues(data->places->addPlace, XmNlabelType, XmPIXMAP, XmNlabelPixmap, plusIcon.image, NULL);
    if (minusIcon.image)
        XtVaSetValues(data->places->removePlace, XmNlabelType, XmPIXMAP, XmNlabelPixmap, minusIcon.image, NULL);
    shade_button(data->places->addPlace);
    shade_button(data->places->removePlace);
    XtAddCallback(data->places->addPlace, XmNactivateCallback, edit_place, data);
    XtAddCallback(data->places->removePlace, XmNactivateCallback, edit_place, data);

    /* Keep visual order and keyboard traversal in sync. The entry stretches
     * between the label on the left and the two actions on the right. */
    str = XmStringCreateLocalized("Filter");
    Widget patternLabel = XtVaCreateManagedWidget("patternLabel", xmLabelWidgetClass,
            filterform, XmNlabelString, str, XmNtopAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_FORM, XmNleftAttachment, XmATTACH_FORM,
            XmNleftOffset, 84, NULL);
    n = 0;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_WIDGET); n++;

    XtSetArg(args[n], XmNleftWidget, patternLabel); n++;
    XtSetArg(args[n], XmNleftOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNhighlightThickness, 1); n++;
    data->places->placesField = XNECreateText(filterform, "filedialog_filter_textfield", args, n);
    XmStringFree(str);
    Widget filterButton = pattern_menu(filterform, data);

    str = XmStringCreateLocalized("show hidden");
    Widget showHidden = XtVaCreateManagedWidget("showHidden", xmToggleButtonWidgetClass,
            filterform, XmNlabelString, str, XmNtopAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_FORM,
            XmNset, data->showHidden, NULL);
    XmStringFree(str);
    XtAddCallback(showHidden, XmNvalueChangedCallback,
            hiddenCB, data);
    XtVaSetValues(filterButton, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, showHidden, XmNrightOffset, WIDGET_SPACING, NULL);
    XtVaSetValues(data->places->placesField, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, filterButton, XmNrightOffset, WIDGET_SPACING, NULL);
    XtManageChild(filterButton);
    XtManageChild(data->places->placesField);
    XtAddCallback(data->places->placesField, XmNactivateCallback, (XtCallbackProc)apply_pattern, data);
    data->places->placesHidden = showHidden;
    data->places->filterForm = filterform;
}

void PlacesSize(Widget form, int type, int *width, int *height)
{
    int maxWidth = WidthOfScreen(XtScreen(form)) - 64;
    int maxHeight = HeightOfScreen(XtScreen(form)) -
            (type == FILEDIALOG_SAVE ? 400 : 280);
    *width = MAX(400, MIN(maxWidth, 800));
    *height = MAX(160, MIN(maxHeight, 550));
}

void PlacesAttach(FileDialogData *data, Widget view, Widget newFolder,
        Widget separator, Widget pathFrame, Widget dirLabel, Widget fileLabel)
{
    data->places->view = view;
    data->places->newFolder = newFolder;
    data->places->separator = separator;
    data->places->pathFrame = pathFrame;
    data->places->dirLabel = dirLabel;
    data->places->fileLabel = fileLabel;
    data->places->sidebarWidth = 150;
    data->places->divider = XtVaCreateWidget("placesDivider", xmSeparatorWidgetClass,
            data->listform, XmNorientation, XmVERTICAL,
            XmNseparatorType, XmSHADOW_ETCHED_IN,
            XmNwidth, DIVIDER_WIDTH, XmNleftAttachment, XmATTACH_FORM,
            XmNtopAttachment, XmATTACH_FORM, XmNbottomAttachment, XmATTACH_FORM,
            NULL);
    XtAddEventHandler(data->places->divider, ButtonPressMask | Button1MotionMask |
            EnterWindowMask, False, sidebar_event, data);
    XtAddEventHandler(data->listform, StructureNotifyMask, False, sidebar_event, data);

    XtAddCallback(data->grid, XmNresizeCallback, grid_resized, data);
    data->places->shortcuts = XtVaCreateWidget("shortcuts", xmlGridWidgetClass, data->listform,
            XmNtopAttachment, XmATTACH_FORM, XmNbottomAttachment, XmATTACH_FORM,
            XmNleftAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, data->places->divider, XmNcolumns, 1, XmNheadingRows, 1,
            XmNsimpleHeadings, "Places", XmNhorizontalSizePolicy, XmCONSTANT,
            XmNautoSelect, False, XmNsingleClickActivation, True, XmNiconSpacing, 4,
            NULL);
    XtAddCallback(data->places->shortcuts, XmNactivateCallback, shortcut_activate, data);
    XtAddCallback(data->places->shortcuts, XmNresizeCallback, shortcut_resize, data);
    XtAddCallback(data->places->shortcuts, XmNcellDrawCallback, draw_heading, data);
    XtAddCallback(data->grid, XmNcellDrawCallback, draw_heading, data);
    setup_sidebar(data);
}

void PlacesSwitch(FileDialogData *data, Widget item)
{
    if (item == data->places->placesItem)
        data->selectedview = VIEW_PLACES;
    if (data->selectedview != VIEW_PLACES)
        free_places(data);
    setup_sidebar(data);
}

void PlacesDestroy(FileDialogData *data)
{
    /* Xt can defer destruction until the outer event dispatch returns.
     * Pending exposes must not use the render tables or stack-local data
     * after FileDialog returns. Detach before deleting any rows. */
    XtRemoveCallback(data->grid, XmNcellDrawCallback, draw_heading, data);
    XtRemoveCallback(data->places->shortcuts, XmNcellDrawCallback, draw_heading, data);
    XtRemoveCallback(data->grid, XmNresizeCallback, grid_resized, data);
    XtRemoveCallback(data->places->shortcuts, XmNresizeCallback, shortcut_resize, data);
    XtRemoveEventHandler(data->listform, StructureNotifyMask, False, sidebar_event, data);
    XtRemoveEventHandler(data->places->divider, ButtonPressMask | Button1MotionMask |
            EnterWindowMask, False, sidebar_event, data);
    free_places(data);
    free_places_style(data);
    restore_theme(&data->places->theme, False);
    NEditFree(data->places);
}

void PlacesBeginRows(FileDialogData *data, int count)
{
    select_place(data);
    int visibleDirs = 0;
    for (int i = 0; i < data->dircount; i++)
        if (data->showHidden || FileName(data->dirs[i].path)[0] != '.')
            visibleDirs++;
    XtVaSetValues(data->grid, XmNlayoutFrozen, True, NULL);
    XmLGridAddRows(data->grid, XmCONTENT, 0, count);
    style_places_rows(data, count, visibleDirs);
}

void PlacesEndRows(FileDialogData *data)
{
    Widget grid = data->grid;
    XtVaSetValues(grid, XmNlayoutFrozen, False, NULL);
    int size = column_pixels(grid, 1);
    int metadata = size + column_pixels(grid, 2);
    if (!data->places->metadataWidth && metadata > 0) {
        data->places->metadataWidth = metadata;
        data->places->sizeFraction = (double)size / metadata;
    }
    fit_places_columns(data, -1);
}

Boolean PlacesHasFolderIcon(void)
{
    return folderIcon.image != None;
}

void PlacesSelection(FileDialogData *data)
{
    update_add_place(data);
}

Boolean PlacesActivate(FileDialogData *data, int row)
{
    FileElm *entry = row >= 0 ? FileDialogGridEntry(data, row) : NULL;
    if (!entry)
        return True; /* Ignore activation of an empty row. */
    if (!entry->isDirectory)
        return False;
    visit_folder(data, entry->path);
    return True;
}

void PlacesSearch(FileDialogData *data)
{
    Widget w = data->grid;
    /* Match the visible rows, including directories and excluding filtered files. */
    int dirs = data->dircount;
    int row = 0;
    int selected = XmLGridGetSelectedRow(w);
    int match = -1;
    for (int i = 0; i < dirs + data->filecount; i++) {
        FileElm *entry = i < dirs ? &data->dirs[i] : &data->files[i-dirs];
        if (entry->isHidden)
            continue;
        if (!strncmp(FileName(entry->path), data->searchBuf, data->searchBufPos)) {
            if (match == -1)
                match = row;
            if (row > selected) {
                match = row;
                break;
            }
        }
        row++;
    }

    if(match > -1) {
        XmLGridSelectRow(w, match, True);
        XmLGridFocusAndShowRow(w, match+1);
    } else {
        XBell(XtDisplay(w), 0);
    }
}

#endif /* FSB_ENABLE_PLACES */
