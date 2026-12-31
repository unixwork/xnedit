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

#ifndef XNEDIT_FILEDIALOG_INTERNAL_H
#define XNEDIT_FILEDIALOG_INTERNAL_H

/* Private dialog model shared with the optional Places view. */
#include "filedialog.h"
#include <stdint.h>
#include <time.h>
#include "../source/filter.h"

#define WIDGET_SPACING 5
#define WINDOW_SPACING 8
typedef struct FileDialogData FileDialogData;
typedef void(*updatedir_callback)(void*,char*);

typedef struct PathBar {
    Widget widget;
    Widget textfield;

    Widget focus_widget;

    Widget left;
    Widget right;
    Dimension lw;
    Dimension rw;

    int shift;

    Widget *pathSegments;
    size_t numSegments;
    size_t segmentAlloc;

    char *path;
    int selection;
    Boolean input;
#ifdef FSB_ENABLE_PLACES
    Boolean layingOut, places;
#endif

    int focus;

    updatedir_callback updateDir;
    void *updateDirData;
} PathBar;

void PathBarSetPath(PathBar *bar, char *path);
typedef struct FileElm FileElm;
struct FileElm {
    char *path;
    uint64_t size;
    time_t lastModified;
    Boolean isDirectory;
    Boolean isHidden;
};

#define SEARCHBUF_SIZE 128
struct FileDialogData {
    Widget shell;

    char *file_path;

    Widget path;
    PathBar *pathBar;
    Widget filter;

    int selectedview;

    // dir/file list view
    Widget listform;
    Widget dirlist;
    Widget filelist;
    Widget filelistcontainer;

    // detail view
    Widget grid;
    Widget gridcontainer;

    Widget okBtn;
    Widget name;
    Widget wrap;
    Widget unixFormat;
    Widget dosFormat;
    Widget macFormat;
    Widget encoding;
    Widget iofilter;
    Widget bom;
    Widget xattr;

    Widget keyEHWidget;
    Time lastKeyEvent;
    char searchBuf[SEARCHBUF_SIZE];
    int searchBufPos;

    FileElm *dirs;
    FileElm *files;
    int dircount;
    int filecount;
    int maxnamelen;

    int gridRealized;

    char *currentPath;
    char *selectedPath;
    int selIsDir;
    int showHidden;

    IOFilter **filters;
    size_t nfilters;
    IOFilter *selected_filter;

    int type;

    int end;
    int status;
#ifdef FSB_ENABLE_PLACES
    Widget ioFilterLabel;
    struct PlacesView *places;
#endif
};

#endif
