WindowInfo *CreateWindow(const char *name, char *geometry, int iconic, 
        EditorInfo *editorInfo)
{
    Widget winShell, mainWin, menuBar, pane, text, stats, statsAreaForm;
    Widget closeTabBtn, tabForm;
    WindowInfo *window;
    Pixel bgpix, fgpix;
    Arg al[20];
    int ac;
    XmString s1;
    XmFontList statsFontList;
    WindowInfo *win;
    char newGeometry[MAX_GEOM_STRING_LEN];
    unsigned int rows, cols;
    int x = 0, y = 0, bitmask, showTabBar, state;
    
    // Before creating any UI widgets, load custom color profile X resources 
    ColorProfile *colorProfile = GetDefaultColorProfile();
    if(!colorProfile->db) {
        LoadColorProfileResources(TheDisplay, colorProfile);
    }
    XrmSetDatabase(TheDisplay, colorProfile->db);
    
    /* Allocate some memory for the new window data structure */
    window = (WindowInfo *)NEditMalloc(sizeof(WindowInfo));
    window->opened = False;
    window->colorProfile = colorProfile;
    window->wrapModeNoneForced = False;
    
    /* initialize window structure */
    /* + Schwarzenberg: should a 
      memset(window, 0, sizeof(WindowInfo));
         be added here ?
    */
    window->fileChanged = FALSE;       
    window->filenameSet = FALSE;       
    strncpy(window->filename, name, MAXPATHLEN);    
    window->undo = NULL;      
    window->redo = NULL;      
    window->autoSaveCharCount = 0;    
    window->autoSaveOpCount = 0;      
    window->undoOpCount = 0;      
    window->undoMemUsed = 0;      
    window->autoSave = GetPrefAutoSave();     
    window->saveOldVersion = GetPrefSaveOldVersion();
    window->overstrike = False;      
    CLEAR_ALL_LOCKS(window->lockReasons);     
    window->fileMode = 0;     
    window->fileUid = 0;     
    window->fileGid = 0;     
    window->fileFormat = UNIX_FILE_FORMAT;     
    window->lastModTime = 0;     
    window->fileMissing = True;      
    window->device = 0;      
    window->inode = 0;     
    window->saveOldVersion = GetPrefSaveOldVersion();
    window->autoSave = GetPrefAutoSave();     
    window->smartIndentData = NULL;
    window->fileClosedAtom = None;

    if(editorInfo) {
        /* share editorInfo among clones */
        window->editorInfo = editorInfo;
    }
    else {
        window->editorInfo = (EditorInfo *)NEditMalloc(sizeof(EditorInfo));
        window->editorInfo->master = window;    
        window->editorInfo->indentStyle = GetPrefAutoIndent(PLAIN_LANGUAGE_MODE);
        window->editorInfo->wrapMode = GetPrefWrap(PLAIN_LANGUAGE_MODE);
        window->editorInfo->ignoreModify = FALSE;
        window->editorInfo->flashTimeoutID = 0;
        window->editorInfo->showMatchingStyle = GetPrefShowMatching();
        window->editorInfo->matchSyntaxBased = GetPrefMatchSyntaxBased();
    }
    
    window->nextSlave = NULL;
    window->replaceDlog = NULL;
    window->replaceText = NULL;
    window->replaceWithText = NULL;
    window->replaceWordToggle = NULL;
    window->replaceCaseToggle = NULL;
    window->replaceRegexToggle = NULL;
    window->findDlog = NULL;
    window->findText = NULL;
    window->findWordToggle = NULL;
    window->findCaseToggle = NULL;
    window->findRegexToggle = NULL;
    window->replaceMultiFileDlog = NULL;
    window->replaceMultiFilePathBtn = NULL;
    window->replaceMultiFileList = NULL;
    window->multiFileReplSelected = FALSE;
    window->multiFileBusy = FALSE;
    window->writableWindows = NULL;
    window->nWritableWindows = 0;
    
    window->encErrors = NULL;
    window->numEncErrors = 0;
    window->posEncErrors = 0;
    
    window->encoding[0] = '\0';
    window->filter = NULL;
    const char *default_encoding = GetPrefDefaultCharset();
    if(default_encoding) {
        size_t defenc_len = strlen(default_encoding);
        if(strlen(default_encoding) < MAX_ENCODING_LENGTH) {
            memcpy(window->encoding, default_encoding, defenc_len+1);
        }
    }
    
    window->bom = FALSE;
    window->undo_batch_begin = NULL;
    window->undo_batch_count = 0;
    window->undo_op_batch_size = 0;
    window->nPanes = 0;

    window->showStats = GetPrefStatsLine();
    window->showISearchLine = GetPrefISearchLine();
    window->showLineNumbers = GetPrefLineNums();
    window->showInfoBar = False;
    window->showRightMargin = GetPrefShowRightMargin();
    window->rightMargin = GetPrefRightMargin();
    window->highlightSyntax = GetPrefHighlightSyntax();
    window->highlightCursorLine = GetPrefHighlightCursorLine();
    window->indentRainbow = GetPrefIndentRainbow();
    window->indentRainbowColors = NEditStrdup(GetPrefIndentRainbowColors());
    window->ansiColors = GetPrefAnsiColors();
    window->backlightCharTypes = NULL;
    window->backlightChars = GetPrefBacklightChars();
    if (window->backlightChars) {
        char *cTypes = GetPrefBacklightCharTypes();
        if (cTypes && window->backlightChars) {
            if ((window->backlightCharTypes = (char*)NEditMalloc(strlen(cTypes) + 1)))
                strncpy(window->backlightCharTypes, cTypes, strlen(cTypes) + 1);
        }
    }
    window->modeMessageDisplayed = FALSE;
    window->modeMessage = NULL;
    window->windowMenuValid = FALSE;
    window->wasSelected = FALSE;

    strncpy(window->fontName, GetPrefFontName(), MAX_FONT_LEN);
    strncpy(window->italicFontName, GetPrefItalicFontName(), MAX_FONT_LEN);
    strncpy(window->boldFontName, GetPrefBoldFontName(), MAX_FONT_LEN);
    strncpy(window->boldItalicFontName, GetPrefBoldItalicFontName(), MAX_FONT_LEN);
    window->colorDialog = NULL;
    window->font = FontRef(GetPrefFont());
    window->italicFont = FontRef(GetPrefItalicFont());
    window->boldFont = FontRef(GetPrefBoldFont());
    window->boldItalicFont = FontRef(GetPrefBoldItalicFont());
    window->resizeOnFontChange = True;
    window->zoom = 0;
    
    window->fontDialog = NULL;
    window->nMarks = 0;
    window->markTimeoutID = 0;
    window->highlightData = NULL;
    window->shellCmdData = NULL;
    window->macroCmdData = NULL;
    window->languageMode = PLAIN_LANGUAGE_MODE;
    window->iSearchHistIndex = 0;
    window->iSearchStartPos = -1;
    window->replaceLastRegexCase   = TRUE;
    window->replaceLastLiteralCase = FALSE;
    window->iSearchLastRegexCase   = TRUE;
    window->iSearchLastLiteralCase = FALSE;
    window->findLastRegexCase      = TRUE;
    window->findLastLiteralCase    = FALSE;
    window->tab = NULL;
    window->bgMenuUndoItem = NULL;
    window->bgMenuRedoItem = NULL;
    window->device = 0;
    window->inode = 0;

    /* If window geometry was specified, split it apart into a window position
       component and a window size component.  Create a new geometry string
       containing the position component only.  Rows and cols are stripped off
       because we can't easily calculate the size in pixels from them until the
       whole window is put together.  Note that the preference resource is only
       for clueless users who decide to specify the standard X geometry
       application resource, which is pretty useless because width and height
       are the same as the rows and cols preferences, and specifying a window
       location will force all the windows to pile on top of one another */
    if (geometry == NULL || geometry[0] == '\0')
        geometry = GetPrefGeometry();
    if (geometry == NULL || geometry[0] == '\0') {
        rows = GetPrefRows();
        cols = GetPrefCols();
        newGeometry[0] = '\0';
    } else {
        bitmask = XParseGeometry(geometry, &x, &y, &cols, &rows);
        if (bitmask == 0)
            fprintf(stderr, "Bad window geometry specified: %s\n", geometry);
        else {
            if (!(bitmask & WidthValue))
                cols = GetPrefCols();
            if (!(bitmask & HeightValue))
                rows = GetPrefRows();
        }
        CreateGeometryString(newGeometry, x, y, 0, 0,
                bitmask & ~(WidthValue | HeightValue));
    }
    
    /* Create a new toplevel shell to hold the window */
    ac = 0;
    XtSetArg(al[ac], XmNtitle, name); ac++;
    XtSetArg(al[ac], XmNdeleteResponse, XmDO_NOTHING); ac++;
#ifdef SGI_CUSTOM
    if (strncmp(name, "Untitled", 8) == 0) { 
        XtSetArg(al[ac], XmNiconName, APP_NAME); ac++;
    } else {
        XtSetArg(al[ac], XmNiconName, name); ac++;
    }
#else
    XtSetArg(al[ac], XmNiconName, name); ac++;
#endif
    XtSetArg(al[ac], XmNgeometry, newGeometry[0]=='\0'?NULL:newGeometry); ac++;
    XtSetArg(al[ac], XmNinitialState,
            iconic ? IconicState : NormalState); ac++;

    if (newGeometry[0] == '\0')
    {
        /* Workaround to make Xt ignore Motif's bad PPosition size changes. Even
           though we try to remove the PPosition in RealizeWithoutForcingPosition,
           it is not sufficient.  Motif will recompute the size hints some point
           later and put PPosition back! If the window is mapped after that time,
           then the window will again wind up at 0, 0.  So, XEmacs does this, and
           now we do.

           Alternate approach, relying on ShellP.h:

           ((WMShellWidget)winShell)->shell.client_specified &= ~_XtShellPPositionOK;
         */

        XtSetArg(al[ac], XtNx, XT_IGNORE_PPOSITION); ac++;
        XtSetArg(al[ac], XtNy, XT_IGNORE_PPOSITION); ac++;
    }

    winShell = CreateWidget(TheAppShell, "textShell",
                topLevelShellWidgetClass, al, ac);
    window->shell = winShell;
    
#ifdef EDITRES
    XtAddEventHandler (winShell, (EventMask)0, True,
                (XtEventHandler)_XEditResCheckMessages, NULL);
#endif /* EDITRES */

#ifndef SGI_CUSTOM
    addWindowIcon(winShell);
#endif
    
    XtAddEventHandler(
            winShell,
            StructureNotifyMask,
            False,
            (XtEventHandler)windowStructureNotifyEventEH,
            window);

    /* Create a MainWindow to manage the menubar and text area, set the
       userData resource to be used by WidgetToWindow to recover the
       window pointer from the widget id of any of the window's widgets */
    XtSetArg(al[ac], XmNuserData, window); ac++;
    mainWin = XmCreateMainWindow(winShell, "main", al, ac);
    window->mainWin = mainWin;
    XtManageChild(mainWin);
    
    // The statsAreaForm holds the stats line, the I-Search line
    // and the encodingInfoBar
    statsAreaForm = XtVaCreateWidget("statsAreaForm", 
            xmFormWidgetClass, mainWin,
            XmNmarginWidth, STAT_SHADOW_THICKNESS,
            XmNmarginHeight, STAT_SHADOW_THICKNESS,
            /* XmNautoUnmanage, False, */
            NULL);
    
    /* NOTE: due to a bug in openmotif 2.1.30, NEdit used to crash when
       the i-search bar was active, and the i-search text widget was focussed,
       and the window's width was resized to nearly zero. 
       In theory, it is possible to avoid this by imposing a minimum
       width constraint on the nedit windows, but that width would have to
       be at least 30 characters, which is probably unacceptable.
       Amazingly, adding a top offset of 1 pixel to the toggle buttons of 
       the i-search bar, while keeping the the top offset of the text widget 
       to 0 seems to avoid avoid the crash. */
       
    window->iSearchForm = XtVaCreateWidget("iSearchForm", 
               xmFormWidgetClass, statsAreaForm,
        XmNshadowThickness, 0,
        XmNleftAttachment, XmATTACH_FORM,
        XmNleftOffset, STAT_SHADOW_THICKNESS,
        XmNtopAttachment, XmATTACH_FORM,
        XmNtopOffset, STAT_SHADOW_THICKNESS,
        XmNrightAttachment, XmATTACH_FORM,
        XmNrightOffset, STAT_SHADOW_THICKNESS,
        XmNbottomOffset, STAT_SHADOW_THICKNESS, NULL);
    if(window->showISearchLine)
        XtManageChild(window->iSearchForm);
    
    createSearchForm(window);
    

    /* create the a form to house the tab bar and close-tab button */
    tabForm = XtVaCreateWidget("tabForm", 
            xmFormWidgetClass, statsAreaForm,
        XmNmarginHeight, 0,
        XmNmarginWidth, 0,
        XmNspacing, 0,
            XmNresizable, False, 
            XmNleftAttachment, XmATTACH_FORM,
            XmNrightAttachment, XmATTACH_FORM,
        XmNshadowThickness, 0, NULL);

    /* button to close top document */
    if (closeTabPixmap == 0) {
        switch(GetPrefCloseIconSize()) {
            default: {
                closeTabPixmap = createBitmapWithDepth(tabForm, 
                    (char *)close_bits, close_width, close_height);
                break;
            }
            case 1: {
                closeTabPixmap = createBitmapWithDepth(tabForm, 
                    (char *)close_m_bits, close_m_width, close_m_height);
                break;
            }
            case 2: {
                closeTabPixmap = createBitmapWithDepth(tabForm, 
                    (char *)close_l_bits, close_l_width, close_l_height);
                break;
            }
        }
    }
    closeTabBtn = XtVaCreateManagedWidget("closeTabBtn",
            xmPushButtonWidgetClass, tabForm,
            XmNmarginHeight, 0,
            XmNmarginWidth, 0,
            XmNhighlightThickness, 0,
            XmNlabelType, XmPIXMAP,
            XmNlabelPixmap, closeTabPixmap,
            XmNshadowThickness, 1,
            XmNtraversalOn, False,
            XmNrightAttachment, XmATTACH_FORM,
            XmNrightOffset, 3,
            XmNbottomAttachment, XmATTACH_FORM,        
            XmNbottomOffset, 3,
            NULL);
    XtAddCallback(closeTabBtn, XmNactivateCallback, (XtCallbackProc)closeTabCB, 
            mainWin);
    
    /* create the tab bar */
    window->tabBar = XtVaCreateManagedWidget("tabBar", 
            xmlFolderWidgetClass, tabForm,
            XmNresizePolicy, XmRESIZE_PACK,
            XmNleftAttachment, XmATTACH_FORM,
            XmNleftOffset, 0,
            XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, closeTabBtn,
            XmNrightOffset, 5,
            XmNbottomAttachment, XmATTACH_FORM,
            XmNbottomOffset, 0,
            XmNtopAttachment, XmATTACH_FORM,
            NULL);

    window->tabMenuPane = CreateTabContextMenu(window->tabBar, window);
    AddTabContextMenuAction(window->tabBar);
    
    /* create an unmanaged composite widget to get the folder
       widget to hide the 3D shadow for the manager area.
       Note: this works only on the patched XmLFolder widget */
    (void)XtVaCreateWidget("form",
        xmFormWidgetClass, window->tabBar,
        XmNheight, 1,
        XmNresizable, False,
        NULL);

    XtAddCallback(window->tabBar, XmNactivateCallback,
            raiseTabCB, NULL);

    window->tab = addTab(window->tabBar, name);

    /* A form to hold the stats line text and line/col widgets */
    window->statsLineForm = XtVaCreateWidget("statsLineForm",
            xmFormWidgetClass, statsAreaForm,
            XmNshadowThickness, 0,
            XmNtopAttachment, window->showISearchLine ?
                XmATTACH_WIDGET : XmATTACH_FORM,
            XmNtopWidget, window->iSearchForm,
            XmNrightAttachment, XmATTACH_FORM,
            XmNleftAttachment, XmATTACH_FORM,
            //XmNbottomAttachment, XmATTACH_FORM,
            XmNresizable, False,    /*  */
            NULL);
    
    /* A separate display of the line/column number */
    window->statsLineColNo = XtVaCreateManagedWidget("statsLineColNo",
            xmLabelWidgetClass, window->statsLineForm,
            XmNlabelString, s1=XmStringCreateSimple("S: --- L: ---  C: ---"),
            XmNshadowThickness, 0,
            XmNmarginHeight, 2,
            XmNtraversalOn, False,
            XmNtopAttachment, XmATTACH_FORM,
            XmNrightAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_FORM, /*  */
            NULL);
    XmStringFree(s1);

    /* Create file statistics display area.  Using a text widget rather than
       a label solves a layout problem with the main window, which messes up
       if the label is too long (we would need a resize callback to control
       the length when the window changed size), and allows users to select
       file names and line numbers.  Colors are copied from parent
       widget, because many users and some system defaults color text
       backgrounds differently from other widgets. */
    XtVaGetValues(window->statsLineForm, XmNbackground, &bgpix, NULL);
    XtVaGetValues(window->statsLineForm, XmNforeground, &fgpix, NULL);
    stats = XtVaCreateManagedWidget("statsLine", 
            xmTextWidgetClass,  window->statsLineForm,
            XmNbackground, bgpix,
            XmNforeground, fgpix,
            XmNshadowThickness, 0,
            XmNhighlightColor, bgpix,
            XmNhighlightThickness, 0,  /* must be zero, for OM (2.1.30) to 
                                       aligns tatsLineColNo & statsLine */
            XmNmarginHeight, 1,        /* == statsLineColNo.marginHeight - 1,
                                      to align with statsLineColNo */
            XmNscrollHorizontal, False,
            XmNwidth, 10, // initialize width, otherwise the statsLineForm's
                          // min width will be too big
            XmNeditMode, XmSINGLE_LINE_EDIT,
            XmNeditable, False,
            XmNtraversalOn, False,
            XmNcursorPositionVisible, False,
            XmNtopAttachment, XmATTACH_OPPOSITE_WIDGET,
            XmNtopWidget, window->statsLineColNo,
            XmNleftAttachment, XmATTACH_FORM,
            XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, window->statsLineColNo,
            XmNbottomAttachment, XmATTACH_OPPOSITE_WIDGET,
            XmNbottomWidget, window->statsLineColNo,
            XmNrightOffset, 3,
            NULL);
    window->statsLine = stats;

    /* Give the statsLine the same font as the statsLineColNo */
    XtVaGetValues(window->statsLineColNo, XmNfontList, &statsFontList, NULL);
    XtVaSetValues(window->statsLine, XmNfontList, statsFontList, NULL);
    
    /* Manage the statsLineForm */
    if(window->showStats)
        XtManageChild(window->statsLineForm);
    
    // Create encodingInfoBar form
    window->encodingInfoBar = XtVaCreateWidget(
            "infobar",
            xmFormWidgetClass,
            statsAreaForm,
            XmNtopAttachment, XmATTACH_WIDGET,
            XmNtopWidget, window->statsLineForm,
            XmNbottomAttachment, XmATTACH_FORM,
            XmNrightAttachment, XmATTACH_FORM,
            XmNleftAttachment, XmATTACH_FORM,
            NULL);
    
    // create encoding dropdown list 
    ac = 0;
    XtSetArg(al[ac], XmNcolumns, 15); ac++;

    XtSetArg(al[ac], XmNrightAttachment, XmATTACH_FORM); ac++;
    XtSetArg(al[ac], XmNbottomAttachment, XmATTACH_FORM); ac++;
    XtSetArg(al[ac], XmNhighlightThickness, 1); ac++;
    window->encInfoBarList = XmCreateDropDownList(
            window->encodingInfoBar,
            "combobox",
            al,
            ac);
    XtManageChild(window->encInfoBarList);
    XtAddCallback(window->encInfoBarList, XmNselectionCallback,
                 (XtCallbackProc)encodingSelected, window);
    
    // infobar label
    window->encInfoBarLabel = XtVaCreateManagedWidget(
            "ibarlabel",
            xmLabelWidgetClass,
            window->encodingInfoBar,
            XmNleftAttachment, XmATTACH_FORM,
            XmNtopAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_WIDGET,
            XmNbottomWidget, window->encInfoBarList,
            NULL);
    
    // error dropdown
    ac = 0;
    XtSetArg(al[ac], XmNcolumns, 15); ac++;
    XtSetArg(al[ac], XmNleftAttachment, XmATTACH_FORM); ac++;
    XtSetArg(al[ac], XmNbottomAttachment, XmATTACH_FORM); ac++;
    XtSetArg(al[ac], XmNhighlightThickness, 1); ac++;
    XtSetArg(al[ac], XmNvalue, "Errors"); ac++;
    window->encInfoErrorList = XmCreateDropDownList(
            window->encodingInfoBar,
            "combobox",
            al,
            ac);
    // don't manage encInfoErrorList here


    XtAddCallback(window->encInfoErrorList, XmNselectionCallback,
                 (XtCallbackProc)jumpToEncErrorCB, mainWin);
    
    Widget btnClose = XtVaCreateManagedWidget(
            "ibarbutton",
            xmPushButtonWidgetClass,
            window->encodingInfoBar,
            XmNlabelType, XmPIXMAP,
            XmNlabelPixmap, closeTabPixmap,
            XmNtopAttachment, XmATTACH_WIDGET,
            XmNrightAttachment, XmATTACH_FORM,
            XmNbottomAttachment, XmATTACH_WIDGET,
            XmNbottomWidget, window->encInfoBarList,
            XmNhighlightThickness, 1,
            NULL);
    XtAddCallback(btnClose, XmNactivateCallback, (XtCallbackProc)closeInfoBarCB, 
            mainWin);
    
    s1 = XmStringCreateSimple("Reload");
    Widget btnReload = XtVaCreateManagedWidget(
            "ibarbutton",
            xmPushButtonWidgetClass,
            window->encodingInfoBar,
            XmNlabelString, s1,
            XmNtopAttachment, XmATTACH_WIDGET,
            XmNrightAttachment, XmATTACH_WIDGET,
            XmNrightWidget, btnClose,
            XmNbottomAttachment, XmATTACH_WIDGET,
            XmNbottomWidget, window->encInfoBarList,
            XmNleftAttachment, XmATTACH_OPPOSITE_WIDGET,
            XmNleftWidget, window->encInfoBarList,
            XmNhighlightThickness, 1,
            NULL);
    XtAddCallback(btnReload, XmNactivateCallback, (XtCallbackProc)reloadCB, 
            mainWin);
    XmStringFree(s1);
    window->encInfoReloadButton = btnReload;
    
    /* Create the menu bar */
    menuBar = CreateMenuBar(mainWin, window);
    window->menuBar = menuBar;
    XtManageChild(menuBar);
    
    /* Create paned window to manage split pane behavior */
    pane = XtVaCreateManagedWidget("pane", xmPanedWindowWidgetClass,  mainWin,
            XmNseparatorOn, False,
            XmNspacing, 3, XmNsashIndent, -2, NULL);
    window->splitPane = pane;
    XmMainWindowSetAreas(mainWin, menuBar, statsAreaForm, NULL, NULL, pane);
    
    /* Store a copy of document/window pointer in text pane to support
       action procedures. See also WidgetToWindow() for info. */
    XtVaSetValues(pane, XmNuserData, window, NULL);

    /* Patch around Motif's most idiotic "feature", that its menu accelerators
       recognize Caps Lock and Num Lock as modifiers, and don't trigger if
       they are engaged */ 
    AccelLockBugPatch(pane, window->menuBar);

    /* Create the first, and most permanent text area (other panes may
       be added & removed, but this one will never be removed */
    text = createTextArea(pane, window, rows,cols,
            GetPrefEmTabDist(PLAIN_LANGUAGE_MODE), GetPrefDelimiters(),
            GetPrefWrapMargin(), window->showLineNumbers?MIN_LINE_NUM_COLS:0);
    XtManageChild(text);
    window->textArea = text;
    window->lastFocus = text;

    /* Set the initial colors from the globals. */
    SetColorProfile(window, GetDefaultColorProfile());
    
    /* Create the right button popup menu (note: order is important here,
       since the translation for popping up this menu was probably already
       added in createTextArea, but CreateBGMenu requires window->textArea
       to be set so it can attach the menu to it (because menu shells are
       finicky about the kinds of widgets they are attached to)) */
    window->bgMenuPane = CreateBGMenu(window);
    
    /* cache user menus: init. user background menu cache */
    InitUserBGMenuCache(&window->userBGMenuCache);

    /* Create the text buffer rather than using the one created automatically
       with the text area widget.  This is done so the syntax highlighting
       modify callback can be called to synchronize the style buffer BEFORE
       the text display's callback is called upon to display a modification */
    if (!editorInfo)
       window->editorInfo->buffer = BufCreate();
    BufAddModifyCB(window->editorInfo->buffer, SyntaxHighlightModifyCB, window);
    
    /* Attach the buffer to the text widget, and add callbacks for modify */
    TextSetBuffer(text, window->editorInfo->buffer);
    BufAddModifyCB(window->editorInfo->buffer, modifiedCB, window);
    BufAddBeginModifyCB(window->editorInfo->buffer, beginModifyCB, window);
    BufAddEndModifyCB(window->editorInfo->buffer, endModifyCB, window);
    
    /* Designate the permanent text area as the owner for selections */
    if (!editorInfo)
    HandleXSelections(text);
    
    /* Set the requested hardware tab distance and useTabs in the text buffer */
    if (!editorInfo) {
        window->editorInfo->ignoreModify = True;
        BufSetTabDistance(window->editorInfo->buffer,
                GetPrefTabDist(PLAIN_LANGUAGE_MODE));
        window->editorInfo->ignoreModify = False;
        window->editorInfo->buffer->useTabs = GetPrefInsertTabs();
    }

    /* add the window to the global window list, update the Windows menus */
    addToWindowList(window);
    if (editorInfo)
        addToCloneList(window);
    InvalidateWindowMenus();

    showTabBar = GetShowTabBar(window);
    if (showTabBar)
        XtManageChild(tabForm);

    manageToolBars(statsAreaForm);

    if (showTabBar || window->showISearchLine || 
            window->showStats || window->showInfoBar)
    {
        XtManageChild(statsAreaForm);
    }
    
    /* realize all of the widgets in the new window */
    RealizeWithoutForcingPosition(winShell);
    XmProcessTraversal(text, XmTRAVERSE_CURRENT);
    
    /* Make close command in window menu gracefully prompt for close */
    AddMotifCloseCallback(winShell, (XtCallbackProc)closeCB, window);
    
    /* window open callback */
    if(!take_focus_atom_is_init) {
        wm_take_focus = XmInternAtom(
            XtDisplay(winShell),
            "WM_TAKE_FOCUS",
            0);
        take_focus_atom_is_init = 1;
    }
    XmAddWMProtocolCallback(
            winShell,
            wm_take_focus,
            (XtCallbackProc)WindowTakeFocus,
            window);
    
    /* Make window resizing work in nice character heights */
    UpdateWMSizeHints(window);
    
    /* Set the minimum pane height for the initial text pane */
    UpdateMinPaneHeights(window);
    
    /* create dialogs shared by all documents in a window */
    CreateFindDlog(window->shell, window);
    CreateReplaceDlog(window->shell, window);
    CreateReplaceMultiFileDlog(window);

    /* dim/undim Attach_Tab menu items */
    state = NDocuments(window) < NWindows();
    for(win=WindowList; win; win=win->next) {
        if (IsTopDocument(win)) {
            XtSetSensitive(win->moveDocumentItem, state);
            XtSetSensitive(win->contextMoveDocumentItem, state);
        }
    }
      
    return window;
}
static void shareBufferOnCloning(WindowInfo *window, WindowInfo *orgWin)
{
    char *params[4];
    
    strncpy(window->path, orgWin->path, MAXPATHLEN);
    strncpy(window->filename, orgWin->filename, MAXPATHLEN);

    ShowLineNumbers(window, orgWin->showLineNumbers);

    /* transfer text fonts */
    params[0] = orgWin->fontName;
    params[1] = orgWin->italicFontName;
    params[2] = orgWin->boldFontName;
    params[3] = orgWin->boldItalicFontName;
    XtCallActionProc(window->textArea, "set_fonts", NULL, params, 4);

    SetBacklightChars(window, orgWin->backlightCharTypes);
    
    /* Syntax highlighting. Clones may use different language mode */    
    window->languageMode = orgWin->languageMode;
    window->highlightSyntax = orgWin->highlightSyntax;
    if (window->highlightSyntax)
        StartHighlighting(window, False);

    /* clone original buffer's states */
    window->nPanes = orgWin->nPanes;
    window->highlightSyntax = orgWin->highlightSyntax;
    window->iSearchHistIndex = orgWin->iSearchHistIndex;
    window->iSearchStartPos = orgWin->iSearchStartPos;
    window->replaceLastRegexCase = orgWin->replaceLastRegexCase;
    window->replaceLastLiteralCase = orgWin->replaceLastLiteralCase;
    window->iSearchLastRegexCase = orgWin->iSearchLastRegexCase;
    window->iSearchLastLiteralCase = orgWin->iSearchLastLiteralCase;
    window->findLastRegexCase = orgWin->findLastRegexCase;
    window->findLastLiteralCase = orgWin->findLastLiteralCase;
    
    /* copy the text/split panes settings, cursor pos & selection */
    cloneTextPanes(window, orgWin);
    
    /* copy bookmarks */
    window->nMarks = orgWin->nMarks;
    memcpy(&window->markTable, &orgWin->markTable, 
            sizeof(Bookmark)*window->nMarks);

    /* synchronize window state to this buffer */
    RefreshWindowStates(window);
}


WindowInfo *CreateCloneWindow(WindowInfo *window)
{
    WindowInfo *cloneWin;
    Dimension windowHeight, windowWidth;
    char *dim, geometry[MAX_GEOM_STRING_LEN];
    
    /* create new window in roughly the size of original window,
       to reduce flicker when the window is resized later */
    getGeometryString(window, geometry);
    dim = strtok(geometry, "+-");
    cloneWin = CreateWindow(window->filename, dim, 
               False, window->editorInfo);
    
    /* duplicate the shell window setting. this, as well as the
       statistic line and incr search line,  must be done
       before cloning window, else the height of split panes 
       may not come out correctly */
    XtVaGetValues(window->shell, XmNheight, &windowHeight,
          XmNwidth, &windowWidth, NULL);
    XtVaSetValues(cloneWin->shell, XmNheight, windowHeight,
          XmNwidth, windowWidth, NULL);

    /* these settings should follow the detached buffer */
    ShowISearchLine(cloneWin, window->showISearchLine);
    ShowStatsLine(cloneWin, window->showStats);

    /* clone the buffer & its pref settings */
    shareBufferOnCloning(cloneWin, window);
    
    /* this should keep the new buffer window fresh */
    RefreshWindowStates(cloneWin);
    RefreshTabState(cloneWin);

    return cloneWin;
}
