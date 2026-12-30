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

#include "filedialog.h"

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

#include"../Microline/XmL/Grid.h"

#include <X11/Xresource.h>
#include <X11/keysym.h>
#include <X11/cursorfont.h>


/* nedit utils */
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

#define WIDGET_SPACING 5
#define WINDOW_SPACING 8

#define BUTTON_EXTRA_SPACE 4

#define DATE_FORMAT_SAME_YEAR  "%b %d %H:%M"
#define DATE_FORMAT_OTHER_YEAR "%b %d  %Y"

#define KB_SUFFIX "KiB"
#define MB_SUFFIX "MiB"
#define GB_SUFFIX "GiB"
#define TB_SUFFIX "TiB"

static int pixmaps_initialized = 0;
static int pixmaps_error = 0;

static Pixmap newFolderIcon16;
static Pixmap newFolderIcon24;
static Pixmap newFolderIcon32;

static XColor bgColor;

enum { VIEW_LIST = 1, VIEW_DETAIL, VIEW_PLACES };
static int LastView = -1;
static int ShowHidden = -1;
static char *LastFilter;
static char *recentPatterns[6];
static const char *const commonPatterns[] = {
    "*", "*.c", "*.h", "*.cpp", "*.py", "*.sh", "*.txt", "*.md"
};

typedef int(*FileCmpFunc)(const char *s1, const char *s2);

static FileCmpFunc FileCmp;

#define FSB_ENABLE_DETAIL

const char *newFolder16Data = "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377>>>\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377ZZZ\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\064\064\064\377\177\177\177\377\177\177\177\377\177"
  "\177\177\377www\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\000"
  "\000\000\377\363\267/\377\363\267/\377\000\000\000\377\064\064\064\377\064\064\064\377\343"
  "\343\343\377\064\064\064\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377"
  "ooo\377\000\000\000\377\363\267/\377\363\267/\377\000\000\000\377ooo\377^^^\377;;;\377"
  "\064\064\064\377ooo\377ooo\377ooo\377ooo\377ooo\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\000\000\000\377"
  "\000\000\000\377\061\061\061\377///\377---\377---\377---\377---\377\000\000\000\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\000\000\000\377\061\061\061\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\064\064\064\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377"
  "\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064"
  "\064\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377"
  "\363\267/\377\363\267/\377\000\000\000\377MMM\377MMM\377\064\064\064\377\064\064\064"
  "\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\363"
  "\267/\377\363\267/\377\000\000\000\377MMM\377MMM\377\064\064\064\377\064\064\064\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000"
  "\377\000\000\000\377\000\000\000\377MMM\377MMM\377\064\064\064\377\064\064\064\377MMM\377M"
  "MM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM"
  "\377MMM\377MMM\377\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\064"
  "\064\064\377\064\064\064\377MMM\377MMM\377MMM\377MMM\377KKK\377KKK\377KKK\377"
  "KKK\377KKK\377JJJ\377JJJ\377GGG\377GGG\377GGG\377\064\064\064\377ZZZ\377\064"
  "\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377ZZZ\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377";

const char *newFolder24Data = "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377EEE\377\064\064\064\377\064\064"
  "\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\065\065\065\377"
  "uuu\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\064"
  "\064\064\377eee\377\202\202\202\377\202\202\202\377\202\202\202\377\202\202"
  "\202\377xxx\377fff\377AAA\377uuu\377\354\354\354\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\000\000\000\377\363\267/\377\363\267"
  "/\377\363\267/\377\000\000\000\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\374\374\374\377\064\064\064\377[[[\377ttt\377ttt\377ttt\377ttt\377ttt\377"
  "rrr\377eee\377EEE\377\071\071\071\377\071\071\071\377\071\071\071\377\071\071\071\377"
  "\070\070\070\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377"
  "\070\070\070\377\064\064\064\377;;;\377\264\264\264\377\064\064\064\377XXX\377ooo"
  "\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377kkk\377hhh\377hhh\377hhh\377"
  "hhh\377hhh\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377"
  "hhh\377hhh\377SSS\377\070\070\070\377\064\064\064\377XXX\377ooo\377ooo\377ooo\377"
  "ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377\000\000\000\377\000\000\000\377\000\000\000\377"
  "\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064\064\377HHH\377VVV\377UUU\377UU"
  "U\377UUU\377UUU\377UUU\377UUU\377UUU\377UUU\377\000\000\000\377\363\267/\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377///\377///"
  "\377...\377...\377...\377...\377...\377...\377...\377...\377...\377\000\000\000"
  "\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377"
  "\000\000\000\377///\377@@@\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\363\267/"
  "\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\363\267/\377\000\000\000\377\064\064\064\377BBB\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\000\000\000\377"
  "\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064\064\377BBB\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377MMM\377MMM\377"
  "BBB\377\064\064\064\377\064\064\064\377BBB\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\363\267"
  "/\377\363\267/\377\363\267/\377\000\000\000\377MMM\377MMM\377BBB\377\064\064\064\377"
  "\064\064\064\377BBB\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM"
  "\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\363\267/\377\363\267/\377"
  "\363\267/\377\000\000\000\377MMM\377MMM\377BBB\377\064\064\064\377\064\064\064\377BB"
  "B\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377M"
  "MM\377MMM\377BBB\377\064\064\064\377\064\064\064\377BBB\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377BBB\377\064\064\064\377\064\064"
  "\064\377BBB\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377BBB\377\064\064\064\377\064\064\064\377BBB\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377BBB\377\064\064\064\377\064\064\064\377"
  "BBB\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "BBB\377\064\064\064\377\064\064\064\377BBB\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377BBB\377\064\064\064\377\064\064\064\377BBB\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377KKK\377KKK\377KKK\377KKK\377@@@\377"
  "\064\064\064\377\064\064\064\377BBB\377MMM\377MMM\377MMM\377MMM\377MMM\377KKK\377"
  "III\377III\377III\377III\377III\377III\377III\377GGG\377GGG\377GGG\377FF"
  "F\377FFF\377FFF\377FFF\377>>>\377\064\064\064\377EEE\377\064\064\064\377\064\064"
  "\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064"
  "\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377EEE\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377";

const char *newFolder32Data = "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377UUU\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377>>>\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\000\000\000\377\000\000\000\377\000\000\000\377\000"
  "\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377>>>"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377\000\000\000\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\064\064\064\377"
  "\064\064\064\377\204\204\204\377\204\204\204\377\204\204\204\377\204\204\204"
  "\377\204\204\204\377\204\204\204\377yyy\377ooo\377UUU\377\064\064\064\377>>"
  ">\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\000\000\000\377\000\000\000\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\064\064\064\377\064\064\064"
  "\377yyy\377yyy\377yyy\377yyy\377yyy\377yyy\377yyy\377yyy\377ooo\377UUU\377"
  "\064\064\064\377>>>\377>>>\377>>>\377>>>\377>>>\377\000\000\000\377\000\000\000\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377;;;\377"
  ";;;\377\064\064\064\377\064\064\064\377MMM\377\377\377\377\377\064\064\064\377\064"
  "\064\064\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377"
  "ooo\377UUU\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064"
  "\064\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\363\267"
  "/\377\000\000\000\377\000\000\000\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377MMM\377\064\064\064\377\064\064\064\377ooo\377ooo\377ooo\377o"
  "oo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo"
  "\377ooo\377ooo\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267"
  "/\377\363\267/\377\000\000\000\377\000\000\000\377ooo\377ooo\377ooo\377ooo\377\064\064"
  "\064\377\064\064\064\377\064\064\064\377\064\064\064\377ooo\377ooo\377ooo\377ooo\377"
  "ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377\000\000\000\377\000\000\000\377\000\000\000\377"
  "\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/"
  "\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000"
  "\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064\064\377\064\064\064\377ooo\377o"
  "oo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377ooo\377\000\000\000\377"
  "\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064\064\377\064"
  "\064\064\377\064\064\064\377+++\377+++\377+++\377+++\377+++\377+++\377+++\377"
  "+++\377+++\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267"
  "/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\363\267/\377\000\000\000\377\000\000\000\377...\377...\377...\377...\377.."
  ".\377...\377...\377...\377...\377...\377...\377...\377\000\000\000\377\000\000\000\377"
  "\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267"
  "/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000"
  "\000\000\377...\377...\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377M"
  "MM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267"
  "/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\064\064\064\377\064\064\064\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000"
  "\000\000\377\000\000\000\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267/\377\363\267"
  "/\377\000\000\000\377\000\000\000\377\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\363\267/\377\363"
  "\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377"
  "\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064\064\377\064\064\064\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377"
  "\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\064\064\064\377\064"
  "\064\064\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\363"
  "\267/\377\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377MMM\377"
  "MMM\377MMM\377MMM\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\363\267/\377"
  "\363\267/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377MMM\377MMM\377"
  "MMM\377MMM\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\363\267/\377\363\267"
  "/\377\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377MMM\377MMM\377MMM\377"
  "MMM\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377\000\000\000\377\000\000\000\377\363\267/\377\363\267/\377"
  "\363\267/\377\363\267/\377\000\000\000\377\000\000\000\377MMM\377MMM\377MMM\377MMM\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377\000\000\000\377\000\000\000\377MMM\377MMM\377MMM\377MMM\377\064\064\064\377\064\064"
  "\064\377\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\000"
  "\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000\000\377\000\000"
  "\000\377MMM\377MMM\377MMM\377MMM\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM"
  "\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377MMM\377M"
  "MM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM"
  "\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377MMM\377MMM\377MMM\377"
  "MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MM"
  "M\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377HHH\377HHH\377"
  "HHH\377HHH\377HHH\377HHH\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064"
  "\064\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377MMM\377HHH\377HH"
  "H\377HHH\377HHH\377HHH\377HHH\377HHH\377HHH\377HHH\377HHH\377FFF\377FFF\377"
  "FFF\377FFF\377FFF\377FFF\377FFF\377FFF\377FFF\377FFF\377\064\064\064\377\064"
  "\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064"
  "\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377UUU\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064"
  "\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064"
  "\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064"
  "\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377\064\064\064\377"
  "\064\064\064\377UUU\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377\377"
  "\377\377\377\377\377\377\377\377\377";

typedef struct FileDialogData FileDialogData;

static void FileListDetailSelect(FileDialogData *fsb, const char *item);
static void FileListSelect(FileDialogData *fsb, const char *item);
static void FileIconViewSelect(FileDialogData *fsb, const char *item);

static void FileSelect(FileDialogData *fsb, const char *item);

static void select_view(FileDialogData *data);

static void filedialog_update_dir(FileDialogData *data, char *path);

static void filedialog_ok(Widget w, FileDialogData *data, XtPointer d);

/*
 * get number of shifts for specific color mask
 */
static int get_shift(unsigned long mask) {
    if(mask == 0) {
        return 0;
    }
    
    int shift = 0;
    while((mask & 1L) == 0) {
        shift++;
        mask >>= 1;
    }
    return shift;
}

/*
 * get number of bits from color mask
 */
static int get_mask_len(unsigned long mask) {
    if(mask == 0) {
        return 0;
    }
    
    while((mask & 1L) == 0) {
        mask >>= 1;
    }
    int len = 0;
    while((mask & 1L) == 1) {
        len++;
        mask >>= 1;
    }
    return len;
}

/*
 * create an image from data and copy image to the specific pixmap
 */
static void create_image(Display *dp, Visual *visual, int depth, Pixmap pix, const char *data, int wh) {
    // wh is width and height
    size_t imglen = wh*wh*4;
    char *imgdata = malloc(imglen); // will be freed with XDestroyImage
    
    //get number of shifts required for each color bit mask
    int red_shift = get_shift(visual->red_mask);
    int green_shift = get_shift(visual->green_mask);
    int blue_shift = get_shift(visual->blue_mask);
    
    uint32_t *src = (uint32_t*)data;
    uint32_t *dst = (uint32_t*)imgdata;
    // init all bits that are not in any mask
    uint32_t pixel_init = UINT32_MAX ^ (visual->red_mask ^ visual->green_mask ^ visual->blue_mask);
    
    // convert pixels to visual-specific format
    size_t len = wh*wh;
    for(int i=0;i<len;i++) {
        uint32_t pixel = src[i];
#if defined(__sparc) || defined(__sparc__)
        // big endian: sparc is probably the only relevant platform
        //uint8_t alpha = pixel & 0xFF;
        uint8_t blue = (pixel & 0xFF00) >> 8;
        uint8_t green = (pixel & 0xFF0000) >> 16;
        uint8_t red = (pixel & 0xFF000000) >> 24;
#else
        // little endian: basically all modern cpus
        uint8_t red = pixel & 0xFF;
        uint8_t green = (pixel & 0xFF00) >> 8;
        uint8_t blue = (pixel & 0xFF0000) >> 16;
#endif
        // TODO: work with alpha value
        if(pixel == UINT32_MAX) {
            red = bgColor.red;
            green = bgColor.green;
            blue = bgColor.blue;
        }
        
        uint32_t out = pixel_init;
        out ^= (red << red_shift);
        out ^= (green << green_shift);
        out ^= (blue << blue_shift);
        dst[i] = out;
    }
    
    // create rgb image (32 bit alignment)
    XImage *img = XCreateImage(dp, visual, depth, ZPixmap, 0, imgdata, wh, wh, 32, 0);
    
    XGCValues gcval;
    gcval.graphics_exposures = 0;
    unsigned long valuemask = GCGraphicsExposures;	
    GC gc = XCreateGC(dp, newFolderIcon16, valuemask, &gcval);
    
    XPutImage(dp, pix, gc, img, 0, 0, 0, 0, wh, wh);
    
    XDestroyImage(img);
    XFreeGC(dp, gc);
}

static void initPixmaps(Display *dp, Drawable d, Screen *screen, int depth)
{    
    // get the correct visual for current screen/depth
    Visual *visual = NULL;
    for(int i=0;i<screen->ndepths;i++) {
        Depth d = screen->depths[i];
        if(d.depth == depth) {
            for(int v=0;v<d.nvisuals;v++) {
                Visual *vs = &d.visuals[v];
                if(get_mask_len(vs->red_mask) == 8) {
                    visual = vs;
                    break;
                }
            }
        }
    }
    
    if(!visual) {
        // no visual found for using rgb images
        fprintf(stderr, "can't use images with this visual\n");
        pixmaps_initialized = 1;
        pixmaps_error = 1;
        return;
    }
    
    // create pixmaps and load images
    newFolderIcon16 = XCreatePixmap(dp, d, 16, 16, depth);
    if(newFolderIcon16 == BadValue) {
        fprintf(stderr, "failed to create newFolderIcon16 pixmap\n");
        pixmaps_error = 1;
    } else {
        create_image(dp, visual, depth, newFolderIcon16, newFolder16Data, 16);
    }
    
    newFolderIcon24 = XCreatePixmap(dp, d, 24, 24, depth);
    if(newFolderIcon24 == BadValue) {
        fprintf(stderr, "failed to create newFolderIcon24 pixmap\n");
        pixmaps_error = 1;
    } else {
        create_image(dp, visual, depth, newFolderIcon24, newFolder24Data, 24);
    }
    
    newFolderIcon32 = XCreatePixmap(dp, d, 32, 32, depth);
    if(newFolderIcon32 == BadValue) {
        fprintf(stderr, "failed to create newFolderIcon32 pixmap\n");
        pixmaps_error = 1;
    } else {
        create_image(dp, visual, depth, newFolderIcon32, newFolder32Data, 32);
    }
    
    pixmaps_initialized = 1;
}

#ifdef __APPLE__
static void NameSetString(Widget textfield, const char *str) {
    char *str_nfc = StringNFD2NFC(str);
    XNETextSetString(textfield, str_nfc);
    free(str_nfc);
}
#else
#define NameSetString(textfield, str) XNETextSetString(textfield, str)
#endif


/* -------------------- path bar -------------------- */

typedef void(*updatedir_callback)(void*,char*);

/* Like the new-folder pixmaps these are shared across dialogs. */
typedef struct {
    Pixmap image, mask;
} PlaceImage;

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
        XSetForeground(dpy, gc, w->core.background_pixel);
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
        XSetForeground(dpy, gc, w->core.background_pixel);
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

/* fileD uses a soft one-pixel outline around a white raised edge. */
static Pixel panelColor, edgeColor, bevelColor, highlightColor;

static Pixel dialog_color(Widget w, char *name, Pixel fallback)
{
    Pixel pixel;
    XrmValue from = {strlen(name)+1, name}, to = {sizeof(pixel), (XPointer)&pixel};
    return XtConvertAndStore(w, XmRString, &from, XmRPixel, &to) ? pixel : fallback;
}

static void mark_sliders(Widget container)
{
    Widget h = NULL, v = NULL;
    XtVaGetValues(container, XmNhorizontalScrollBar, &h,
            XmNverticalScrollBar, &v, NULL);
    if (h)
        XtVaSetValues(h, XmNsliderMark, XmTHUMB_MARK, NULL);
    if (v)
        XtVaSetValues(v, XmNsliderMark, XmTHUMB_MARK, NULL);
}

static void decorate_dialog(Widget w)
{
    if (XmIsForm(w) || XmIsRowColumn(w) || XmIsDrawingArea(w)) {
        XtVaSetValues(w, XmNbackground, panelColor, NULL);
        WidgetList children;
        Cardinal count;
        XtVaGetValues(w, XmNchildren, &children, XmNnumChildren, &count, NULL);
        for (Cardinal i = 0; i < count; i++)
            decorate_dialog(children[i]);
    } else if (XmIsComboBox(w)) {
        XtVaSetValues(w, XmNbackground, panelColor, XmNshadowThickness, 1,
                XmNtopShadowColor, WhitePixelOfScreen(XtScreen(w)),
                XmNbottomShadowColor, edgeColor, NULL);
        Widget field = NULL, list = NULL;
        XtVaGetValues(w, XmNtextField, &field, XmNlist, &list, NULL);
        if (field)
            XtVaSetValues(field, XmNbackground, panelColor, NULL);
        if (list) {
            XtVaSetValues(list, XmNbackground, panelColor, NULL);
            mark_sliders(XtParent(list));
        }
    } else if (XmIsLabel(w) && !XmIsPushButton(w) && !XmIsToggleButton(w)) {
        XtVaSetValues(w, XmNbackground, panelColor,
                XmNforeground, BlackPixelOfScreen(XtScreen(w)), NULL);
    } else if (XmIsSeparator(w) || XmIsToggleButton(w)) {
        XtVaSetValues(w, XmNbackground, panelColor,
                XmNforeground, BlackPixelOfScreen(XtScreen(w)),
                XmNtopShadowColor, WhitePixelOfScreen(XtScreen(w)),
                XmNbottomShadowColor, edgeColor, NULL);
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
    Boolean layingOut;
    
    int focus;
    
    updatedir_callback updateDir;
    void *updateDirData;
} PathBar;

void PathBarSetPath(PathBar *bar, char *path);

void pathbar_resize(Widget w, PathBar *p, XtPointer d)
{
    /* The frame owns our geometry. Managing buttons can synchronously
     * trigger another resize, especially when the arrows appear. */
    if (p->layingOut || !p->numSegments)
        return;
    p->layingOut = True;
    Dimension width = w->core.width;
    Dimension height = w->core.height;
    
    Dimension *segW = NEditCalloc(p->numSegments, sizeof(Dimension));
    
    unsigned int pathWidth = 0;
    for (size_t i = 0; i < p->numSegments; i++) {
        segW[i] = p->pathSegments[i]->core.width;
        pathWidth += segW[i] + 2;
    }
    Boolean arrows = !p->input && pathWidth + 10 > width;

    /* calc max visible widgets */
    int start = 0;
    if(arrows) {
        Dimension vis = p->lw+p->rw;
        for(int i=p->numSegments;i>0;i--) {
            Dimension segWidth = segW[i-1] + 2;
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
            x += segW[i] + 2;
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

static void pathbarActivateTF(PathBar *p)
{
    XtUnmanageChild(p->left);
    XtUnmanageChild(p->right);
    XNETextSetSelection(p->textfield, 0, XNETextGetLastPosition(p->textfield), 0);
    XtManageChild(p->textfield);
    p->input = 1;

    XmProcessTraversal(p->textfield, XmTRAVERSE_CURRENT);

    pathbar_resize(p->widget, p, NULL);
}

void PathBarActivateTextfield(PathBar *p)
{
    p->focus = 1;
    pathbarActivateTF(p);
}

void pathbar_input(Widget w, PathBar *p, XtPointer c)
{
    XmDrawingAreaCallbackStruct *cbs = (XmDrawingAreaCallbackStruct*)c;
    XEvent *xevent = cbs->event;
    
    if (cbs->reason == XmCR_INPUT) {
        if (xevent->xany.type == ButtonPress) {
            p->focus = 0;
            pathbarActivateTF(p);
        }
    }
}

void pathbar_losingfocus(Widget w, PathBar *p, XtPointer c)
{
    if(--p->focus < 0) {
        p->input = False;
        XtUnmanageChild(p->textfield);
    }
}

void pathbar_pathinput(Widget w, PathBar *p, XtPointer d)
{
    char *newpath = XNETextGetString(p->textfield);
    if(newpath) {
        if(newpath[0] == '~') {
            char *p = newpath+1;
            char *cp = ConcatPath(GetHomeDir(), p);
            XtFree(newpath);
            newpath = cp;
        } else if(newpath[0] != '/') {
            char *cp = ConcatPath(GetCurrentDir(), newpath);
            XtFree(newpath);
            newpath = cp;
        }
        
        /* update path */
        PathBarSetPath(p, newpath);
        if(p->updateDir) {
            p->updateDir(p->updateDirData, newpath);
        }
        XtFree(newpath);
        
        /* hide textfield and show path as buttons */
        XtUnmanageChild(p->textfield);
        pathbar_resize(p->widget, p, NULL);
        
        if(p->focus_widget) {
            XmProcessTraversal(p->focus_widget, XmTRAVERSE_CURRENT);
        }
    }
}

void pathbar_shift_left(Widget w, PathBar *p, XtPointer d)
{
    p->shift--;
    pathbar_resize(p->widget, p, NULL);
}

void pathbar_shift_right(Widget w, PathBar *p, XtPointer d)
{
    if(p->shift < 0) {
        p->shift++;
    }
    pathbar_resize(p->widget, p, NULL);
}

static void pathTextEH(Widget widget, XtPointer data, XEvent *event, Boolean *dispatch) {
    PathBar *pb = data;
    if(event->type == KeyReleaseMask) {
        if(event->xkey.keycode == 9) {
            XtUnmanageChild(pb->textfield);
            pathbar_resize(pb->widget, pb, NULL);
            *dispatch = False;
        } else if(event->xkey.keycode == 36) {
            pathbar_pathinput(pb->textfield, pb, NULL);
            *dispatch = False;
        }
    }
}

PathBar* CreatePathBar(Widget parent, ArgList args, int n)
{
    PathBar *bar = NEditCalloc(1, sizeof(PathBar));
    bar->path = NULL;
    bar->updateDir = NULL;
    bar->updateDirData = NULL;
    
    bar->focus_widget = NULL;
    
    bar->shift = 0;
    
    XtSetArg(args[n], XmNmarginWidth, 0); n++;
    XtSetArg(args[n], XmNmarginHeight, 0); n++;
    XtSetArg(args[n], XmNresizePolicy, XmRESIZE_NONE); n++;
    bar->widget = XmCreateDrawingArea(parent, "pathbar", args, n);
    XtAddCallback(
            bar->widget,
            XmNresizeCallback,
            (XtCallbackProc)pathbar_resize,
            bar);
    XtAddCallback(
            bar->widget,
            XmNinputCallback,
            (XtCallbackProc)pathbar_input,
            bar);
    
    Arg a[4];
    XtSetArg(a[0], XmNshadowThickness, 0);
    XtSetArg(a[1], XmNx, 0);
    XtSetArg(a[2], XmNy, 0);
    bar->textfield = XNECreateText(bar->widget, "pbtext", a, 3);
    bar->input = 0;
    XtAddCallback(
            bar->textfield,
            XmNlosingFocusCallback,
            (XtCallbackProc)pathbar_losingfocus,
            bar);
    XtAddCallback(bar->textfield, XmNactivateCallback,
                 (XtCallbackProc)pathbar_pathinput, bar);
    XtAddEventHandler(bar->textfield, KeyPressMask | KeyReleaseMask, FALSE, pathTextEH, bar);
    
    XtSetArg(a[0], XmNarrowDirection, XmARROW_LEFT);
    bar->left = XmCreateArrowButton(bar->widget, "pbbutton", a, 1);
    XtSetArg(a[0], XmNarrowDirection, XmARROW_RIGHT);
    bar->right = XmCreateArrowButton(bar->widget, "pbbutton", a, 1);
    XtAddCallback(
                bar->left,
                XmNactivateCallback,
                (XtCallbackProc)pathbar_shift_left,
                bar);
    XtAddCallback(
                bar->right,
                XmNactivateCallback,
                (XtCallbackProc)pathbar_shift_right,
                bar);
    
    Pixel bg;
    XtVaGetValues(bar->textfield, XmNbackground, &bg, NULL);
    XtVaSetValues(bar->widget, XmNbackground, bg, NULL);
    
    XtManageChild(bar->left);
    XtManageChild(bar->right);
    
    XtVaGetValues(bar->left, XmNwidth, &bar->lw, NULL);
    XtVaGetValues(bar->right, XmNwidth, &bar->rw, NULL);
    
    bar->segmentAlloc = 16;
    bar->numSegments = 0;
    bar->pathSegments = NEditCalloc(16, sizeof(Widget));
    
    bar->selection = 0;
    
    return bar;
}

void PathBarChangeDir(Widget w, PathBar *bar, XtPointer c)
{
    XmToggleButtonSetState(bar->pathSegments[bar->selection], False, False);
    
    for(int i=0;i<bar->numSegments;i++) {  
        if(bar->pathSegments[i] == w) {
            bar->selection = i;
            XmToggleButtonSetState(w, True, False);
            break;
        }
    }
    
    int plen = strlen(bar->path);
    int countSeg = 0;
    for(int i=0;i<=plen;i++) {
        char c = bar->path[i];
        if(c == '/' || c == '\0') {
            if(countSeg == bar->selection) {
                char *dir = NEditMalloc(i+2);
                memcpy(dir, bar->path, i+1);
                dir[i+1] = '\0';
                if(bar->updateDir) {
                    bar->updateDir(bar->updateDirData, dir);
                }
                XNETextSetString(bar->textfield, dir);
                NEditFree(dir);
            }
            countSeg++;
        }
    }
}

void PathBarSetPath(PathBar *bar, char *path)
{
    bar->layingOut = True;
    NEditFree(bar->path);
    bar->path = NEditStrdup(path);
    
    for(int i=0;i<bar->numSegments;i++) {
        XtDestroyWidget(bar->pathSegments[i]);
    }
    XtUnmanageChild(bar->textfield);
    XtManageChild(bar->left);
    XtManageChild(bar->right);
    bar->input = False;
    
    Arg args[4];
    XmString str;
    
    bar->numSegments = 0;
    
    int i=0;
    if(path[0] == '/') {
        str = XmStringCreateLocalized("/");
        XtSetArg(args[0], XmNlabelString, str);
        XtSetArg(args[1], XmNfillOnSelect, True);
        XtSetArg(args[2], XmNindicatorOn, False);
        bar->pathSegments[0] = XmCreateToggleButton(
                bar->widget, "pbbutton", args, 3);
        XtAddCallback(
                bar->pathSegments[0],
                XmNvalueChangedCallback,
                (XtCallbackProc)PathBarChangeDir,
                bar);
        XmStringFree(str);
        bar->numSegments++;
        i++;
    }
    
    int len = strlen(path);
    int begin = i;
    for(;i<=len;i++) {
        char c = path[i];
        if((c == '/' || c == '\0') && i > begin) {
            char *segStr = NEditMalloc(i - begin + 1);
            memcpy(segStr, path+begin, i-begin);
            segStr[i-begin] = '\0';
            begin = i+1;
            
            str = FSNameCreateLocalized(segStr);
            NEditFree(segStr);
            XtSetArg(args[0], XmNlabelString, str);
            XtSetArg(args[1], XmNfillOnSelect, True);
            XtSetArg(args[2], XmNindicatorOn, False);
            Widget button = XmCreateToggleButton(bar->widget, "pbbutton", args, 3);
            XtAddCallback(
                    button,
                    XmNvalueChangedCallback,
                    (XtCallbackProc)PathBarChangeDir,
                    bar);
            XmStringFree(str);
            
            if(bar->numSegments >= bar->segmentAlloc) {
                bar->segmentAlloc += 8;
                bar->pathSegments = realloc(bar->pathSegments, bar->segmentAlloc * sizeof(Widget));
            }
            
            bar->pathSegments[bar->numSegments++] = button;
        }
    }
    
    for (int j = 0; j < bar->numSegments; j++) {
        shade_button(bar->pathSegments[j]);
        XtVaSetValues(bar->pathSegments[j], XmNmarginWidth, 4, NULL);
    }
    if (path[0] == '/' && diskIcon.image)
        XtVaSetValues(bar->pathSegments[0], XmNlabelType, XmPIXMAP,
                XmNlabelPixmap, diskIcon.image, NULL);
    /* Request the natural height when rebuilding the path, never from
     * the resize callback. The frame supplies the actual width. */
    Dimension natural = bar->textfield->core.height;
    for (size_t j = 0; j < bar->numSegments; j++)
        if (bar->pathSegments[j]->core.height > natural)
            natural = bar->pathSegments[j]->core.height;
    if (natural != bar->widget->core.height)
        XtVaSetValues(bar->widget, XmNheight, natural, NULL);
    bar->selection = bar->numSegments-1;
    XmToggleButtonSetState(bar->pathSegments[bar->selection], True, False);
    
    XNETextSetString(bar->textfield, path);
    XNETextSetInsertionPosition(bar->textfield, XNETextGetLastPosition(bar->textfield));
    
    bar->layingOut = False;
    pathbar_resize(bar->widget, bar, NULL);
}

void PathBarDestroy(PathBar *pathbar) {
    XtRemoveCallback(pathbar->widget, XmNresizeCallback, (XtCallbackProc)pathbar_resize, pathbar);
    NEditFree(pathbar->path);
    NEditFree(pathbar->pathSegments);
    NEditFree(pathbar);
}



/* -------------------- file dialog -------------------- */

typedef struct FileElm FileElm;
struct FileElm {
    char *path;
    uint64_t size;
    time_t lastModified;
    Boolean isDirectory;
    Boolean isHidden;
};

#define SEARCHBUF_SIZE 128

#ifdef DISABLE_FSB_EXTSEARCH
#define SEARCH_TIMEOUT 0
#endif

// SEARCH_TIMEOUT: time in ms until the search buffer is reset
#ifndef SEARCH_TIMEOUT
#define SEARCH_TIMEOUT 1500
#endif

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
    Widget placesItem;
    PlacesStyle style;
    Widget divider;
    int sidebarWidth;
    int metadataWidth;
    double nameFraction, sizeFraction;
    int dragOffset;
    Widget dirLabel;
    Widget fileLabel;
    Widget recentItems[XtNumber(recentPatterns)], recentTitle;
    Widget shortcuts, addPlace, removePlace, patternLabel;
    Widget pathFrame, filterForm, options;
    char **places;
    int fixedPlaces;
    int placeCount;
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
};

static void filedialog_cancel(Widget w, FileDialogData *data, XtPointer d)
{
    data->end = 1;
    data->status = FILEDIALOG_CANCEL;
}

static void cleanupLists(FileDialogData *data)
{
    XmListDeleteAllItems(data->dirlist);
    XmListDeleteAllItems(data->filelist);
}

static void filedialog_check_iofilters(FileDialogData *data, const char *path)
{
    if(!path || !data->iofilter) {
        return;
    }
    
    for(int i=0;i<data->nfilters;i++) {
        if(data->filters[i]->ec_pattern) {
            if(!ec_glob(data->filters[i]->ec_pattern, path)) {
                XtVaSetValues(data->iofilter, XmNselectedPosition, i+1, NULL);
                return;
            }
        }
    }
    
    XtVaSetValues(data->iofilter, XmNselectedPosition, 0, NULL);
}

/*
 * file_cmp_field
 * 0: compare path
 * 1: compare size
 * 2: compare mtime
 */
static int file_cmp_field = 0;

/*
 * 1 or -1
 */
static int file_cmp_order = 1;

static int filecmp(const void *f1, const void *f2)
{
    const FileElm *file1 = f1;
    const FileElm *file2 = f2;
    if(file1->isDirectory != file2->isDirectory) {
        return file1->isDirectory < file2->isDirectory;
    }
    
    int cmp_field = file_cmp_field;
    int cmp_order = file_cmp_order;
    if(file1->isDirectory) {
        cmp_field = 0;
        cmp_order = 1;
    }
    
    int ret = 0;
    switch(cmp_field) {
        case 0: {
            ret = FileCmp(FileName(file1->path), FileName(file2->path));
            break;
        }
        case 1: {
            if(file1->size < file2->size) {
                ret = -1;
            } else if(file1->size == file2->size) {
                ret = 0;
            } else {
                ret = 1;
            }
            break;
        }
        case 2: {
            if(file1->lastModified < file2->lastModified) {
                ret = -1;
            } else if(file1->lastModified == file2->lastModified) {
                ret = 0;
            } else {
                ret = 1;
            }
            break;
        }
    }
    
    return ret * cmp_order;
}

typedef void(*ViewUpdateFunc)(FileDialogData*,FileElm*,FileElm*,int,int,int);


static void filelistwidget_add(Widget w, int showHidden, char *filter, FileElm *ls, int count)
{   
    if(count > 0) {
        XmStringTable items = NEditCalloc(count, sizeof(XmString));
        int i = 0;
        
        for(int j=0;j<count;j++) {
            FileElm *e = &ls[j];
            
            char *name = FileName(e->path);
            if((!showHidden && name[0] == '.') || fnmatch(filter, name, 0)) {
                e->isHidden = True;
                continue;
            }
            e->isHidden = False;
            
            items[i] = FSNameCreateLocalized(name);
            i++;
        }
        XmListAddItems(w, items, i, 0);
        for(int i=0;i<count;i++) {
            XmStringFree(items[i]);
        }
        NEditFree(items);
    }
}


static void filedialog_update_lists(
        FileDialogData *data,
        FileElm *dirs,
        FileElm *files,
        int dircount,
        int filecount,
        int maxnamelen)
{
    char *filter = XNETextGetString(data->filter);
    char *filterStr = filter;
    if(!filter || strlen(filter) == 0) {
        filterStr = "*";
    }
    
    filelistwidget_add(data->dirlist, data->showHidden, "*", dirs, dircount);
    filelistwidget_add(data->filelist, data->showHidden, filterStr, files, filecount);
    
    XtFree(filter);
}

/*
 * create file size string with kb/mb/gb/tb suffix
 */
static char* size_str(FileElm *f) {
    char *str = malloc(16);
    uint64_t size = f->size;
    
    if(f->isDirectory) {
        str[0] = '\0';
    } else if(size < 0x400) {
        snprintf(str, 16, "%d bytes", (int)size);
    } else if(size < 0x100000) {
        float s = (float)size/0x400;
        int diff = (s*100 - (int)s*100);
        if(diff > 90) {
            diff = 0;
            s += 0.10f;
        }
        if(size < 0x2800 && diff != 0) {
            // size < 10 KiB
            snprintf(str, 16, "%.1f " KB_SUFFIX, s);
        } else {
            snprintf(str, 16, "%.0f " KB_SUFFIX, s);
        }
    } else if(size < 0x40000000) {
        float s = (float)size/0x100000;
        int diff = (s*100 - (int)s*100);
        if(diff > 90) {
            diff = 0;
            s += 0.10f;
        }
        if(size < 0xa00000 && diff != 0) {
            // size < 10 MiB
            snprintf(str, 16, "%.1f " MB_SUFFIX, s);
        } else {
            size /= 0x100000;
            snprintf(str, 16, "%.0f " MB_SUFFIX, s);
        }
    } else if(size < 0x1000000000ULL) {
        float s = (float)size/0x40000000;
        int diff = (s*100 - (int)s*100);
        if(diff > 90) {
            diff = 0;
            s += 0.10f;
        }
        if(size < 0x280000000 && diff != 0) {
            // size < 10 GiB
            snprintf(str, 16, "%.1f " GB_SUFFIX, s);
        } else {
            size /= 0x40000000;
            snprintf(str, 16, "%.0f " GB_SUFFIX, s);
        }
    } else {
        size /= 1024;
        float s = (float)size/0x40000000;
        int diff = (s*100 - (int)s*100);
        if(diff > 90) {
            diff = 0;
            s += 0.10f;
        }
        if(size < 0x280000000 && diff != 0) {
            // size < 10 TiB
            snprintf(str, 16, "%.1f " TB_SUFFIX, s);
        } else {
            size /= 0x40000000;
            snprintf(str, 16, "%.0f " TB_SUFFIX, s);
        }
    }
    return str;
}

static char* date_str(time_t tm) {
    struct tm t;
    struct tm n;
    time_t now = time(NULL);
    
    localtime_r(&tm, &t);
    localtime_r(&now, &n);
    
    char *str = malloc(16);
    if(t.tm_year == n.tm_year) {
        strftime(str, 16, DATE_FORMAT_SAME_YEAR, &t);
    } else {
        strftime(str, 16, DATE_FORMAT_OTHER_YEAR, &t);
    }
    return str;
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
    if (width < 3 || !data->metadataWidth)
        return;

    /* Relax the minimums together if the pane is unusually narrow. */
    double scale = width < 260 ? (width - 3) / 257.0 : 1.0;
    int minName = 1 + (int)(89 * scale);
    int minSize = 1 + (int)(64 * scale);
    int minDate = 1 + (int)(104 * scale);
    int name = data->nameFraction ?
            (int)(width * data->nameFraction + 0.5) : width - data->metadataWidth;
    if (dragged == 0)
        name = column_pixels(grid, 0);
    name = MAX(minName, MIN(name, width - minSize - minDate));
    int rest = width - name;
    int size = dragged == 1 ? column_pixels(grid, 1) :
            (int)(rest * data->sizeFraction + 0.5);
    size = MAX(minSize, MIN(size, rest - minDate));
    if (dragged == 0)
        data->nameFraction = (double)name / width;
    if (dragged == 1)
        data->sizeFraction = (double)size / rest;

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
    PlacesStyle *style = &data->style;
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
    XtVaSetValues(data->shortcuts, XmNselectBackground, style->selection,
            XmNselectForeground, WhitePixelOfScreen(XtScreen(grid)), NULL);
    bg.red = (19 * bg.red + fg.red) / 20;
    bg.green = (19 * bg.green + fg.green) / 20;
    bg.blue = (19 * bg.blue + fg.blue) / 20;
    style->stripe = places_color(dpy, style, bg);
    if (style->stripe == style->foreground)
        style->stripe = style->background;

    XtVaSetValues(grid, XmNglobalPixmapWidth, 20, XmNglobalPixmapHeight, 19,
            XmNiconSpacing, 4, NULL);
}

static void free_places_style(FileDialogData *data)
{
    PlacesStyle *style = &data->style;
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
    PlacesStyle *style = &data->style;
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

static void filegridwidget_add(FileDialogData *data, char *filter,
        FileElm *dirs, int dircount, FileElm *files, int filecount, int maxWidth)
{
    Widget grid = data->grid;
    int count = dircount + filecount;
    XtVaSetValues(grid, XmNlayoutFrozen, True, NULL);
    XmLGridAddRows(grid, XmCONTENT, 0, count);
    if (data->selectedview == VIEW_PLACES) {
        int visibleDirs = 0;
        for (int i = 0; i < dircount; i++)
            if (data->showHidden || FileName(dirs[i].path)[0] != '.')
                visibleDirs++;
        style_places_rows(data, count, visibleDirs);
    }
    
    int row = 0;
    for(int i=0;i<count;i++) {
        FileElm *e = i < dircount ? &dirs[i] : &files[i-dircount];
        
        char *name = FileName(e->path);
        if((!data->showHidden && name[0] == '.') || (!e->isDirectory && fnmatch(filter, name, 0))) {
            e->isHidden = True;
            continue;
        }
        e->isHidden = False;
        
        // name
        char *fallback = e->isDirectory && !folderIcon.image ? ConcatPath(name, "") : NULL;
        XmString str = FSNameCreateLocalized(fallback ? fallback : name);
        NEditFree(fallback);
        XtVaSetValues(grid,
                XmNcolumn, 0, 
                XmNrow, row,
                XmNcellString, str, NULL);
        XmStringFree(str);
        // size
        char *szbuf = size_str(e);
        str = XmStringCreateLocalized(szbuf);
        XtVaSetValues(grid,
                XmNcolumn, 1, 
                XmNrow, row,
                XmNcellString, str, NULL);
        free(szbuf);
        XmStringFree(str);
        // date
        char *datebuf = date_str(e->lastModified);
        str = XmStringCreateLocalized(datebuf);
        XtVaSetValues(grid,
                XmNcolumn, 2, 
                XmNrow, row,
                XmNcellString, str, NULL);
        free(datebuf);
        XmStringFree(str);
        
        XtVaSetValues(grid, XmNrow, row, XmNrowUserData, e, NULL);
        row++;
    }
    
    // remove unused rows
    if(count > row) {
        XmLGridDeleteRows(grid, XmCONTENT, row, count-row);
    }
    
    if(maxWidth < 16) {
        maxWidth = 16;
    }
    
    XtVaSetValues(grid,
        XmNcolumnRangeStart, 0,
        XmNcolumnRangeEnd, 0,
        XmNcolumnWidth, maxWidth,
        XmNcellAlignment, XmALIGNMENT_LEFT,
        XmNcolumnSizePolicy, XmVARIABLE,
        NULL);
    XtVaSetValues(grid,
        XmNcolumnRangeStart, 1,
        XmNcolumnRangeEnd, 1,
        XmNcolumnWidth, 9,
        XmNcellAlignment, XmALIGNMENT_LEFT,
        XmNcolumnSizePolicy, XmVARIABLE,
        NULL);
    XtVaSetValues(grid,
        XmNcolumnRangeStart, 2,
        XmNcolumnRangeEnd, 2,
        XmNcolumnWidth, 16,
        XmNcellAlignment, XmALIGNMENT_RIGHT,
        XmNcolumnSizePolicy, XmVARIABLE,
        NULL);
    
    XtVaSetValues(grid, XmNlayoutFrozen, False, NULL);
    int size = column_pixels(grid, 1);
    int metadata = size + column_pixels(grid, 2);
    if (data->selectedview == VIEW_PLACES) {
        if (!data->metadataWidth && metadata > 0) {
            data->metadataWidth = metadata;
            data->sizeFraction = (double)size / metadata;
        }
        fit_places_columns(data, -1);
    } else {
        /* Detail keeps its natural name width for long filenames. */
        int available = grid_width(grid) - metadata;
        if (available > column_pixels(grid, 0))
            XtVaSetValues(grid, XmNcolumn, 0, XmNcolumnWidth, MAX(120, available),
                    XmNcolumnSizePolicy, XmCONSTANT, NULL);
    }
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
            data->dragOffset = event->xbutton.x;
        return;
    case MotionNotify: {
        Position x, y;
        XtTranslateCoords(data->listform, 0, 0, &x, &y);
        data->sidebarWidth = sidebar_width(data,
                event->xmotion.x_root - x - data->dragOffset);
        break;
    }
    case ConfigureNotify:
        break;
    default:
        return;
    }
    XtVaSetValues(data->divider, XmNleftOffset,
            sidebar_width(data, data->sidebarWidth), NULL);
}

static void visit_folder(FileDialogData *data, const char *folder);

/* Paint just the header interiors. Grid hit testing, resize handles and
 * keyboard sorting remain owned by Microline. */
static void draw_heading(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    XmLGridCallbackStruct *cb = call;
    if (cb->rowType != XmHEADING || data->selectedview != VIEW_PLACES ||
            !data->style.normal ||
            !gradient.image || cb->column < 0 || cb->column > 2)
        return;
    Boolean sidebar = w == data->shortcuts;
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
    if (!sidebar && cb->column == file_cmp_field && rect.width > 20) {
        PlaceImage icon = file_cmp_order > 0 ? sortUp : sortDown;
        if (icon.image)
            XmLPixmapDraw(w, icon.image, icon.mask, 9, 5, XmALIGNMENT_RIGHT,
                    gc, &rect, cb->clipRect);
        rect.width -= 14;
    }
    XmLStringDraw(w, title, XmSTRING_DIRECTION_L_TO_R, data->style.normal,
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
    if (cb->rowType == XmCONTENT && cb->row >= 0 && cb->row < data->placeCount)
        visit_folder(data, data->places[cb->row]);
}

static void add_place(FileDialogData *data, const char *label, char *path)
{
    int row = data->placeCount++;
    data->places[row] = path;
    PlaceImage icon = !strcmp(path, "/") ? diskIcon : folderIcon;
    Widget w = data->shortcuts;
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
    if (data->placeCount)
        XmLGridDeleteRows(data->shortcuts, XmCONTENT, 0, data->placeCount);
    while (data->placeCount)
        NEditFree(data->places[--data->placeCount]);
    NEditFree(data->places);
    data->places = NULL;
}

static int place_index(FileDialogData *data, const char *path)
{
    if (!path)
        return -1;
    size_t n = strlen(path);
    while (n > 1 && path[n-1] == '/')
        n--;
    for (int i = 0; i < data->placeCount; i++)
        if (strlen(data->places[i]) == n && !strncmp(path, data->places[i], n))
            return i;
    return -1;
}

static FileElm *grid_entry(FileDialogData *data, int row);

/* Resolve the live selection each time. Row data is freed on navigation. */
static const char *bookmark_target(FileDialogData *data)
{
    int row = XmLGridGetSelectedRow(data->grid);
    FileElm *entry = row >= 0 ? grid_entry(data, row) : NULL;
    return entry && entry->isDirectory ? entry->path : data->currentPath;
}

static void update_add_place(FileDialogData *data)
{
    const char *target = bookmark_target(data);
    XtSetSensitive(data->addPlace, target && place_index(data, target) < 0);
}

static void select_place(FileDialogData *data)
{
    int i = place_index(data, data->currentPath);
    XmLGridDeselectAllRows(data->shortcuts, False);
    if (i >= 0)
        XmLGridSelectRow(data->shortcuts, i, False);
    update_add_place(data);
    XtSetSensitive(data->removePlace, i >= data->fixedPlaces);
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
    Widget w = data->shortcuts;
    PlacesStyle *style = &data->style;
    XtVaSetValues(w, XmNlayoutFrozen, True, XmNblankBackground, style->background, NULL);
    free_places(data);
    data->places = NEditCalloc(2 + XtNumber(placeFolders) + list.count, sizeof(char *));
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
    data->fixedPlaces = data->placeCount;
    for (int i = 0; i < list.count; i++) {
        char *path = list.paths[i];
        Boolean builtin = False;
        for (int j = 0; j < data->fixedPlaces; j++)
            if (!strcmp(path, data->places[j]))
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
    if (data->placeCount > data->fixedPlaces)
        XtVaSetValues(w, XmNrowType, XmCONTENT, XmNrow, data->fixedPlaces - 1,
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
    Boolean add = w == data->addPlace;
    const char *target = add ? bookmark_target(data) : data->currentPath;
    int index = place_index(data, target);
    if (!target || (add ? index >= 0 : index < data->fixedPlaces))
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

static void setup_sidebar(FileDialogData *data)
{
    Boolean places = data->selectedview == VIEW_PLACES;
    Widget scroller = XtParent(data->dirlist);
    /* Leave the first folder unselected until the user chooses it. */
    XtVaSetValues(data->grid, XmNautoSelect, !places, NULL);
    /* Reuse one field so changing views preserves the user's pattern. */
    XtVaSetValues(data->filterForm,
            XmNtopAttachment, places ? XmATTACH_NONE : XmATTACH_WIDGET,
            XmNtopWidget, data->pathFrame, XmNtopOffset, WIDGET_SPACING,
            XmNbottomAttachment, places ? XmATTACH_WIDGET : XmATTACH_NONE,
            XmNbottomWidget, data->options, NULL);
    XtVaSetValues(data->listform,
            XmNtopWidget, places ? data->pathFrame : data->filterForm,
            XmNbottomWidget, places ? data->filterForm : data->options, NULL);
    XtVaSetValues(data->patternLabel, XmNleftOffset, places ? 84 : 0, NULL);
    if (places) {
        if (!data->style.normal)
            init_places_style(data);
        XtUnmanageChild(scroller);
        XtUnmanageChild(data->dirLabel);
        XtUnmanageChild(data->fileLabel);
        XtVaSetValues(data->divider, XmNleftOffset,
                sidebar_width(data, data->sidebarWidth), NULL);
        XtManageChild(data->divider);
        XtVaSetValues(data->gridcontainer, XmNleftWidget, data->divider,
                XmNleftOffset, 0, XmNtopAttachment, XmATTACH_FORM, XmNtopOffset, 0, NULL);
        XtManageChild(data->shortcuts);
        XtManageChild(data->addPlace);
        XtManageChild(data->removePlace);
        populate_places(data);
    } else {
        XtUnmanageChild(data->shortcuts);
        XtUnmanageChild(data->divider);
        XtUnmanageChild(data->addPlace);
        XtUnmanageChild(data->removePlace);
        XtManageChild(data->dirLabel);
        XtManageChild(data->fileLabel);
        XtManageChild(scroller);
        XtVaSetValues(data->gridcontainer, XmNleftWidget, data->dirlist,
                XmNleftOffset, WIDGET_SPACING, XmNtopAttachment, XmATTACH_WIDGET,
                XmNtopWidget, data->dirLabel, XmNtopOffset, WIDGET_SPACING, NULL);
    }
    if (data->style.normal) {
        XtVaSetValues(data->grid, XmNblankBackground,
                places ? data->style.background : data->style.originalBlank,
                XmNhighlightThickness, places ? 0 : data->style.originalHighlightThickness,
                XmNselectBackground, places ? data->style.selection : data->style.originalSelectBg,
                XmNselectForeground, places ? WhitePixelOfScreen(XtScreen(data->grid))
                                            : data->style.originalSelectFg,
                XmNrowType, XmHEADING, XmNrow, 0,
                XmNrowSizePolicy, places ? XmCONSTANT : XmVARIABLE,
                XmNrowHeight, places ? 29 : 1, NULL);
        XtVaSetValues(data->shortcuts, XmNrowType, XmHEADING, XmNrow, 0,
                XmNrowSizePolicy, XmCONSTANT, XmNrowHeight, 29, NULL);
    }
}

static void filedialog_update_grid(
        FileDialogData *data,
        FileElm *dirs,
        FileElm *files,
        int dircount,
        int filecount,
        int maxnamelen)
{
    char *filter = XNETextGetString(data->filter);
    char *filterStr = filter;
    if(!filter || strlen(filter) == 0) {
        filterStr = "*";
    }
    
    if (data->selectedview != VIEW_PLACES) {
        filelistwidget_add(data->dirlist, data->showHidden, "*", dirs, dircount);
        dircount = 0;
    } else {
        select_place(data);
    }
    filegridwidget_add(data, filterStr,
            dirs, dircount, files, filecount, maxnamelen);

    XtFree(filter);
}

static void cleanupGrid(FileDialogData *data)
{
    if (data->selectedview != VIEW_PLACES)
        XmListDeleteAllItems(data->dirlist);
    
    // cleanup grid
    Cardinal rows = 0;
    XtVaGetValues(data->grid, XmNrows, &rows, NULL);
    XmLGridDeleteRows(data->grid, XmCONTENT, 0, rows);
}


static void free_files(FileElm *ls, int count)
{
    for(int i=0;i<count;i++) {
        free(ls[i].path);
    }
    free(ls);
}

static void filedialog_cleanup_filedata(FileDialogData *data)
{
    if(data->dirs) {
        free_files(data->dirs, data->dircount);
    }
    if(data->files) {
        free_files(data->files, data->filecount);
    }
    data->dirs = NULL;
    data->files = NULL;
    data->dircount = 0;
    data->filecount = 0;
    data->maxnamelen = 0;
}


// ported from motifextfsb
static void FileListDetailSelect(FileDialogData *fsb, const char *item) {
    int numRows = 0;
    XtVaGetValues(fsb->grid, XmNrows, &numRows, NULL);
    
    XmLGridColumn col = XmLGridGetColumn(fsb->grid, XmCONTENT, 0);
    for(int i=0;i<numRows;i++) {
        XmLGridRow row = XmLGridGetRow(fsb->grid, XmCONTENT, i);
        FileElm *elm = NULL;
        XtVaGetValues(fsb->grid, XmNrowPtr, row, XmNcolumnPtr, col, XmNrowUserData, &elm, NULL);
        if(elm) {
            if(!strcmp(item, FileName(elm->path))) {
                XmLGridSelectRow(fsb->grid, i, False);
                XmLGridFocusAndShowRow(fsb->grid, i+1);
                break;
            }
        }
    }
}

static void FileListSelect(FileDialogData *fsb, const char *item) {
    int numItems = 0;
    XmStringTable items = NULL;
    XtVaGetValues(fsb->filelist, XmNitemCount, &numItems, XmNitems, &items, NULL);
    
    for(int i=0;i<numItems;i++) {
        char *str = NULL;
        XmStringGetLtoR(items[i], XmFONTLIST_DEFAULT_TAG, &str);
        if(!strcmp(str, item)) {
            XmListSelectPos(fsb->filelist, i+1, False);
            break;
        }
        XtFree(str);
    }
}

static void FileIconViewSelect(FileDialogData *fsb, const char *item) {
    // TODO
}

static void FileSelect(FileDialogData *fsb, const char *item) {
    FileListSelect(fsb, item);
    FileListDetailSelect(fsb, item),
    FileIconViewSelect(fsb, item);
}



#define FILE_ARRAY_SIZE 1024

void file_array_add(FileElm **files, int *alloc, int *count, FileElm elm) {
    int c = *count;
    int a = *alloc;
    if(c >= a) {
        a *= 2;
        FileElm *newarray = realloc(*files, sizeof(FileElm) * a);
        
        *files = newarray;
        *alloc = a;
    }
    
    (*files)[c] = elm;
    c++;
    *count = c;
}

static void filedialog_update_dir(FileDialogData *data, char *path)
{  
    data->searchBufPos = 0;
    if (data->selectedview == VIEW_PLACES)
        data->selIsDir = True;
    ViewUpdateFunc update_view = NULL;
    switch(data->selectedview) {
        case 1: {
            cleanupLists(data);
            update_view = filedialog_update_lists;
            break;
        }
        case VIEW_PLACES:
        case VIEW_DETAIL: {
            cleanupGrid(data);
            update_view = filedialog_update_grid;
            break;
        }
    }
    
    char *openFile = NULL;
    
    /* read dir and insert items */
    if(path) {
        struct stat s;
        int r = stat(path, &s);
        /* A refresh must never accept a vanished directory as a save name. */
        if (path != data->currentPath && ((!r && !S_ISDIR(s.st_mode)) ||
                (r && errno == ENOENT && data->type == FILEDIALOG_SAVE))) {
            // open file
            NEditFree(data->selectedPath);
            data->selectedPath = NEditStrdup(path);

            data->selIsDir = False;
            openFile = FileName(path);
            path = ParentPath(path);

            PathBarSetPath(data->pathBar, path);
        }
        
        DIR *dir = opendir(path);
        if(!dir) {
            DialogF(
                    DF_ERR,
                    data->shell,
                    1,
                    "Error",
                    "Directory %s cannot be opened: %s",
                    "OK",
                    path,
                    strerror(errno));
            if (openFile)
                NEditFree(path);
            if (data->currentPath)
                update_view(data, data->dirs, data->files, data->dircount,
                        data->filecount, data->maxnamelen);
            return;
        }
        FileElm *dirs = calloc(sizeof(FileElm), FILE_ARRAY_SIZE);
        FileElm *files = calloc(sizeof(FileElm), FILE_ARRAY_SIZE);
        int dirs_alloc = FILE_ARRAY_SIZE;
        int files_alloc = FILE_ARRAY_SIZE;

        filedialog_cleanup_filedata(data);

        int dircount = 0;
        int filecount = 0;
        size_t maxNameLen = 0;
        /* dir reading complete - set the path textfield */  
        char *oldPath = data->currentPath;
        data->currentPath = NEditStrdup(path);
        NEditFree(oldPath);
        if(openFile) {
            NEditFree(path);
        }
        path = data->currentPath;

        struct dirent *ent;
        while((ent = readdir(dir)) != NULL) {
            if(!strcmp(ent->d_name, ".") || !strcmp(ent->d_name, "..")) {
                continue;
            }

            char *entpath = ConcatPath(path, ent->d_name);

            struct stat s;
            if(stat(entpath, &s)) {
                NEditFree(entpath);
                continue;
            }

            FileElm new_entry;
            new_entry.path = entpath;
            new_entry.isDirectory = S_ISDIR(s.st_mode);
            new_entry.size = (uint64_t)s.st_size;
            new_entry.lastModified = s.st_mtime;

            size_t nameLen = strlen(ent->d_name);
            if(nameLen > maxNameLen) {
                maxNameLen = nameLen;
            }

            if(new_entry.isDirectory) {
                file_array_add(&dirs, &dirs_alloc, &dircount, new_entry);
            } else {
                file_array_add(&files, &files_alloc, &filecount, new_entry);
            }
        }
        closedir(dir);
        
        data->dirs = dirs;
        data->files = files;
        data->dircount = dircount;
        data->filecount = filecount;
        data->maxnamelen = maxNameLen;
        
        // sort file arrays
        qsort(dirs, dircount, sizeof(FileElm), filecmp);
        qsort(files, filecount, sizeof(FileElm), filecmp);
    }
    
    update_view(data, data->dirs, data->files,
            data->dircount, data->filecount, data->maxnamelen);
    
    if(openFile) {
        FileSelect(data, openFile);
        data->status = FILEDIALOG_OK;
        if(data->name) {
            NameSetString(data->name, openFile);
            XmProcessTraversal(data->name, XmTRAVERSE_CURRENT);
        } else {
            select_view(data);
        }
    }
}

static void filedialog_goup(Widget w, FileDialogData *data, XtPointer d)
{
    char *newPath = ParentPath(data->currentPath);
    filedialog_update_dir(data, newPath);
    PathBarSetPath(data->pathBar, newPath);
    NEditFree(newPath);
}

char* set_selected_path(FileDialogData *data, const char *path) {
    if(!path) {
        return NULL;
    }
    
    NEditFree(data->selectedPath);
    data->selectedPath = NEditStrdup(path);
    return data->selectedPath;
}

static FileElm *grid_entry(FileDialogData *data, int row) {
    FileElm *elm = NULL;
    XmLGridRow rowPtr = XmLGridGetRow(data->grid, XmCONTENT, row);
    if (rowPtr)
        XtVaGetValues(data->grid, XmNrowPtr, rowPtr, XmNrowUserData, &elm, NULL);
    return elm;
}

static void set_path_from_row(FileDialogData *data, int row) {
    FileElm *elm = grid_entry(data, row);
    if(!elm) {
        fprintf(stderr, "error: no row data\n");
        return;
    }
    
    if (elm->isDirectory) {
        NEditFree(data->selectedPath);
        data->selectedPath = NULL;
        data->selIsDir = True;
        return;
    }
    char *path = NEditStrdup(elm->path);
    filedialog_check_iofilters(data, path);
    
    if(data->type == FILEDIALOG_SAVE) {
        NameSetString(data->name, FileName(path));
        NEditFree(path);
    } else {
        NEditFree(data->selectedPath);
        data->selectedPath = path;
        data->selIsDir = False;
    }
}

static const char* get_path_from_list(FileElm *ls, int numelm, int index) {
    if(index >= numelm || index < 0) {
        return NULL;
    }
    int i = 0;
    for(int e=0;e<numelm;e++) {
        if(ls[e].isHidden) {
            continue;
        }
        if(i == index) {
            return ls[e].path;
        }
        i++;
    }
    return NULL;
}

void grid_select(Widget w, FileDialogData *data, XmLGridCallbackStruct *cb) {
    set_path_from_row(data, cb->row);
    if (data->selectedview == VIEW_PLACES)
        update_add_place(data);
}

static void visit_folder(FileDialogData *data, const char *folder)
{
    /* Rebuilding the grid frees its entries, including the original path. */
    char *path = NEditStrdup(folder);
    filedialog_update_dir(data, path);
    if (data->currentPath)
        PathBarSetPath(data->pathBar, data->currentPath);
    NEditFree(path);
    XmProcessTraversal(data->grid, XmTRAVERSE_CURRENT);
}

void grid_activate(Widget w, FileDialogData *data, XmLGridCallbackStruct *cb) {
    FileElm *entry = grid_entry(data, cb->row);
    if (!entry)
        return;
    if (entry->isDirectory) {
        visit_folder(data, entry->path);
        return;
    }
    set_path_from_row(data, cb->row);
    filedialog_ok(w, data, NULL);
}
 
static int list_key_pressed(Widget widget, FileDialogData *data, XKeyEvent *event) {
    char chars[16];
    KeySym keysym;
    int nchars;
    
    nchars = XLookupString(event, chars, 15, &keysym, NULL);
    
    if(nchars == 0 || chars[0] < 0x020) {
        return 1;
    }
    
    Time t = event->time;
    Time diffMS = t - data->lastKeyEvent;
    data->lastKeyEvent = t;
    if(diffMS > SEARCH_TIMEOUT || (data->keyEHWidget && data->keyEHWidget != widget)) {
        data->searchBufPos = 0;
    }
    data->keyEHWidget = widget;
    
    if(keysym == XK_BackSpace || keysym == XK_Delete) {
        if(data->searchBufPos > 0) {
            data->searchBufPos--;
            data->searchBuf[data->searchBufPos] = '\0';
        }
    } else if(data->searchBufPos + nchars + 1 < SEARCHBUF_SIZE) {
        memcpy(data->searchBuf + data->searchBufPos, chars, nchars);
        data->searchBufPos += nchars;
        data->searchBuf[data->searchBufPos] = '\0';
    }
    
    return 0;
}

static void listKeyPressEH(Widget w, XtPointer callData, XEvent *event, Boolean *continueDispatch) {
    FileDialogData *data = callData;
    if(list_key_pressed(w, data, &event->xkey)) {
        return;
    }
    
    ListFindAndSelect(w, data->searchBuf, data->searchBufPos);    
    
    *continueDispatch = False;
}

void grid_key_pressed(Widget w, FileDialogData *data, XmLGridCallbackStruct *cb) {
    if(list_key_pressed(w, data, &cb->event->xkey)) {
        return;
    }

    /* Match the visible rows, including directories and excluding filtered files. */
    int dirs = data->selectedview == VIEW_PLACES ? data->dircount : 0;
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

void grid_header_clicked(Widget w, FileDialogData *data, XmLGridCallbackStruct *cb) { 
    int new_cmp_field = 0;
    switch(cb->column) {
        case 0: {
            new_cmp_field = 0;            
            break;
        }
        case 1: {
            new_cmp_field = 1;
            break;
        }
        case 2: {
            new_cmp_field = 2;
            break;
        }
    }
    
    if(new_cmp_field == file_cmp_field) {
        file_cmp_order = -file_cmp_order; // revert sort order
    } else {
        file_cmp_field = new_cmp_field; // change file cmp order to new field
        file_cmp_order = 1;
    }
    
    int sort_type = file_cmp_order == 1 ? XmSORT_ASCENDING : XmSORT_DESCENDING;
    XmLGridSetSort(data->grid, file_cmp_field, sort_type);
    
    qsort(data->files, data->filecount, sizeof(FileElm), filecmp);
    
    // refresh widget
    filedialog_update_dir(data, NULL);
} 

void dirlist_activate(Widget w, FileDialogData *data, XmListCallbackStruct *cb)
{
    const char *p = get_path_from_list(data->dirs, data->dircount, cb->item_position-1);
    char *path = set_selected_path(data, p);
    if(path) {
        filedialog_update_dir(data, path);
        PathBarSetPath(data->pathBar, path);
        data->selIsDir = TRUE;
    }    
}

void dirlist_select(Widget w, FileDialogData *data, XmListCallbackStruct *cb)
{
    const char *p = get_path_from_list(data->dirs, data->dircount, cb->item_position-1);
    if(set_selected_path(data, p)) {
        data->selIsDir = TRUE;
    }
}

void filelist_activate(Widget w, FileDialogData *data, XmListCallbackStruct *cb)
{
    const char *p = get_path_from_list(data->files, data->filecount, cb->item_position-1);
    char *path = set_selected_path(data, p);
    if(path) {
        data->selIsDir = False;
        filedialog_ok(w, data, NULL);
    }
}

void filelist_select(Widget w, FileDialogData *data, XmListCallbackStruct *cb)
{
    if(data->type == FILEDIALOG_SAVE) {
        char *name = NULL;
        XmStringGetLtoR(cb->item, XmFONTLIST_DEFAULT_TAG, &name);
        NameSetString(data->name, name);
        char *path = name ? ConcatPath(data->currentPath, name) : NULL;
        XtFree(name);
        filedialog_check_iofilters(data, path);
        XtFree(path);
    } else {
        const char *p = get_path_from_list(data->files, data->filecount, cb->item_position-1);
        char *path = set_selected_path(data, p);
        if(path) {
            filedialog_check_iofilters(data, path);
            data->selIsDir = False;
        }
    }
}
 
static void filedialog_setshowhidden(
        Widget w,
        FileDialogData *data,
        XmToggleButtonCallbackStruct *tb)
{
    data->showHidden = tb->set;
    filedialog_update_dir(data, NULL);
}

static void filedilalog_ok_end(FileDialogData *data)
{
    struct stat s;
    
    if(data->type == FILEDIALOG_OPEN) {
        // check if the file can be opened
        int fd = open(data->selectedPath, O_RDONLY);
        if(fd == -1) {
            FileOpenErrorDialog(data->shell, data->selectedPath);
            return;
        } else {
            close(fd);
        }
        
    } else if(data->type == FILEDIALOG_SAVE && !stat(data->selectedPath, &s) &&
             (!data->file_path || strcmp(data->file_path, data->selectedPath)))
    {
        if(OverrideFileDialog(data->shell, FileName(data->selectedPath)) != 1) {
            return;
        }
    }
    
    data->status = FILEDIALOG_OK;
    data->end = True;
}

static void filedialog_ok(Widget w, FileDialogData *data, XtPointer d)
{
    XmPushButtonCallbackStruct *cb = d;
    if(cb && w != data->name) {
        if(cb->event->type == KeyPress && cb->event->xkey.keycode == 36) {
            return;
        }
    }
     
    if(data->type == FILEDIALOG_SAVE) {
        char *newName = XNETextGetString(data->name);
        if(newName) {
            if(strlen(newName) > 0) {
                data->selectedPath = newName[0] == '/' ? NEditStrdup(newName) : ConcatPath(data->currentPath, newName);
                data->selIsDir = 0;
                filedilalog_ok_end(data);
            }
            XtFree(newName);
        }
    } else if (data->selectedview == VIEW_PLACES && data->selIsDir) {
        int row = XmLGridGetSelectedRow(data->grid);
        FileElm *entry = row >= 0 ? grid_entry(data, row) : NULL;
        if (entry && entry->isDirectory)
            visit_folder(data, entry->path);
    } else if(data->selectedPath) {
        if(!data->selIsDir) {
            filedilalog_ok_end(data);
        }
    }
}

#define DETECT_ENCODING "detect"
static char *default_encodings[] = {
    DETECT_ENCODING,
    "UTF-8",
    "UTF-16",
    "UTF-16BE",
    "UTF-16LE",
    "UTF-32",
    "UTF-32BE",
    "UTF-32LE",
    "ISO8859-1",
    "ISO8859-2",
    "ISO8859-3",
    "ISO8859-4",
    "ISO8859-5",
    "ISO8859-6",
    "ISO8859-7",
    "ISO8859-8",
    "ISO8859-9",
    "ISO8859-10",
    "ISO8859-13",
    "ISO8859-14",
    "ISO8859-15",
    "ISO8859-16",
    NULL
};

static void adjust_enc_settings(FileDialogData *data) {
    /* this should never happen, but make sure it will not do anything */
    if(data->type != FILEDIALOG_SAVE) return;
    
    int encPos;
    XtVaGetValues(data->encoding, XmNselectedPosition, &encPos, NULL);
    
    /*
     * the save file dialog doesn't has the "detect" item
     * the default_encodings index is encPos + 1
     */
    if(encPos > 6) {
        /* no unicode no bom */
        XtSetSensitive(data->bom, False);
        if(GetAutoEnableXattr()) {
            XtVaSetValues(data->xattr, XmNset, 1, NULL);
        }
    } else {
        // UTF-16 or UTF-32 without LE/BE setting will always write a BOM
        // disable data->bom in that case
        // pos1: UTF-16   pos4: UTF-32
        XtSetSensitive(data->bom, !(encPos == 1 || encPos == 4));
        if(encPos > 0) {
            /* enable bom for all non-UTF-8 unicode encodings */
            XtVaSetValues(data->bom, XmNset, 1, NULL);
        }
    }
}

static void filedialog_select_encoding(
        Widget w,
        FileDialogData *data,
        XmComboBoxCallbackStruct *cb)
{
    if(cb->reason == XmCR_SELECT) {
        adjust_enc_settings(data);
    }
}

static int str_has_suffix(const char *str, const char *suffix) {
    size_t str_len = str ? strlen(str) : 0;
    size_t suffix_len = suffix ? strlen(suffix) : 0;
    if(str_len >= suffix_len) {
        const char *str_end = str + str_len - suffix_len;
        int result = memcmp(str_end, suffix, suffix_len) == 0;
        return result;
    }
    return 0;
}

static void filedialog_select_iofilter(
        Widget w,
        FileDialogData *data,
        XmComboBoxCallbackStruct *cb)
{
    if(cb->reason == XmCR_SELECT) {
        if(data->type == FILEDIALOG_SAVE) {
            // remove previous extension
            if(data->selected_filter) {
                // compare current file name extension with selected_filter extension
                char *name = XNETextGetString(data->name);
                size_t name_len = strlen(name);
                if(str_has_suffix(name, data->selected_filter->ext)) {
                    name[name_len - strlen(data->selected_filter->ext)] = 0; // remove ext
                    XNETextSetString(data->name, name);
                }
                XtFree(name);
            }
        }
        
        // get the current filter from the combobox
        int selectedFilterIndex;
        XtVaGetValues(data->iofilter, XmNselectedPosition, &selectedFilterIndex, NULL);
        // index 0 is always '-' no filter
        if(selectedFilterIndex == 0) {
            data->selected_filter = NULL;
        } else {
            // combobox indices are always +1 compared to data->filters indices
            data->selected_filter = data->filters[selectedFilterIndex-1];

            // set extension if the name doesn't already contain the extension
            if(data->name && data->selected_filter->ext) {
                char *name = XNETextGetString(data->name);
                if(!str_has_suffix(name, data->selected_filter->ext)) {
                    size_t name_len = strlen(name);
                    size_t ext_len = strlen(data->selected_filter->ext);
                    size_t newname_len = name_len + ext_len;
                    char *newname = NEditMalloc(newname_len + 1);
                    memcpy(newname, name, name_len);
                    memcpy(newname+name_len, data->selected_filter->ext, ext_len);
                    newname[newname_len] = '\0';
                    XNETextSetString(data->name, newname);
                    NEditFree(newname);
                }
                XtFree(name);
            }
        }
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

static void filedialog_filter(Widget w, FileDialogData *data, XtPointer c)
{
    char *pattern = XNETextGetString(data->filter);
    remember_pattern(pattern);
    /* Explicit Filter also picks up files created since the dialog opened. */
    filedialog_update_dir(data, data->currentPath);
    /* Folders remain available for navigation, but can fill the viewport. */
    if (data->selectedview == VIEW_PLACES && pattern && *pattern && strcmp(pattern, "*")) {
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

static void choose_pattern(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    char *pattern = NULL;
    XtVaGetValues(w, XmNuserData, &pattern, NULL);
    if (pattern) {
        XNETextSetString(data->filter, pattern);
        XNETextSetInsertionPosition(data->filter, XNETextGetLastPosition(data->filter));
        filedialog_filter(w, data, call);
    }
}

static void show_patterns(Widget w, XtPointer client, XtPointer call)
{
    FileDialogData *data = client;
    if (recentPatterns[0])
        XtManageChild(data->recentTitle);
    for (size_t i = 0; i < XtNumber(recentPatterns); i++) {
        Widget item = data->recentItems[i];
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
    data->recentTitle = XmCreateLabel(menu, "Recent", NULL, 0);
    menu_colors(data->recentTitle);
    for (size_t i = 0; i < XtNumber(recentPatterns); i++) {
        Widget item = XmCreatePushButton(menu, "recentPattern", NULL, 0);
        menu_colors(item);
        data->recentItems[i] = item;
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

static void unselect_view(FileDialogData *data)
{
    switch(data->selectedview) {
        case 1: {
            XtUnmanageChild(data->listform);
            XtUnmanageChild(data->filelistcontainer);
            cleanupLists(data);
            break;
        }
        case VIEW_PLACES:
        case VIEW_DETAIL: {
            XtUnmanageChild(data->listform);
            if (data->selectedview == VIEW_PLACES) {
                free_places(data);
            }
            XtUnmanageChild(data->gridcontainer);
            cleanupGrid(data);
            
            // reset sort options and resort files
            file_cmp_field = 0;
            file_cmp_order = 1;
            qsort(data->files, data->filecount, sizeof(FileElm), filecmp);
            
            break;
        }
    }
}

static void select_listview(Widget w, FileDialogData *data, XtPointer u)
{
    unselect_view(data);
    data->selectedview = VIEW_LIST;
    setup_sidebar(data);
    XtManageChild(data->listform);
    XtManageChild(data->filelistcontainer);
    filedialog_update_dir(data, NULL);
    data->pathBar->focus_widget = data->filelist;
    XmProcessTraversal(data->filelist, XmTRAVERSE_CURRENT);
}

static void select_detailview(Widget w, FileDialogData *data, XtPointer u)
{
    unselect_view(data);
    data->selectedview = w == data->placesItem ? VIEW_PLACES : VIEW_DETAIL;
    setup_sidebar(data);
    XmLGridSetSort(data->grid, 0, XmSORT_ASCENDING);
    XtManageChild(data->listform);
    XtManageChild(data->gridcontainer);
    filedialog_update_dir(data, NULL);
    data->pathBar->focus_widget = data->grid;
    XmProcessTraversal(data->grid, XmTRAVERSE_CURRENT);
}

static void select_view(FileDialogData *data)
{
    Widget w;
    switch(data->selectedview) {
        default: return;
        case VIEW_PLACES:
        case VIEW_DETAIL: w = data->grid; break;
        case 1: w = data->filelist; break;
    }
    XmProcessTraversal(w, XmTRAVERSE_CURRENT);
}

static void new_folder(Widget w, FileDialogData *data, XtPointer u)
{
    char fileName[DF_MAX_PROMPT_LENGTH];
    fileName[0] = 0;
    
    int response = DialogF(
            DF_PROMPT,
            data->shell,
            2,
            "Create new directory", "Directory name:",
            fileName,
            "OK",
            "Cancel");
    
    if(response == 2 || strlen(fileName) == 0) {
        return;
    }
    
    char *newFolder = ConcatPath(data->currentPath ? data->currentPath : "", fileName);
    if(mkdir(newFolder, S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH)) {
        DialogF(
                DF_ERR,
                data->shell,
                1,
                "Error creating Directory",
                "Can't create %s:\n%s", "OK",
                newFolder,
                strerror(errno));
    } else {
        char *p = strdup(data->currentPath);
        filedialog_update_dir(data, p);
        free(p);
    }
    free(newFolder);
}

static unsigned int keycodeL;

static void shortcutEH(Widget widget, XtPointer data, XEvent *event, Boolean *dispatch)
{
    FileDialogData *fsb = data;
    if(event->xkey.keycode == keycodeL) {
        PathBarActivateTextfield(fsb->pathBar);
        *dispatch = False;
    }
}

static void createFilterWidgets(FileDialogData *data, const char *current_filter, Widget parent, Arg *args, int n) {
    size_t nfilters;
    IOFilter **filter = GetFilterList(&nfilters);
    data->filters = filter;
    data->nfilters = nfilters;
       
    XmStringTable filterStrTable = NEditCalloc(nfilters+1, sizeof(XmString));
    filterStrTable[0] = XmStringCreateSimple("-");
    for(int i=0;i<nfilters;i++) {
        filterStrTable[i+1] = XmStringCreateLocalized(filter[i]->name);
    }

    XtSetArg(args[n], XmNcolumns, 11); n++;
    XtSetArg(args[n], XmNitemCount, nfilters+1); n++;
    XtSetArg(args[n], XmNitems, filterStrTable); n++;
    data->iofilter = XmCreateDropDownList(parent, "filtercombobox", args, n);
    XtManageChild(data->iofilter);
    for(int i=0;i<nfilters+1;i++) {
        XmStringFree(filterStrTable[i]);
    }
    NEditFree(filterStrTable);
    
    XtAddCallback(
            data->iofilter,
            XmNselectionCallback,
            (XtCallbackProc)filedialog_select_iofilter,
            data);
    
    if(current_filter) {
        XmString xCurrentFilter = XmStringCreateLocalized((char*)current_filter);
        XmComboBoxSelectItem(data->iofilter, xCurrentFilter);
        XmStringFree(xCurrentFilter);
        
        XmComboBoxCallbackStruct cb;
        cb.reason = XmCR_SELECT;
        filedialog_select_iofilter(data->iofilter, data, &cb);
    }
}

static int file_case_cmp(const char *s1, const char *s2) {
    int ret = strcasecmp(s1, s2);
    if(ret != 0) {
        return ret;
    }
    return strcmp(s1, s2);
}

int FileDialog(Widget parent, char *promptString, FileSelection *file, int type, const char *defaultName)
{
    Arg args[32];
    int n = 0;
    XmString str;
    
    int currentEncItem = 0;
    
    if(LastView == -1) {
        LastView = GetPrefFsbView();
        if(LastView < VIEW_LIST || LastView > VIEW_PLACES) {
            LastView = 1;
        }
    }
#ifndef FSB_ENABLE_DETAIL
    if(LastView != VIEW_LIST) {
        LastView = 1;
    }
#endif
    Boolean showHiddenValue = ShowHidden >= 0 ? ShowHidden : GetPrefFsbShowHidden();
    
    switch(GetPrefFsbFileCmp()) {
        default: {
            FileCmp = (FileCmpFunc)strcmp;
            break;
        }
        case 1: {
            FileCmp = (FileCmpFunc)file_case_cmp;
            break;
        }
    }
    
    FileDialogData data;
    memset(&data, 0, sizeof(FileDialogData));
    data.type = type;
    data.file_path = file->path;
    
    file->addwrap = FALSE;
    file->setxattr = FALSE;
    
    Widget dialog = CreateDialogShell(parent, promptString, args, 0);
    AddMotifCloseCallback(dialog, (XtCallbackProc)filedialog_cancel, &data);
    data.shell = dialog;
    
    /* shortcut handler */
    XtAddEventHandler(dialog, KeyPressMask , False,
    	    (XtEventHandler)shortcutEH, &data); 
    
    n = 0;
    XtSetArg(args[n],  XmNautoUnmanage, False); n++;
    Widget form = XmCreateForm(dialog, "form", args, n);
    
    panelColor = dialog_color(form, "#ebe9e5", form->core.background_pixel);
    edgeColor = dialog_color(form, "#ccc8bf", form->core.background_pixel);
    bevelColor = dialog_color(form, "#e5e4df", panelColor);
    highlightColor = dialog_color(form, "#617f9e", BlackPixelOfScreen(XtScreen(form)));
    XtVaSetValues(form, XmNbackground, panelColor, NULL);

    /* upper part of the gui */
     
    n = 0;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNresizable, True); n++;
    XtSetArg(args[n], XmNarrowDirection, XmARROW_UP); n++;
    Widget goUp = XmCreateArrowButton(form, "button", args, n);
    //XtManageChild(goUp);
    XtAddCallback(goUp, XmNactivateCallback,
                 (XtCallbackProc)filedialog_goup, &data);
    
    // View Option Menu
    n = 0;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNshadowThickness, 0); n++;
    Widget viewframe = XmCreateForm(form, "vframe", args, n);
    XtManageChild(viewframe);
    
    XmString v1 = XmStringCreateLocalized("List");
    XmString v2 = XmStringCreateLocalized("Detail");
    
    Widget menu = XmCreatePulldownMenu(viewframe, "menu", NULL, 0);
    
    XmString v3 = XmStringCreateLocalized("Places");
    XtSetArg(args[0], XmNlabelString, v1);
    Widget mitem1 = XmCreatePushButton(menu, "menuitem", args, 1);
    XtSetArg(args[0], XmNlabelString, v2);
    Widget mitem2 = XmCreatePushButton(menu, "menuitem", args, 1);
    XtSetArg(args[0], XmNlabelString, v3);
    data.placesItem = XmCreatePushButton(menu, "menuitem", args, 1);
    menu_colors(menu);
    menu_colors(mitem1);
    menu_colors(mitem2);
    menu_colors(data.placesItem);
    XtManageChild(mitem1);
#ifdef FSB_ENABLE_DETAIL
    XtManageChild(mitem2);
    XtManageChild(data.placesItem);
#endif
    XmStringFree(v1);
    XmStringFree(v2);
    XmStringFree(v3);
    XtAddCallback(data.placesItem, XmNactivateCallback,
            (XtCallbackProc)select_detailview, &data);
    XtAddCallback(
            mitem1,
            XmNactivateCallback,
            (XtCallbackProc)select_listview,
            &data);
    XtAddCallback(
            mitem2,
            XmNactivateCallback,
            (XtCallbackProc)select_detailview,
            &data);
     
    n = 0;
    Widget activeItem = LastView == VIEW_PLACES ? data.placesItem :
            LastView == VIEW_DETAIL ? mitem2 : mitem1;
    XtSetArg(args[n], XmNmenuHistory, activeItem); n++;
    XtSetArg(args[n], XmNsubMenuId, menu); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNmarginHeight, 0); n++;
    XtSetArg(args[n], XmNmarginWidth, 0); n++;
    Widget view = XmCreateOptionMenu(viewframe, "option_menu", args, n);
    XtManageChild(view);
    
    n = 0;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightWidget, view); n++;
    XtSetArg(args[n], XmNmarginHeight, 0); n++;
    XtSetArg(args[n], XmNorientation, XmHORIZONTAL); n++;
    Widget newFolder = XmCreatePushButton(viewframe, "newFolder", args, n);
    XtManageChild(newFolder);
    XtAddCallback(
            newFolder,
            XmNactivateCallback,
            (XtCallbackProc)new_folder,
            &data);
    
    Dimension xh;
    Pixel buttonFg;
    Pixel buttonBg;
    XtVaGetValues(newFolder, XmNheight, &xh, XmNforeground, &buttonFg, XmNbackground, &buttonBg, NULL);
    
    // get rgb value of buttonBg
    memset(&bgColor, 0, sizeof(XColor));
    bgColor.pixel = buttonBg;
    XQueryColor(XtDisplay(newFolder), newFolder->core.colormap, &bgColor);
    
    // init pixmaps after we got the background color
    if(!pixmaps_initialized) {
        initPixmaps(XtDisplay(parent), XtWindow(parent), newFolder->core.screen, newFolder->core.depth);
    }
    
    if(pixmaps_error) {
        XtVaSetValues(newFolder, XmNlabelType, XmSTRING, NULL);
    } else if(xh > 32+BUTTON_EXTRA_SPACE) {
        XtVaSetValues(newFolder, XmNlabelPixmap, newFolderIcon32, NULL);
    } else if(xh > 24+BUTTON_EXTRA_SPACE) {
        XtVaSetValues(newFolder, XmNlabelPixmap, newFolderIcon24, NULL);
    } else {
        XtVaSetValues(newFolder, XmNlabelPixmap, newFolderIcon16, NULL);
    }
    
    load_places_art(form);
    shade_button(newFolder);
    // pathbar
    n = 0;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNleftWidget, goUp); n++;
    XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNrightWidget, viewframe); n++;
    XtSetArg(args[n], XmNrightOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNshadowThickness, 0); n++;
    Widget pathBarFrame = XmCreateFrame(form, "pathbar_frame", args, n);
    XtManageChild(pathBarFrame);
    data.pathBar = CreatePathBar(pathBarFrame, args, 0);
    data.pathBar->updateDir = (updatedir_callback)filedialog_update_dir;
    data.pathBar->updateDirData = &data;
    XtVaSetValues(data.pathBar->widget, XmNbackground, form->core.background_pixel, NULL);
    XtManageChild(data.pathBar->widget);
    
    /* lower part */
    n = 0;
    str = XmStringCreateLocalized(type == FILEDIALOG_OPEN ? "Open" : "Save");
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNbottomOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNtopOffset, WIDGET_SPACING * 2); n++;
    XtSetArg(args[n], XmNlabelString, str); n++;
    XtSetArg(args[n], XmNwidth, 85); n++;
    XtSetArg(args[n], XmNheight, 32); n++;
    XtSetArg(args[n], XmNrecomputeSize, False); n++;
    data.okBtn = XmCreatePushButton(form, "filedialog_open", args, n);
    XtManageChild(data.okBtn);
    XmStringFree(str);
    XtAddCallback(data.okBtn, XmNactivateCallback,
                 (XtCallbackProc)filedialog_ok, &data);
    
    n = 0;
    str = XmStringCreateLocalized("Cancel");
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNbottomOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNlabelString, str); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNrightWidget, data.okBtn); n++;
    XtSetArg(args[n], XmNrightOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNwidth, 85); n++;
    XtSetArg(args[n], XmNheight, 32); n++;
    XtSetArg(args[n], XmNrecomputeSize, False); n++;
    Widget cancelBtn = XmCreatePushButton(form, "filedialog_cancel", args, n);
    XtManageChild(cancelBtn);
    shade_button(data.okBtn);
    shade_button(cancelBtn);
    XmStringFree(str);
    XtAddCallback(cancelBtn, XmNactivateCallback,
                 (XtCallbackProc)filedialog_cancel, &data);
    
    /* The fields, lists and grid handle Return themselves. A form default
     * also makes Motif redraw an extra frame whenever focus moves. */
    XtVaSetValues(form, XmNcancelButton, cancelBtn, NULL);
    
    n = 0;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNbottomWidget, data.okBtn); n++;
    XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightOffset, 1); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightOffset, 1); n++;
    Widget separator = XmCreateSeparator(form, "ofd_separator", args, n);
    XtManageChild(separator);
    
    Widget bottomWidget = separator;
    
    if(type == FILEDIALOG_SAVE) { 
        if(file->extraoptions) {
            n = 0;
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, separator); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNrightOffset, WINDOW_SPACING); n++;
            createFilterWidgets(&data, file->filter, form, args, n);

            n = 0;
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, separator); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
            XtSetArg(args[n], XmNrightAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNrightWidget, data.iofilter); n++;
            XtSetArg(args[n], XmNrightOffset, WIDGET_SPACING); n++;
            //XtSetArg(args[n], XmNtopAttachment, XmATTACH_OPPOSITE_WIDGET); n++;
            //XtSetArg(args[n], XmNtopWidget, data.iofilter); n++;
            data.name = XNECreateText(form, "textfield", args, n);
            XtManageChild(data.name);
            XtAddCallback(data.name, XmNactivateCallback,
                     (XtCallbackProc)filedialog_ok, &data);
            if(defaultName) {
                XNETextSetString(data.name, (char*)defaultName);
            }

            n = 0;
            str = XmStringCreateSimple("Filter");
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, data.name); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNleftAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNleftWidget, data.name); n++;
            XtSetArg(args[n], XmNleftOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNlabelString, str); n++;
            Widget filterLabel = XmCreateLabel(form, "label", args, n);
            XtManageChild(filterLabel);
            XmStringFree(str);

            n = 0;
            str = XmStringCreateSimple("New File Name");
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, data.name); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
            XtSetArg(args[n], XmNlabelString, str); n++;
            Widget nameLabel = XmCreateLabel(form, "label", args, n);
            XtManageChild(nameLabel);
            XmStringFree(str);

            n = 0;
            str = XmStringCreateSimple("Add line breaks where wrapped");
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, nameLabel); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
            XtSetArg(args[n], XmNmnemonic, 'A'); n++;
            XtSetArg(args[n], XmNlabelString, str); n++;
            data.wrap = XmCreateToggleButton(form, "addWrap", args, n);
            XtManageChild(data.wrap);
            XmStringFree(str);

            Widget formatBtns = CreateFormatButtons(
                    form,
                    data.wrap,
                    file->format,
                    &data.unixFormat,
                    &data.dosFormat,
                    &data.macFormat);

            bottomWidget = formatBtns;
        } else {
            n = 0;
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, separator); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
            XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNrightOffset, WINDOW_SPACING); n++;
            //XtSetArg(args[n], XmNtopAttachment, XmATTACH_OPPOSITE_WIDGET); n++;
            //XtSetArg(args[n], XmNtopWidget, data.iofilter); n++;
            data.name = XNECreateText(form, "textfield", args, n);
            XtManageChild(data.name);
            XtAddCallback(data.name, XmNactivateCallback,
                     (XtCallbackProc)filedialog_ok, &data);
            if(defaultName) {
                XNETextSetString(data.name, (char*)defaultName);
            }
            
            n = 0;
            str = XmStringCreateSimple("New File Name");
            XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
            XtSetArg(args[n], XmNbottomWidget, data.name); n++;
            XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
            XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
            XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
            XtSetArg(args[n], XmNlabelString, str); n++;
            Widget nameLabel = XmCreateLabel(form, "label", args, n);
            XtManageChild(nameLabel);
            XmStringFree(str);
            
            bottomWidget = nameLabel;
        } 
    }
    
    n = 0;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNbottomWidget, bottomWidget); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNorientation, XmHORIZONTAL); n++;
    Widget enc = XmCreateRowColumn(form, "enc", args, n);
    XtManageChild(enc);
    
    if(file->extraoptions) {
        n = 0;
        str = XmStringCreateSimple("Encoding:");
        XtSetArg(args[n], XmNlabelString, str); n++;
        Widget encLabel = XmCreateLabel(enc, "label", args, n);
        XtManageChild(encLabel);
        XmStringFree(str);

        n = 0;
        int arraylen = 22;
        
        // TODO: code dup of encoding list generation (window.c)
        
        const char *encStr;
        XmStringTable encodings = NEditCalloc(arraylen, sizeof(XmString));
        /* skip the "detect" item on type == save */
        int skip = type == FILEDIALOG_OPEN ? 0 : 1;
        char *defEncoding = type == FILEDIALOG_OPEN ? NULL : file->encoding;
        int hasDef = 0;
        int i;
        for(i=skip;(encStr=default_encodings[i]);i++) {
            if(i >= arraylen) {
                arraylen *= 2;
                encodings = NEditRealloc(encodings, arraylen * sizeof(XmString));
            }
            encodings[i] = XmStringCreateSimple((char*)encStr);
            if(defEncoding) {
                if(!strcasecmp(defEncoding, encStr)) {
                    hasDef = 1;
                    defEncoding = NULL;
                }
            }
        }
        if(skip == 1 && !hasDef && file->encoding) {
            /* Current encoding is not in the list of
             * default encodings
             * Add an extra item at pos 0 for the current encoding
             */
            encodings[0] = XmStringCreateSimple(file->encoding);
            currentEncItem = 1;
            skip = 0;
        }
        XtSetArg(args[n], XmNcolumns, 11); n++;
        XtSetArg(args[n], XmNitemCount, i-skip); n++;
        XtSetArg(args[n], XmNitems, encodings+skip); n++;
        data.encoding = XmCreateDropDownList(enc, "combobox", args, n);
        XtManageChild(data.encoding);
        for(int j=0;j<i;j++) {
            XmStringFree(encodings[j]);
        }
        NEditFree(encodings);
        
        if(file->encoding) {
            char *encStr = NEditStrdup(file->encoding);
            size_t encLen = strlen(encStr);
            for(int i=0;i<encLen;i++) {
                encStr[i] = toupper(encStr[i]);
            }
            str = XmStringCreateSimple(encStr);
            XmComboBoxSelectItem(data.encoding, str);
            XmStringFree(str);
            NEditFree(encStr);
        }
        
        /* bom and xattr option */
        if(type == FILEDIALOG_SAVE) {
            /* only the save file dialog needs an encoding select callback */
            XtAddCallback(
                    data.encoding,
                    XmNselectionCallback,
                    (XtCallbackProc)filedialog_select_encoding,
                    &data);
            
            n = 0;
            str = XmStringCreateSimple("Write BOM");
            XtSetArg(args[n], XmNlabelString, str); n++;
            XtSetArg(args[n], XmNset, file->writebom); n++;
            data.bom = XmCreateToggleButton(enc, "togglebutton", args, n);
            XtManageChild(data.bom);
            XmStringFree(str);
            
            n = 0;
            str = XmStringCreateSimple("Store encoding in extended attribute");
            XtSetArg(args[n], XmNlabelString, str); n++;
            data.xattr = XmCreateToggleButton(enc, "togglebutton", args, n);
            XtManageChild(data.xattr);
            XmStringFree(str);
        } else {
            // FILEDIALOG_OPEN
            n = 0;
            XmString str = XmStringCreateSimple("Filter");
            XtSetArg(args[n], XmNlabelString, str); n++;
            Widget filterLabel = XmCreateLabel(enc, "filter_label", args, n);
            XtManageChild(filterLabel);
            XmStringFree(str);
            
            createFilterWidgets(&data, file->filter, enc, args, 0);
        }
        
    }
    
    /* One compact row below the listing. */
    Widget filterform = XtVaCreateManagedWidget("filterform", xmFormWidgetClass, form,
            XmNbottomAttachment, XmATTACH_WIDGET, XmNbottomWidget, enc,
            XmNbottomOffset, WIDGET_SPACING, XmNleftAttachment, XmATTACH_FORM,
            XmNleftOffset, WINDOW_SPACING, XmNrightAttachment, XmATTACH_FORM,
            XmNrightOffset, WINDOW_SPACING, NULL);
    data.addPlace = XtVaCreateWidget("+", xmPushButtonWidgetClass, filterform,
            XmNleftAttachment, XmATTACH_FORM, XmNtopAttachment, XmATTACH_FORM,
            XmNwidth, 32, XmNheight, 32, XmNrecomputeSize, False, NULL);
    data.removePlace = XtVaCreateWidget("-", xmPushButtonWidgetClass, filterform,
            XmNleftAttachment, XmATTACH_WIDGET, XmNleftWidget, data.addPlace,
            XmNleftOffset, 4, XmNtopAttachment, XmATTACH_FORM,
            XmNwidth, 32, XmNheight, 32, XmNrecomputeSize, False, NULL);
    if (plusIcon.image)
        XtVaSetValues(data.addPlace, XmNlabelType, XmPIXMAP, XmNlabelPixmap, plusIcon.image, NULL);
    if (minusIcon.image)
        XtVaSetValues(data.removePlace, XmNlabelType, XmPIXMAP, XmNlabelPixmap, minusIcon.image, NULL);
    shade_button(data.addPlace);
    shade_button(data.removePlace);
    XtAddCallback(data.addPlace, XmNactivateCallback, edit_place, &data);
    XtAddCallback(data.removePlace, XmNactivateCallback, edit_place, &data);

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
    data.patternLabel = patternLabel;
    XtSetArg(args[n], XmNleftWidget, patternLabel); n++;
    XtSetArg(args[n], XmNleftOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNhighlightThickness, 1); n++;
    data.filter = XNECreateText(filterform, "filedialog_filter_textfield", args, n);
    XmStringFree(str);
    Widget filterButton = pattern_menu(filterform, &data);

    str = XmStringCreateLocalized("show hidden");
    Widget showHidden = XtVaCreateManagedWidget("showHidden", xmToggleButtonWidgetClass,
            filterform, XmNlabelString, str, XmNtopAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_FORM,
            XmNset, showHiddenValue, NULL);
    XmStringFree(str);
    XtAddCallback(showHidden, XmNvalueChangedCallback,
            (XtCallbackProc)filedialog_setshowhidden, &data);
    data.showHidden = showHiddenValue;
    XtVaSetValues(filterButton, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, showHidden, XmNrightOffset, WIDGET_SPACING, NULL);
    XtVaSetValues(data.filter, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, filterButton, XmNrightOffset, WIDGET_SPACING, NULL);
    XtManageChild(filterButton);
    XtManageChild(data.filter);
    XtAddCallback(data.filter, XmNactivateCallback, (XtCallbackProc)filedialog_filter, &data);
    XNETextSetString(data.filter, LastFilter ? LastFilter : "*");
    XtFree(LastFilter);
    LastFilter = NULL;

    /* middle */
    data.selectedview = LastView;
    
    // form for dir/file lists
    n = 0;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNtopWidget, pathBarFrame); n++;
    XtSetArg(args[n], XmNtopOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNbottomWidget, filterform); n++;
    XtSetArg(args[n], XmNleftOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNrightOffset, WINDOW_SPACING); n++;
    XtSetArg(args[n], XmNbottomOffset, WIDGET_SPACING); n++;
    int width = 580, height = 400;
    if (LastView == VIEW_PLACES) {
        int maxWidth = WidthOfScreen(XtScreen(form)) - 64;
        int maxHeight = HeightOfScreen(XtScreen(form)) -
                (type == FILEDIALOG_SAVE ? 400 : 280);
        width = maxWidth < 800 ? maxWidth : 800;
        height = maxHeight < 550 ? maxHeight : 550;
        if (width < 400) width = 400;
        if (height < 160) height = 160;
    }
    XtSetArg(args[n], XmNwidth, width); n++;
    XtSetArg(args[n], XmNheight, height); n++;
    data.listform = XmCreateForm(form, "fds_listform", args, n); 
    
    data.sidebarWidth = 150;
    data.divider = XtVaCreateWidget("placesDivider", xmSeparatorWidgetClass,
            data.listform, XmNorientation, XmVERTICAL,
            XmNseparatorType, XmSHADOW_ETCHED_IN,
            XmNwidth, DIVIDER_WIDTH, XmNleftAttachment, XmATTACH_FORM,
            XmNtopAttachment, XmATTACH_FORM, XmNbottomAttachment, XmATTACH_FORM,
            NULL);
    XtAddEventHandler(data.divider, ButtonPressMask | Button1MotionMask |
            EnterWindowMask, False, sidebar_event, &data);
    XtAddEventHandler(data.listform, StructureNotifyMask, False, sidebar_event, &data);

    // dir/file lists
    n = 0;
    str = XmStringCreateLocalized("Directories");
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNlabelString, str); n++;
    Widget lsDirLabel = XmCreateLabel(data.listform, "label", args, n);
    XtManageChild(lsDirLabel);
    XmStringFree(str);
    
    n = 0;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNtopWidget, lsDirLabel); n++;
    XtSetArg(args[n], XmNtopOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_POSITION); n++;
    XtSetArg(args[n], XmNrightPosition, 35); n++;
    data.dirlist = XmCreateScrolledList(data.listform, "dirlist", args, n);
    Dimension w, h;
    XtMakeResizeRequest(data.dirlist, 150, 200, &w, &h);
    XtManageChild(data.dirlist);
    XtAddCallback(
            data.dirlist,
            XmNdefaultActionCallback,
            (XtCallbackProc)dirlist_activate,
            &data); 
    XtAddCallback(
            data.dirlist,
            XmNbrowseSelectionCallback,
            (XtCallbackProc)dirlist_select,
            &data);
    XtAddEventHandler(data.dirlist, KeyPressMask, False, listKeyPressEH, &data);
    
    n = 0;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNtopWidget, lsDirLabel); n++;
    XtSetArg(args[n], XmNtopOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNleftWidget, data.dirlist); n++;
    XtSetArg(args[n], XmNleftOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNshadowThickness, 0); n++;
    data.filelistcontainer = XmCreateFrame(data.listform, "filelistframe", args, n);
    //XtManageChild(data.filelistcontainer);
    
    data.filelist = XmCreateScrolledList(data.filelistcontainer, "filelist", NULL, 0);
    XtManageChild(data.filelist);
    XtAddCallback(
            data.filelist,
            XmNdefaultActionCallback,
            (XtCallbackProc)filelist_activate,
            &data); 
    XtAddCallback(
            data.filelist,
            XmNbrowseSelectionCallback,
            (XtCallbackProc)filelist_select,
            &data);
    XtAddEventHandler(data.filelist, KeyPressMask, False, listKeyPressEH, &data);
     
    // Detail FileList
    // the detail view shares widgets with the list view
    // switching between list and detail view only changes
    // filelistcontainer <-> gridcontainer
    n = 0;
    XtSetArg(args[n], XmNrightAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNtopWidget, lsDirLabel); n++;
    XtSetArg(args[n], XmNtopOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNleftWidget, data.dirlist); n++;
    XtSetArg(args[n], XmNleftOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNshadowThickness, 0); n++;
    data.gridcontainer = XmCreateFrame(data.listform, "gridcontainer", args, n);
    //XtManageChild(data.gridcontainer);
    
    n = 0;
    XtSetArg(args[n], XmNcolumns, 3); n++;
    XtSetArg(args[n], XmNheadingColumns, 0); n++;
    XtSetArg(args[n], XmNheadingRows, 1); n++;
    XtSetArg(args[n], XmNallowColumnResize, 1); n++;
    XtSetArg(args[n], XmNsimpleHeadings, "Name|Size|Last Modified"); n++;
    XtSetArg(args[n], XmNhorizontalSizePolicy, XmCONSTANT); n++;
    
    data.grid = XmLCreateGrid(data.gridcontainer, "grid", args, n);
    XmLGridSetIgnoreModifyVerify(data.grid, True);
    int sort_type = file_cmp_order == 1 ? XmSORT_ASCENDING : XmSORT_DESCENDING;
    XmLGridSetSort(data.grid, file_cmp_field, sort_type);  
    XtManageChild(data.grid);
    
    // get the XmList background color
    const char *cellBg = "white";
    XrmValue value;
    char *resourceType = NULL;
    
    // Get the resource value from the resource database
    if(XrmGetResource(XtDatabase(XtDisplay(data.grid)), "XmList.background", NULL, &resourceType, &value)) {
        if(!strcmp(resourceType, "String")) {
            cellBg = value.addr;
        }
    }
    
    XtVaSetValues(
            data.grid,
            XmNcellDefaults, True,
            XtVaTypedArg, XmNblankBackground, XmRString, cellBg, strlen(cellBg),
            XtVaTypedArg, XmNcellBackground, XmRString, cellBg, strlen(cellBg),
            NULL);
    
    //XmLGridSetStrings(data.grid, "Name|Size|Last Modified");
    XtAddCallback(data.grid, XmNresizeCallback, grid_resized, &data);
    XtAddCallback(data.grid, XmNselectCallback, (XtCallbackProc)grid_select, &data);
    XtAddCallback(data.grid, XmNactivateCallback, (XtCallbackProc)grid_activate, &data);
    XtAddCallback(data.grid, XmNheaderClickCallback, (XtCallbackProc)grid_header_clicked, &data);
    XtAddCallback(data.grid, XmNgridKeyPressedCallback, (XtCallbackProc)grid_key_pressed, &data);
    
       
    n = 0;
    str = XmStringCreateLocalized("Files");
    XtSetArg(args[n], XmNleftAttachment, XmATTACH_WIDGET); n++;
    XtSetArg(args[n], XmNleftWidget, data.dirlist); n++;
    XtSetArg(args[n], XmNleftOffset, WIDGET_SPACING); n++;
    XtSetArg(args[n], XmNbottomAttachment, XmATTACH_OPPOSITE_WIDGET); n++;
    XtSetArg(args[n], XmNbottomWidget, lsDirLabel); n++;
    XtSetArg(args[n], XmNtopAttachment, XmATTACH_FORM); n++;
    XtSetArg(args[n], XmNlabelString, str); n++;
    Widget lsFileLabel = XmCreateLabel(data.listform, "label", args, n);
    XtManageChild(lsFileLabel);
    XmStringFree(str);
    
    data.shortcuts = XtVaCreateWidget("shortcuts", xmlGridWidgetClass, data.listform,
            XmNtopAttachment, XmATTACH_FORM, XmNbottomAttachment, XmATTACH_FORM,
            XmNleftAttachment, XmATTACH_FORM, XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, data.divider, XmNcolumns, 1, XmNheadingRows, 1,
            XmNsimpleHeadings, "Places", XmNhorizontalSizePolicy, XmCONSTANT,
            XmNautoSelect, False, XmNsingleClickActivation, True, XmNiconSpacing, 4,
            NULL);
    XtAddCallback(data.shortcuts, XmNactivateCallback, shortcut_activate, &data);
    XtAddCallback(data.shortcuts, XmNresizeCallback, shortcut_resize, &data);
    XtAddCallback(data.shortcuts, XmNcellDrawCallback, draw_heading, &data);
    XtAddCallback(data.grid, XmNcellDrawCallback, draw_heading, &data);
    decorate_dialog(form);
    mark_sliders(data.grid);
    mark_sliders(data.shortcuts);
    mark_sliders(XtParent(data.dirlist));
    mark_sliders(XtParent(data.filelist));
    Widget fields[] = {data.filter, data.name, data.pathBar->textfield};
    for (size_t i = 0; i < XtNumber(fields); i++)
        if (fields[i])
            XtVaSetValues(fields[i], XmNtopShadowColor, bevelColor,
                    XmNbottomShadowColor, edgeColor, XmNshadowThickness, 1,
                    XmNbackground, WhitePixelOfScreen(XtScreen(form)),
                    XmNforeground, BlackPixelOfScreen(XtScreen(form)),
                    XmNhighlightColor, highlightColor, NULL);
    menu_colors(view);
    menu_colors(XmOptionButtonGadget(view));
    XtVaSetValues(XmOptionButtonGadget(view), XmNshadowThickness, 1,
            XmNtopShadowColor, WhitePixelOfScreen(XtScreen(form)),
            XmNbottomShadowColor, edgeColor, NULL);
    XtVaSetValues(data.shortcuts, XmNshadowThickness, 1, XmNtopShadowColor, edgeColor,
            XmNbottomShadowColor, edgeColor, NULL);
    XtVaSetValues(data.grid, XmNshadowThickness, 1, XmNtopShadowColor, edgeColor,
            XmNbottomShadowColor, edgeColor, NULL);
    data.pathFrame = pathBarFrame;
    data.filterForm = filterform;
    data.options = enc;
    data.dirLabel = lsDirLabel;
    data.fileLabel = lsFileLabel;
    setup_sidebar(&data);
    Widget focus = NULL;
    switch(data.selectedview) {
        case 1: XtManageChild(data.listform); XtManageChild(data.filelistcontainer); focus = data.filelist; break;
        case VIEW_PLACES:
        case VIEW_DETAIL: XtManageChild(data.listform); XtManageChild(data.gridcontainer); focus = data.grid; break;
    }
    if(data.type == FILEDIALOG_SAVE) {
        focus = data.name;
    }
    data.pathBar->focus_widget = focus;
     
    if(file->path) {
        char *defDir = ParentPath(file->path);
        filedialog_update_dir(&data, defDir);
        PathBarSetPath(data.pathBar, defDir);
        NEditFree(defDir);
        
        XNETextSetString(data.name, FileName(file->path));
    } else {
        char *defDirStr = GetDefaultDirectoryStr();
        char *defDir = defDirStr ? defDirStr : getenv("HOME");
        
        filedialog_update_dir(&data, defDir);
        PathBarSetPath(data.pathBar, defDir);
    }
    
    //init_container_size(&data);
     
    /* event loop */
    keycodeL = XKeysymToKeycode(XtDisplay(dialog), XStringToKeysym("L"));
    XtGrabKey(
            dialog,
            keycodeL,
            ControlMask,
            True,
            GrabModeAsync,
            GrabModeAsync);
    ManageDialogCenteredOnPointer(form);
    
    XmProcessTraversal(focus, XmTRAVERSE_CURRENT);
    
    XtAppContext app = XtWidgetToApplicationContext(dialog);
    while(!data.end && !XtAppGetExitFlag(app)) {
        XEvent event;
        XtAppNextEvent(app, &event);
        XtDispatchEvent(&event);
    }
    
    // remember filter string
    LastFilter = XNETextGetString(data.filter);
    if(LastFilter) {
        if(strlen(LastFilter) == 0) {
            XtFree(LastFilter);
            LastFilter = NULL;
        }
    }
    
    LastView = data.selectedview;
    ShowHidden = data.showHidden;
    
    if(data.selectedPath && !data.selIsDir && data.status == FILEDIALOG_OK) {
        file->path = data.selectedPath;
        data.selectedPath = NULL;
        
        file->filter = data.selected_filter ? NEditStrdup(data.selected_filter->name) : NULL;
        
        if(file->extraoptions) {
            int encPos;
            XtVaGetValues(data.encoding, XmNselectedPosition, &encPos, NULL);
            if(type == FILEDIALOG_OPEN) {
                if(encPos > 0) {
                    /* index 0 is the "detect" item which is not a valid 
                       encoding string that can be used later */
                    file->encoding = default_encodings[encPos];
                }
            } else {
                if(currentEncItem) {
                    /* first item is the current encoding that is not 
                     * in default_encodings */
                    if(encPos > 0) {
                        file->encoding = default_encodings[encPos];
                    }
                } else {
                    /* first item is "UTF-8" */
                    file->encoding = default_encodings[encPos+1];
                }
            }
        }
        
        if(type == FILEDIALOG_SAVE) {
            int bomVal = 0;
            int xattrVal = 0;
            int wrapVal = 0;
            if(data.bom) {
                XtVaGetValues(data.bom, XmNset, &bomVal, NULL);
            }
            if(data.xattr) {
                XtVaGetValues(data.xattr, XmNset, &xattrVal, NULL);
            }
            if(data.wrap) {
                XtVaGetValues(data.wrap, XmNset, &wrapVal, NULL);
            }
            
            file->writebom = bomVal;
            file->setxattr = xattrVal;
            file->addwrap = wrapVal;
            
            
            if(data.unixFormat) {
                int formatVal = 0;
                XtVaGetValues(data.unixFormat, XmNset, &formatVal, NULL);
                if(formatVal) {
                    file->format = UNIX_FILE_FORMAT;
                } else {
                    XtVaGetValues(data.dosFormat, XmNset, &formatVal, NULL);
                    if(formatVal) {
                        file->format = DOS_FILE_FORMAT;
                    } else {
                        XtVaGetValues(data.macFormat, XmNset, &formatVal, NULL);
                        if(formatVal) {
                            file->format = MAC_FILE_FORMAT;
                        }
                    }
                }
            } else {
                file->format = 0;
            }
        }
    } else {
        data.status = FILEDIALOG_CANCEL;
        NEditFree(data.selectedPath);
    }
   
    /* Xt can defer destruction until the outer event dispatch returns.
     * Pending exposes must not use the render tables or stack-local data
     * after FileDialog returns. Detach before deleting any rows. */
    XtUnmapWidget(dialog);
    XtRemoveCallback(data.grid, XmNcellDrawCallback, draw_heading, &data);
    XtRemoveCallback(data.shortcuts, XmNcellDrawCallback, draw_heading, &data);
    XtRemoveCallback(data.grid, XmNresizeCallback, grid_resized, &data);
    XtRemoveCallback(data.shortcuts, XmNresizeCallback, shortcut_resize, &data);
    XtRemoveEventHandler(data.listform, StructureNotifyMask, False, sidebar_event, &data);
    XtRemoveEventHandler(data.divider, ButtonPressMask | Button1MotionMask |
            EnterWindowMask, False, sidebar_event, &data);
    free_places(&data);
    free_places_style(&data);
    filedialog_cleanup_filedata(&data);
    PathBarDestroy(data.pathBar);
    NEditFree(data.currentPath);
    XtDestroyWidget(dialog);
    return data.status;
}

const char ** FileDialogDefaultEncodings(void) {
    return (const char **)default_encodings;
}

char* FileDialogGetFilter(void) {
    return NEditStrdup(LastFilter ? LastFilter : "*");
}

void FileDialogSetFilter(const char *filterStr) {
    NEditFree(LastFilter);
    LastFilter = filterStr ? NEditStrdup(filterStr) : NULL;
}

void FileDialogResetSettings(void) {
    LastView = -1;
    ShowHidden = -1;
}
