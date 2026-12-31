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

#ifndef XNEDIT_FILEDIALOG_PLACES_H
#define XNEDIT_FILEDIALOG_PLACES_H

#include "filedialog_internal.h"

#ifdef FSB_ENABLE_PLACES
enum { VIEW_PLACES = 3 };

/* The dialog owns the files and the native widgets. Places owns the
 * sidebar, alternative controls, and saved resources for shared widgets. */
Widget PlacesMenu(FileDialogData *data, Widget menu, Widget list, Widget detail,
        int initialView, XtCallbackProc select);
void PlacesActions(FileDialogData *data, Widget form, Widget cancel,
        XtCallbackProc acceptCB, XtCallbackProc cancelCB);
void PlacesFilter(FileDialogData *data, Widget label, Widget row, Widget hidden,
        Widget options, XtCallbackProc hiddenCB);
void PlacesSize(Widget form, int type, int *width, int *height);
void PlacesAttach(FileDialogData *data, Widget view, Widget newFolder,
        Widget separator, Widget pathFrame, Widget dirLabel, Widget fileLabel);
void PlacesSwitch(FileDialogData *data, Widget item);
void PlacesDestroy(FileDialogData *data);
void PlacesResizePath(Widget w, PathBar *bar);
void PlacesStylePath(PathBar *bar, const char *path);
void PlacesBeginRows(FileDialogData *data, int count);
void PlacesEndRows(FileDialogData *data);
Boolean PlacesHasFolderIcon(void);
void PlacesSelection(FileDialogData *data);
Boolean PlacesActivate(FileDialogData *data, int row);
void PlacesSearch(FileDialogData *data);

/* Calls back into the shared dialog for directory reads and row lookup. */
void FileDialogUpdateDir(FileDialogData *data, char *path);
FileElm *FileDialogGridEntry(FileDialogData *data, int row);
#endif
#endif
