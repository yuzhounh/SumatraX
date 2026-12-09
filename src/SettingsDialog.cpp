/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"
#include <initguid.h>
#include <oleacc.h>
#include <dwmapi.h>
#include "base/Win.h"
#include "gui/Dpi.h"
#include "gui/ChromeStyle.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/VirtCtrl.h"

#include "Settings.h"
#include "DisplayMode.h"
#include "AppSettings.h"
#include "MainWindow.h"
#include "FileHistory.h"
#include "FileThumbnails.h"
#include "Theme.h"
#include "SumatraConfig.h"
#include "SumatraPDF.h"
#include "AppTools.h"
#include "Translations.h"
#include "DarkMode.h"
#include "SumatraDialogs.h"
#include "Commands.h"
#include "Toolbar.h"
#include "SvgIcons.h"
#include "Version.h"
#include "PdfDarkMode.h"
#include "base/UITask.h"
#pragma comment(lib, "oleacc.lib")
#pragma comment(lib, "uuid.lib")
#if IS_DEBUG
#include "Flags.h"
#endif

static Str SettingsText(Str english, Str chinese) {
    return str::EqI(trans::GetCurrentLangCode(), StrL("cn")) ? chinese : Tr(english);
}

constexpr int kSettingsSidebarDip = 240;
constexpr int kSettingsFieldHeightDip = 36;
constexpr int kSettingsSearchButtonId = 0x6101;
constexpr int kSettingsClearButtonId = 0x6102;
constexpr int kSettingsAdvancedSearchId = 0x6103;
constexpr UINT_PTR kSettingsSurfaceSubclass = 0x53555246;

static Color SettingsSurface() {
    if (ThemeUsesHighContrastColors()) return GetSysColor(COLOR_WINDOW);
    if (ChromeStyle::CustomPalette()) return ThemeWindowControlBackgroundColor();
    return IsLightColor(ThemeWindowBackgroundColor()) ? kColWhite : MkRgb(45, 46, 49);
}

static Color SettingsBackground() {
    if (ThemeUsesHighContrastColors()) return GetSysColor(COLOR_WINDOW);
    if (ChromeStyle::CustomPalette()) return ThemeMainWindowBackgroundColor();
    return IsLightColor(ThemeWindowBackgroundColor()) ? MkRgb(246, 247, 249) : MkRgb(32, 33, 36);
}

static Color SettingsSecondary() {
    if (ThemeUsesHighContrastColors()) return GetSysColor(COLOR_WINDOWTEXT);
    if (ChromeStyle::CustomPalette()) return ThemeWindowDarkerTextColor();
    return IsLightColor(ThemeWindowBackgroundColor()) ? MkRgb(104, 108, 115) : MkRgb(181, 184, 190);
}

static Color SettingsBorder(bool focused) {
    if (ThemeUsesHighContrastColors()) return GetSysColor(COLOR_WINDOWTEXT);
    if (ChromeStyle::CustomPalette()) return focused ? ThemeHotEdgeColor() : ThemeEdgeColor();
    return IsLightColor(ThemeWindowBackgroundColor()) ? (focused ? MkRgb(170, 184, 200) : MkRgb(216, 220, 225))
                                                      : (focused ? MkRgb(120, 136, 153) : MkRgb(80, 86, 95));
}

static Str SettingsCategory(int category) {
    static const char* names[] = {"General & appearance", "Reading & navigation", "Tabs & sessions",
                                  "Files & system",       "Keyboard shortcuts",   "About"};
    static const char* chinese[] = {"常规与外观", "阅读与导航", "标签与会话", "文件与系统", "快捷键", "关于"};
    category = std::max(0, std::min(category, 5));
    return SettingsText(Str(names[category]), Str(chinese[category]));
}

static void SettingsNavIcon(Gfx* gfx, int category, Rect icon, Color foreground, Color background) {
    auto rect = [&](int x, int y, int width, int height) {
        int left = icon.x + MulDiv(x, icon.dx, 16);
        int top = icon.y + MulDiv(y, icon.dy, 16);
        return Rect{left, top, std::max(1, icon.x + MulDiv(x + width, icon.dx, 16) - left),
                    std::max(1, icon.y + MulDiv(y + height, icon.dy, 16) - top)};
    };
    int stroke = std::max(1, MulDiv(1, icon.dx, 16));
    auto ring = [&](Rect outer, bool ellipse) {
        Rect inner{outer.x + stroke, outer.y + stroke, std::max(1, outer.dx - 2 * stroke),
                   std::max(1, outer.dy - 2 * stroke)};
        if (ellipse) {
            gfx->FillEllipse(outer, foreground);
            gfx->FillEllipse(inner, background);
        } else {
            int corner = std::max(1, MulDiv(3, icon.dx, 16));
            gfx->FillRoundedRect(outer, corner, foreground);
            gfx->FillRoundedRect(inner, std::max(0, corner - 2 * stroke), background);
        }
    };
    auto horizontal = [&](int x, int y, int width) {
        Rect line = rect(x, y, width, 1);
        line.dy = stroke;
        gfx->FillRect(line, foreground);
    };
    auto vertical = [&](int x, int y, int height) {
        Rect line = rect(x, y, 1, height);
        line.dx = stroke;
        gfx->FillRect(line, foreground);
    };
    switch (category) {
        case 0:
            ring(rect(3, 3, 10, 10), true);
            vertical(8, 0, 2);
            vertical(8, 14, 2);
            horizontal(0, 8, 2);
            horizontal(14, 8, 2);
            break;
        case 1:
            gfx->DrawRect(rect(0, 2, 16, 12), foreground, stroke);
            vertical(8, 2, 12);
            horizontal(2, 5, 4);
            horizontal(10, 5, 4);
            horizontal(2, 8, 4);
            horizontal(10, 8, 4);
            break;
        case 2:
            ring(rect(0, 1, 12, 10), false);
            ring(rect(4, 5, 12, 10), false);
            horizontal(6, 8, 8);
            break;
        case 3:
            gfx->DrawRect(rect(1, 2, 6, 4), foreground, stroke);
            ring(rect(1, 5, 14, 10), false);
            break;
        case 4:
            ring(rect(0, 3, 16, 11), false);
            for (int column = 0; column < 4; column++) horizontal(2 + column * 3, 6, 2);
            horizontal(4, 10, 8);
            break;
        case 5:
            ring(rect(0, 0, 16, 16), true);
            horizontal(8, 4, 1);
            vertical(8, 8, 4);
            break;
    }
}
struct SettingsCard {
    int page = 0;
    Str title;
    Str detail;
    HWND field = nullptr;
    ControlBase* control = nullptr;
    bool Settings::* boolField = nullptr;
    int top = -1;
    int height = 0;
    Rect titleBounds;
    Rect detailBounds;
    Rect categoryBounds;
    Rect fieldBounds;
    bool stacked = false;
    bool initialBool = false;
    bool combo = false;
    Str initialText;
    ~SettingsCard() {
        delete control;
        str::Free(title);
        str::Free(detail);
        str::Free(initialText);
    }
};

// Section headers, labels and OK/Cancel are VirtCtrl; layout/zoom/command
// combos and the checkboxes are HWNDs. Same WindowBase layout as Inverse Search.
struct SettingsWnd : WindowBase {
    ~SettingsWnd() override;

    MainWindow* win = nullptr;
    Vec<float> zoomLevels;
    float startZoom = 0;
    bool showInverseSearch = false;
    WindowBase* content = nullptr;
    Edit* search = nullptr;
    HWND searchButton = nullptr;
    HWND clearSearchButton = nullptr;
    HWND advancedSearchButton = nullptr;
    HWND searchTooltip = nullptr;
    WStr searchTip;
    WStr clearSearchTip;
    Rect searchRect;
    bool searchImeComposing = false;
    bool searchEscapeCleared = false;
    HWND navigation[6]{};
    HWND versionLabel = nullptr;
    Vec<SettingsCard*> cards;
    DropDown* dropTheme = nullptr;
    DropDown* dropLanguage = nullptr;
    DropDown* dropDocumentColors = nullptr;
    DropDown* dropToolbar = nullptr;
    int initialToolbar = kToolbarShow;
    Checkbox* chkRestoreSession = nullptr;
    StrVec languages;
    Str startTheme;
    Str startLightTheme;
    Str startDarkTheme;
    bool accepted = false;
    bool ready = false;
    bool saving = false;
    int page = 0;
    int scrollY = 0;
    int contentDy = 0;
    int cardLayoutWidth = 0;
    int cardLayoutDpi = 0;
    bool cardLayoutSearch = false;
    bool noSearchResults = false;
#if IS_DEBUG
    bool testOnly = false;
#endif
    int wheelRemainder = 0;
    OverlayScrollbar* scrollBar = nullptr;
    IAccPropServices* accessibility = nullptr;
    HBRUSH surfaceBrush = nullptr;
    Color surfaceColor = kColorUnset;

    VirtText* labelView = nullptr;
    VirtText* labelLayout = nullptr;
    VirtText* labelZoom = nullptr;
    VirtText* labelAdvanced = nullptr;
    VirtText* labelInverse = nullptr;
    VirtText* labelCmdLine = nullptr;

    DropDown* dropLayout = nullptr;
    DropDown* dropZoom = nullptr;
    DropDown* dropInverse = nullptr;

    Checkbox* chkShowToc = nullptr;
    Checkbox* chkRememberState = nullptr;
    Checkbox* chkUseTabs = nullptr;
    Checkbox* chkCheckUpdates = nullptr;
    Checkbox* chkRememberOpened = nullptr;

    VirtButton* btnCancel = nullptr;
    VirtButton* btnOk = nullptr;

    bool Create(MainWindow* win);
    void FillLayout();
    void FillZoom();
    void FillInverse();
    float SelectedZoom();
    void OnRememberOpenedChanged();
    void Reflow();
    bool MatchesCard(SettingsCard* card, Str query);
    void LayoutCard(SettingsCard* card, int width, bool searching);
    void QueryChanged();
    void PreviewTheme();
    void OnSize(WindowBase::SizeEvent*);
    void OnPaint(WindowBase::PaintEvent*);
    void OnCommand(WindowBase::CommandEvent*);
    void OnContentMessage(WindowBase::WndProcEvent*);
    void OnPreTranslate(WindowBase::PreTranslateEvent*);
    void OnMinMax(WindowBase::GetMinMaxInfoEvent*);
    void OnDpi(WindowBase::DpiChangedEvent*);
    void EnsureFieldVisible(HWND field);
    void Annotate(SettingsCard* card);
    void RefreshSurfaces(bool refreshFields = false);
    void AttachSurfaceSubclass();
    void ShapeControl(HWND field);
    void PaintField(HWND field, HDC dc);
    void SaveChanges();
    void SearchAction(int command);
    void SearchFocusChanged();
    void OnThemeChange() override;
    SettingsCard* Card(int category, Str title, Str detail, ControlBase* control = nullptr);
    void BoolCard(int category, Str title, Str detail, bool Settings::* field);
    void ActionCard(int category, Str title, Str detail, int command);
    void SetPage(int category);
    void RestoreTheme();
    bool HasUnsavedChanges();
    bool HandoffAdvanced(Str query, int decision, int command = CmdAdvancedSettings);

    void OnCancel(VirtMouseEvent* ev = nullptr);
    void OnOk(VirtMouseEvent* ev = nullptr);
};

static SettingsWnd* gSettingsWnd = nullptr;
#if IS_DEBUG
static bool gSettingsTestHidden = false;
static Str gSettingsTestAdvancedQuery;
#endif

static LRESULT CALLBACK SettingsFieldProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp, UINT_PTR subclass,
                                          DWORD_PTR data) {
    auto* settings = (SettingsWnd*)data;
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, SettingsFieldProc, subclass);
    } else if (message == WM_PAINT || message == WM_PRINTCLIENT) {
        PAINTSTRUCT paint{};
        HDC dc = message == WM_PAINT ? BeginPaint(hwnd, &paint) : (HDC)wp;
        settings->PaintField(hwnd, dc);
        if (message == WM_PAINT) EndPaint(hwnd, &paint);
        return 0;
    } else if (message == WM_ERASEBKGND) {
        return TRUE;
    }
    LRESULT result = DefSubclassProc(hwnd, message, wp, lp);
    if (message == WM_SETFOCUS || message == WM_KILLFOCUS || message == CB_SETCURSEL || message == WM_SETTEXT ||
        message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_ENABLE) {
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    return result;
}

struct SettingsReloadRequest {
    HWND owner;
    int page;
    Rect bounds;
};

static void ReloadSettings(SettingsReloadRequest* request) {
    auto* owner = FindMainWindowByHwnd(request->owner);
    if (owner) {
        ShowSettingsDialogPage(owner, request->page);
        if (gSettingsWnd) {
            Rect r = request->bounds;
            SetWindowPos(gSettingsWnd->hwnd, nullptr, r.x, r.y, r.dx, r.dy, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    delete request;
}

static LRESULT CALLBACK SettingsSearchEditProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp, UINT_PTR subclass,
                                               DWORD_PTR data) {
    auto* settings = (SettingsWnd*)data;
    if (message == WM_IME_STARTCOMPOSITION) {
        settings->searchImeComposing = true;
        SendMessageW(hwnd, EM_SETCUEBANNER, TRUE, (LPARAM)L"");
    }
    if (message == WM_IME_ENDCOMPOSITION) {
        LRESULT result = DefSubclassProc(hwnd, message, wp, lp);
        settings->searchImeComposing = false;
        SendMessageW(hwnd, EM_SETCUEBANNER, TRUE,
                     (LPARAM)CWStrTemp(SettingsText(StrL("Search settings"), StrL("搜索设置"))));
        return result;
    }
    if (message == WM_KEYUP && wp == VK_ESCAPE) settings->searchEscapeCleared = false;
    if (message == WM_NCDESTROY) RemoveWindowSubclass(hwnd, SettingsSearchEditProc, subclass);
    return DefSubclassProc(hwnd, message, wp, lp);
}

static LRESULT CALLBACK SettingsSurfaceProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp, UINT_PTR subclass,
                                            DWORD_PTR data) {
    auto* settings = (SettingsWnd*)data;
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, SettingsSurfaceProc, subclass);
    } else if (settings && settings->content && hwnd == settings->content->hwnd &&
               (message == WM_PRINTCLIENT || message == WM_ERASEBKGND)) {
        // The themed checkbox asks its parent to paint into its buffered DC.
        // darkmodelib's default parent handler acknowledges this without painting.
        settings->RefreshSurfaces();
        RECT client{};
        GetClientRect(hwnd, &client);
        FillRect((HDC)wp, &client, settings->surfaceBrush);
        return TRUE;
    } else if (settings && (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN || message == WM_CTLCOLOREDIT)) {
        WindowBase::WndProcEvent event;
        event.w = hwnd == settings->hwnd ? settings : settings->content;
        event.hwnd = hwnd;
        event.msg = message;
        event.wparam = wp;
        event.lparam = lp;
        settings->OnContentMessage(&event);
        if (event.didHandle) return event.result;
    }
    return DefSubclassProc(hwnd, message, wp, lp);
}

static void ClearSettingsWnd() {
    gSettingsWnd = nullptr;
}

void SettingsWnd::FillLayout() {
    if (!dropLayout) {
        return;
    }
    StrVec items;
    items.Append(Tr("Automatic"));
    items.Append(Tr("Single Page"));
    items.Append(Tr("Facing"));
    items.Append(Tr("Book View"));
    items.Append(Tr("Continuous"));
    items.Append(Tr("Continuous Facing"));
    items.Append(Tr("Continuous Book View"));
    items.Append(Tr("Page Aspect"));
    dropLayout->SetItems(items);
    int sel = 0;
    if (gSettings && IsPageAspectDisplayMode(gSettings->defaultDisplayMode)) {
        sel = len(items) - 1;
    } else if (gSettings) {
        sel = (int)gSettings->defaultDisplayModeEnum - (int)DisplayMode::Automatic;
    }
    if (sel < 0 || sel >= len(items)) {
        sel = 0;
    }
    CbSetCurrentSelection(dropLayout, sel);
}

void SettingsWnd::FillZoom() {
    if (!dropZoom) {
        return;
    }
    startZoom = gSettings ? gSettings->defaultZoomFloat : 0;
    CollectZoomLevels(zoomLevels, false);
    StrVec items;
    for (float z : zoomLevels) {
        items.Append(ZoomLevelStrExact(z));
    }
    dropZoom->SetItems(items);
    int sel = -1;
    for (int i = 0; i < len(zoomLevels); i++) {
        if (zoomLevels[i] == startZoom) {
            sel = i;
            break;
        }
    }
    if (sel >= 0) {
        CbSetCurrentSelection(dropZoom, sel);
    } else {
        dropZoom->SetText(fmt("%.0f%%", startZoom));
    }
}

void SettingsWnd::FillInverse() {
    if (!dropInverse) {
        return;
    }
    StrVec items;
    Str cmdLine = gSettings ? gSettings->inverseSearchCmdLine : Str{};
    CollectInverseSearchCommands(items, cmdLine);
    if (len(cmdLine) == 0 && len(items) > 0) {
        cmdLine = items[0];
    }
    dropInverse->SetItems(items);
    if (len(cmdLine) == 0) {
        return;
    }
    int idx = items.Find(cmdLine);
    if (idx >= 0) {
        CbSetCurrentSelection(dropInverse, idx);
    } else {
        dropInverse->SetText(cmdLine);
    }
}

// Selected list entry, or a typed number (empty / non-numeric keeps startZoom).
float SettingsWnd::SelectedZoom() {
    int idx = CbGetCurrentSelection(dropZoom);
    if (idx >= 0 && idx < len(zoomLevels)) {
        float z = zoomLevels[idx];
        return z == 0 ? startZoom : z;
    }
    TempStr text = dropZoom ? dropZoom->GetTextTemp() : Str{};
    if (len(text) == 0) {
        return startZoom;
    }
    float zoom = (float)atof(CStrTemp(text));
    if (zoom == 0) {
        return startZoom;
    }
    return limitValue(zoom, kZoomMin, kZoomMax);
}

void SettingsWnd::OnRememberOpenedChanged() {
    if (!chkRememberState) {
        return;
    }
    bool on = chkRememberOpened && chkRememberOpened->IsChecked();
    chkRememberState->SetIsEnabled(on);
    if (chkRestoreSession) chkRestoreSession->SetIsEnabled(on);
}

void SettingsWnd::OnCancel(VirtMouseEvent*) {
    SaveChanges();
    ScheduleDelete();
}

void SettingsWnd::OnOk(VirtMouseEvent*) {
    SaveChanges();
    ScheduleDelete();
}

void SettingsWnd::SaveChanges() {
    if (!ready || saving || !gSettings || deleteScheduled) return;
    saving = true;
    OnRememberOpenedChanged();
    bool rememberedFiles = gSettings->rememberOpenedFiles;
    bool languageChanged = false;
    for (auto* card : cards) {
        if (card->boolField && IsWindowEnabled(card->field)) {
            gSettings->*(card->boolField) = SendMessageW(card->field, BM_GETCHECK, 0, 0) == BST_CHECKED;
        }
    }
    int layoutIdx = CbGetCurrentSelection(dropLayout);
    int nLayout = dropLayout ? len(dropLayout->items) : 0;
    if (layoutIdx >= 0 && nLayout > 0 && layoutIdx == nLayout - 1) {
        str::ReplaceWithCopy(&gSettings->defaultDisplayMode, StrL("page aspect"));
        gSettings->defaultDisplayModeEnum = DisplayMode::Automatic;
    } else if (layoutIdx >= 0) {
        gSettings->defaultDisplayModeEnum = (DisplayMode)(layoutIdx + (int)DisplayMode::Automatic);
        str::ReplaceWithCopy(&gSettings->defaultDisplayMode, DisplayModeToString(gSettings->defaultDisplayModeEnum));
    }
    gSettings->defaultZoomFloat = SelectedZoom();
    if (dropToolbar) SetToolbarMode(CbGetCurrentSelection(dropToolbar));
    if (chkShowToc) {
        gSettings->showToc = chkShowToc->IsChecked();
    }
    if (chkRememberState && IsWindowEnabled(chkRememberState->hwnd)) {
        gSettings->rememberStatePerDocument = chkRememberState->IsChecked();
    }
    if (chkUseTabs) {
        gSettings->useTabs = chkUseTabs->IsChecked();
    }
    if (chkCheckUpdates) {
        gSettings->checkForUpdates = chkCheckUpdates->IsChecked();
    }
    if (chkRememberOpened) {
        gSettings->rememberOpenedFiles = chkRememberOpened->IsChecked();
    }
    if (showInverseSearch && dropInverse) {
        int selected = CbGetCurrentSelection(dropInverse);
        TempStr tmp = selected >= 0 && selected < len(dropInverse->items) ? dropInverse->items[selected]
                                                                          : dropInverse->GetTextTemp();
        str::ReplaceWithCopy(&gSettings->inverseSearchCmdLine, tmp);
    }
    if (dropDocumentColors) {
        int selected = CbGetCurrentSelection(dropDocumentColors);
        SetDocumentColorsFollowTheme(selected == 1   ? DocumentColorsFollowTheme::Smart
                                     : selected == 2 ? DocumentColorsFollowTheme::Legacy
                                                     : DocumentColorsFollowTheme::Off);
    }
    if (dropLanguage) {
        int selected = CbGetCurrentSelection(dropLanguage);
        if (selected >= 0 && selected < len(languages)) {
            languageChanged = !str::Eq(languages[selected], trans::GetCurrentLangCode());
            SetCurrentLanguageAndRefreshUI(languages[selected]);
        }
    }

    if (rememberedFiles && !SettingsRememberOpenedFiles()) {
        FileHistoryClear(true);
        EmptyThumbnailCacheDirectory();
    }
    UpdateDocumentColors();
    // note: ideally we would also update state for useTabs changes but that's complicated since
    // to do it right we would have to convert tabs to windows. When moving no tabs -> tabs,
    // there's no problem. When moving tabs -> no tabs, a half solution would be to only
    // call SetTabsInTitlebar() for windows that have only one tab, but that's somewhat inconsistent
    ApplySettingsToOpenWindows();
    ApplySettingsChrome();
    ScheduleSaveSettings();
    MaybeRedrawHomePage();
    accepted = true;
    saving = false;
    if (languageChanged) {
        auto* request = new SettingsReloadRequest{win->hwndFrame, page, HwndWindowRect(hwnd)};
        ScheduleDelete();
        uitask::Post(MkFunc0<SettingsReloadRequest>(ReloadSettings, request), "SettingsLanguageRefresh");
    }
}

static void OnClose(WindowBase::CloseEvent* /*ev*/) {
    if (gSettingsWnd) {
        gSettingsWnd->OnCancel();
    }
}

static void OnDestroy(WindowBase::DestroyEvent* /*ev*/) {
    if (gSettingsWnd) {
        gSettingsWnd->ScheduleDelete();
    }
}

static DropDown* MakeDropDown(HWND parent, PlatformFont* font, bool isRtl, bool editable) {
    DropDown::CreateArgs args;
    args.parent = parent;
    args.font = font;
    args.isRtl = isRtl;
    args.isEditable = editable;
    auto* c = new DropDown();
    c->Create(args);
    return c;
}

static Checkbox* MakeCheckbox(HWND parent, Str text, bool isRtl, bool checked, int topPt) {
    Checkbox::CreateArgs args;
    args.parent = parent;
    args.text = text;
    args.isRtl = isRtl;
    if (checked) {
        args.initialState = Checkbox::State::Checked;
    }
    auto* c = new Checkbox();
    c->SetInsetsPt(topPt, 0, 0, 0);
    c->Create(args);
    return c;
}

SettingsWnd::~SettingsWnd() {
    RestoreTheme();
    if (hwnd) RemoveWindowSubclass(hwnd, SettingsSurfaceProc, kSettingsSurfaceSubclass);
    if (content && content->hwnd) RemoveWindowSubclass(content->hwnd, SettingsSurfaceProc, kSettingsSurfaceSubclass);
    OverlayScrollbarDestroy(scrollBar);
    for (auto* card : cards) {
        if (accessibility && card->field) {
            MSAAPROPID properties[] = {PROPID_ACC_NAME, PROPID_ACC_HELP};
            accessibility->ClearHwndProps(card->field, (DWORD)OBJID_CLIENT, CHILDID_SELF, properties,
                                          dimof(properties));
        }
        delete card;
    }
    if (accessibility) accessibility->Release();
    delete search;
    if (searchTooltip && IsWindow(searchTooltip)) DestroyWindow(searchTooltip);
    wstr::Free(searchTip);
    wstr::Free(clearSearchTip);
    delete content;
    if (surfaceBrush) DeleteObject(surfaceBrush);
    str::Free(startTheme);
    str::Free(startLightTheme);
    str::Free(startDarkTheme);
}

void SettingsWnd::RestoreTheme() {
    if (accepted || !gSettings || len(startTheme) == 0) {
        return;
    }
    SetTheme(startTheme);
    str::ReplaceWithCopy(&gSettings->lastLightTheme, startLightTheme);
    str::ReplaceWithCopy(&gSettings->lastDarkTheme, startDarkTheme);
    UpdateDocumentColors();
    accepted = true;
}

SettingsCard* SettingsWnd::Card(int category, Str title, Str detail, ControlBase* control) {
    auto* card = new SettingsCard;
    card->page = category;
    card->title = str::Dup(title);
    card->detail = str::Dup(detail);
    card->control = control;
    if (control) {
        card->field = control->hwnd;
        control->SetFont(font);
        WCHAR className[32]{};
        GetClassNameW(card->field, className, dimof(className));
        card->combo = lstrcmpiW(className, L"COMBOBOX") == 0;
        card->initialText = str::Dup(control->GetTextTemp());
        if (card->combo) {
            auto* drop = (DropDown*)control;
            drop->onSelectionChanged = MkMethod0<SettingsWnd, &SettingsWnd::SaveChanges>(this);
            drop->onTextChanged = MkMethod0<SettingsWnd, &SettingsWnd::SaveChanges>(this);
        }
    }
    VecAppend(cards, card);
    Annotate(card);
    return card;
}

void SettingsWnd::Annotate(SettingsCard* card) {
    if (!accessibility || !card->field) return;
    accessibility->SetHwndPropStr(card->field, (DWORD)OBJID_CLIENT, CHILDID_SELF, PROPID_ACC_NAME,
                                  CWStrTemp(card->title));
    accessibility->SetHwndPropStr(card->field, (DWORD)OBJID_CLIENT, CHILDID_SELF, PROPID_ACC_HELP,
                                  CWStrTemp(card->detail));
}

void SettingsWnd::BoolCard(int category, Str title, Str detail, bool Settings::* field) {
    bool controlled =
        gSettings->minimalViewer && (field == &Settings::showToc || field == &Settings::newWindowSamePosition);
    if (controlled) {
        detail = SettingsText(StrL("Controlled by Minimal Viewer mode."), StrL("此项由精简阅读模式控制。"));
    }
    auto* check =
        MakeCheckbox(content->hwnd, SettingsText(StrL("Enabled"), StrL("启用")), IsUIRtl(), gSettings->*field, 0);
    auto* card = Card(category, title, detail, check);
    card->boolField = field;
    check->onStateChanged = MkMethod0<SettingsWnd, &SettingsWnd::SaveChanges>(this);
    if (field == &Settings::rememberOpenedFiles) {
        chkRememberOpened = check;
    } else if (field == &Settings::rememberStatePerDocument) {
        chkRememberState = check;
    } else if (field == &Settings::restoreSession) {
        chkRestoreSession = check;
    }
    if (controlled) {
        SendMessageW(check->hwnd, BM_SETCHECK, field == &Settings::newWindowSamePosition ? BST_CHECKED : BST_UNCHECKED,
                     0);
        check->SetIsEnabled(false);
    }
    if (field == &Settings::checkForUpdates) {
        check->SetIsEnabled(false);
    }
    card->initialBool = check->IsChecked();
}

void SettingsWnd::ActionCard(int category, Str title, Str detail, int command) {
    auto* card = Card(category, title, detail);
    Str actionLabel = command == CmdAdvancedSettings ? SettingsText(StrL("Edit…"), StrL("编辑…"))
                      : command == CmdCheckUpdate    ? SettingsText(StrL("View releases"), StrL("查看发布页"))
                                                     : SettingsText(StrL("View…"), StrL("查看…"));
    card->field = CreateWindowExW(0, L"BUTTON", CWStrTemp(actionLabel), WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 1,
                                  1, content->hwnd, (HMENU)(INT_PTR)command, GetInstance(), nullptr);
    SendMessageW(card->field, WM_SETFONT, (WPARAM)font->GetHFont(), TRUE);
    Annotate(card);
}

void SettingsWnd::SetPage(int category) {
    page = category;
    scrollY = 0;
    if (search) {
        search->SetText({});
    }
    Reflow();
}

void SettingsWnd::QueryChanged() {
    scrollY = 0;
    Reflow();
}

void SettingsWnd::SearchAction(int command) {
    if (command == kSettingsClearButtonId)
        search->SetText({});
    else
        QueryChanged();
    HwndSetFocus(search->hwnd);
}

void SettingsWnd::SearchFocusChanged() {
    InvalidateRect(hwnd, nullptr, FALSE);
}

void SettingsWnd::PreviewTheme() {
    int index = CbGetCurrentSelection(dropTheme);
    if (index < 0) {
        return;
    }
    if (index == 0) {
        SetTheme(StrL("System"));
    } else {
        SetThemeByIndex(index - 1);
    }
    UpdateDocumentColors();
    UpdateTheme();
    RefreshSurfaces(true);
    Reflow();
    HwndSetFocus(dropTheme->hwnd);
    SaveChanges();
}

void SettingsWnd::OnSize(WindowBase::SizeEvent*) {
    Reflow();
}

void SettingsWnd::RefreshSurfaces(bool refreshFields) {
    Color surface = SettingsSurface();
    bool changed = !surfaceBrush || surfaceColor != surface;
    if (changed) {
        if (surfaceBrush) DeleteObject(surfaceBrush);
        surfaceBrush = CreateSolidBrush(surface);
        surfaceColor = surface;
    }
    if (changed || refreshFields) {
        if (search) search->SetColors(ThemeWindowTextColor(), surface);
        for (auto* card : cards) {
            if (card->control) {
                card->control->SetColors(ThemeWindowTextColor(), surface);
            }
        }
        if (versionLabel) InvalidateRect(versionLabel, nullptr, TRUE);
    }
    if (refreshFields) AttachSurfaceSubclass();
}

void SettingsWnd::AttachSurfaceSubclass() {
    HWND parents[] = {hwnd, content ? content->hwnd : nullptr};
    for (HWND parent : parents) {
        if (!parent || !IsWindow(parent)) continue;
        // Run local card colors before darkmodelib's parent color interceptor.
        RemoveWindowSubclass(parent, SettingsSurfaceProc, kSettingsSurfaceSubclass);
        SetWindowSubclass(parent, SettingsSurfaceProc, kSettingsSurfaceSubclass, (DWORD_PTR)this);
    }
}

void SettingsWnd::OnThemeChange() {
    WindowBase::OnThemeChange();
    bool light = IsLightColor(ThemeMainWindowBackgroundColor());
    COLORREF caption = ChromeStyle::Bar(light);
    COLORREF text = ChromeStyle::Text(light);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &text, sizeof(text));
    RefreshSurfaces(true);
}

void SettingsWnd::OnMinMax(WindowBase::GetMinMaxInfoEvent* event) {
    RECT rect{0, 0, DpiScaleByDpi(GetDpi(), 760), DpiScaleByDpi(GetDpi(), 520)};
    AdjustWindowRectEx(&rect, (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE,
                       (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
    Rect work = GetWorkAreaRect(HwndWindowRect(hwnd), hwnd);
    event->mmi->ptMinTrackSize = {std::min((int)(rect.right - rect.left), work.dx),
                                  std::min((int)(rect.bottom - rect.top), work.dy)};
}

void SettingsWnd::OnDpi(WindowBase::DpiChangedEvent* event) {
    DpiSet(event->dpiX, event->dpiY);
    PlatformFont* changed = GetUserGuiFont(StrL("Microsoft YaHei"), DpiScaleByDpi(event->dpiY, 13));
    SetFont(changed);
    content->SetFont(changed);
    search->SetFont(changed);
    for (auto* card : cards) {
        if (card->control)
            card->control->SetFont(changed);
        else if (card->field)
            SendMessageW(card->field, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    }
    for (HWND button : navigation) SendMessageW(button, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    SendMessageW(searchButton, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    SendMessageW(clearSearchButton, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    SendMessageW(advancedSearchButton, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    if (searchTooltip) SendMessageW(searchTooltip, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    HWND fields[] = {versionLabel};
    for (HWND field : fields) SendMessageW(field, WM_SETFONT, (WPARAM)changed->GetHFont(), TRUE);
    if (event->suggested) {
        RECT r = *event->suggested;
        SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    Reflow();
    event->didHandle = true;
}

void SettingsWnd::EnsureFieldVisible(HWND field) {
    Rect viewport = HwndClientRect(content->hwnd);
    for (auto* card : cards) {
        if (!card->field || card->top < 0 || (field != card->field && !IsChild(card->field, field))) continue;
        int bottom = card->top + card->height;
        if (card->top < scrollY)
            scrollY = card->top;
        else if (bottom > scrollY + viewport.dy)
            scrollY = bottom - viewport.dy;
        Reflow();
        return;
    }
}

bool SettingsWnd::MatchesCard(SettingsCard* card, Str query) {
    if (str::ContainsI(card->title, query) || str::ContainsI(card->detail, query) ||
        str::ContainsI(SettingsCategory(card->page), query))
        return true;
    Str aliases{};
    if (card->control == dropTheme)
        aliases = StrL("dark light appearance theme night mode 夜间 暗色 亮色 外观");
    else if (card->control == dropLanguage)
        aliases = StrL("language locale Chinese English 中文 英文 语言");
    else if (card->control == dropZoom)
        aliases = StrL("zoom scale magnification 放大 缩小 比例");
    else if (card->control == dropDocumentColors)
        aliases = StrL("invert inversion night reading 反色 反转 夜间阅读");
    else if (card->boolField == &Settings::restoreSession)
        aliases = StrL("startup reopen session 启动 重开 恢复文档");
    else if (card->boolField == &Settings::rememberOpenedFiles)
        aliases = StrL("history recent files 历史 最近文档");
    else if (card->page == 4)
        aliases = StrL("hotkey key binding shortcut 按键 键位 热键");
    return len(aliases) > 0 && str::ContainsI(aliases, query);
}

void SettingsWnd::LayoutCard(SettingsCard* card, int width, bool searching) {
    auto px = [this](int value) { return DpiScaleByDpi(GetDpi(), value); };
    int innerWidth = std::max(1, width - px(48));
    int fieldWidth = card->field ? px(190) : 0;
    if (card->combo) {
        auto* drop = (DropDown*)card->control;
        for (int i = 0; i < len(drop->items); i++) {
            fieldWidth = std::max(fieldWidth, PlatformFontMeasureText(font, drop->items[i]).dx + px(48));
        }
    }
    fieldWidth = std::min(fieldWidth, innerWidth);
    int textWidth = innerWidth - (card->field ? fieldWidth + px(20) : 0);
    card->stacked = card->field && textWidth < px(240);
    if (card->stacked) textWidth = innerWidth;
    textWidth = std::max(1, textWidth);
    int top = px(13);
    card->categoryBounds = {px(20), top, textWidth, searching ? px(20) : 0};
    top += card->categoryBounds.dy;
    int measuredWidth = std::max(1, textWidth - px(8));
    int titleHeight = std::max(px(24), PlatformFontMeasureText(font, card->title, measuredWidth).dy + px(2));
    card->titleBounds = {px(20), top, textWidth, titleHeight};
    auto* detailFont = GetUserGuiFont(StrL("Microsoft YaHei"), px(12));
    int detailHeight = std::max(px(22), PlatformFontMeasureText(detailFont, card->detail, measuredWidth).dy + px(2));
    card->detailBounds = {px(20), card->titleBounds.Bottom() + px(4), textWidth, detailHeight};
    card->height = std::max(px(84), card->detailBounds.Bottom() + px(13));
    if (card->field) {
        if (card->stacked) {
            card->fieldBounds = {px(20), card->detailBounds.Bottom() + px(12), innerWidth, px(kSettingsFieldHeightDip)};
            card->height = card->fieldBounds.Bottom() + px(16);
        } else {
            card->fieldBounds = {width - fieldWidth - px(24), (card->height - px(kSettingsFieldHeightDip)) / 2,
                                 fieldWidth, px(kSettingsFieldHeightDip)};
        }
    }
}

void SettingsWnd::Reflow() {
    if (!content || !content->hwnd) {
        return;
    }
    int dpi = GetDpi();
    auto px = [dpi](int value) { return DpiScaleByDpi(dpi, value); };
    Rect client = HwndClientRect(hwnd);
    int sidebar = px(kSettingsSidebarDip);
    int gap = px(16);
    int available = std::max(1, client.dx - sidebar - 2 * gap);
    searchRect = {px(12), px(58), sidebar - px(24), px(kSettingsFieldHeightDip)};
    MoveWindow(search->hwnd, searchRect.x + px(36), searchRect.y + px(2), searchRect.dx - px(72), searchRect.dy - px(4),
               TRUE);
    MoveWindow(searchButton, searchRect.x + px(6), searchRect.y + px(4), px(28), px(28), TRUE);
    MoveWindow(clearSearchButton, searchRect.Right() - px(34), searchRect.y + px(4), px(28), px(28), TRUE);
    ShowWindow(clearSearchButton, GetWindowTextLengthW(search->hwnd) > 0 ? SW_SHOW : SW_HIDE);
    ShapeControl(searchButton);
    ShapeControl(clearSearchButton);
    MoveWindow(content->hwnd, sidebar + gap, px(66), available, std::max(px(100), client.dy - px(82)), TRUE);
    for (int i = 0; i < 6; i++) {
        MoveWindow(navigation[i], px(12), px(106 + 48 * i), sidebar - px(24), px(42), TRUE);
        InvalidateRect(navigation[i], nullptr, TRUE);
    }
    MoveWindow(versionLabel, px(16), std::max(px(400), client.dy - px(56)), sidebar - px(32), px(44), TRUE);
    Str query = search->GetTextTemp();
    Rect viewport = HwndClientRect(content->hwnd);
    bool searching = len(query) > 0;
    bool layoutChanged = cardLayoutWidth != viewport.dx || cardLayoutDpi != dpi || cardLayoutSearch != searching;
    cardLayoutWidth = viewport.dx;
    cardLayoutDpi = dpi;
    cardLayoutSearch = searching;
    noSearchResults = searching;
    int y = px(4);
    for (auto* card : cards) {
        if (layoutChanged || card->height == 0) LayoutCard(card, viewport.dx, searching);
        bool match = searching ? MatchesCard(card, query) : card->page == page;
        card->top = match ? y : -1;
        if (match) {
            noSearchResults = false;
            y += card->height + px(8);
        }
    }
    contentDy = noSearchResults ? px(124) : y;
    int maxScroll = std::max(0, contentDy - viewport.dy);
    scrollY = std::max(0, std::min(scrollY, maxScroll));
    for (auto* card : cards) {
        if (!card->field) {
            continue;
        }
        int top = card->top - scrollY;
        bool shown = card->top >= 0 && top + card->height > 0 && top < viewport.dy;
        ShowWindow(card->field, shown ? SW_SHOW : SW_HIDE);
        if (shown) {
            Rect field = card->fieldBounds;
            MoveWindow(card->field, field.x, top + field.y, field.dx,
                       card->combo ? px(220) : px(kSettingsFieldHeightDip), TRUE);
            if (card->combo || !card->boolField) ShapeControl(card->field);
        }
    }
    ShowWindow(advancedSearchButton, noSearchResults ? SW_SHOW : SW_HIDE);
    if (noSearchResults) {
        MoveWindow(advancedSearchButton, px(20), px(72) - scrollY, std::max(1, viewport.dx - px(48)),
                   px(kSettingsFieldHeightDip), TRUE);
        ShapeControl(advancedSearchButton);
    }
    if (scrollBar) {
        SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS};
        info.nMax = std::max(0, contentDy - 1);
        info.nPage = viewport.dy;
        info.nPos = scrollY;
        bool redrawScroll = true;
#if IS_DEBUG
        redrawScroll = !testOnly;
#endif
        OverlayScrollbarSetInfo(scrollBar, &info, redrawScroll);
        OverlayScrollbarShow(scrollBar, redrawScroll && maxScroll > 0);
        OverlayScrollbarUpdatePos(scrollBar);
    }
    InvalidateRect(content->hwnd, nullptr, FALSE);
    InvalidateRect(hwnd, nullptr, FALSE);
}

void SettingsWnd::ShapeControl(HWND field) {
    if (!field || !IsWindow(field)) return;
    WCHAR className[32]{};
    GetClassNameW(field, className, dimof(className));
    if (lstrcmpiW(className, L"COMBOBOX") == 0) {
        COMBOBOXINFO info{sizeof(info)};
        if (GetComboBoxInfo(field, &info)) {
            int trim = info.rcItem.top + HwndClientRect(field).dy - info.rcItem.bottom;
            int height = std::max(1, DpiScaleByDpi(GetDpi(), kSettingsFieldHeightDip) - trim);
            SendMessageW(field, CB_SETITEMHEIGHT, 0, DpiScaleByDpi(GetDpi(), 32));
            SendMessageW(field, CB_SETITEMHEIGHT, (WPARAM)-1, height);
            if ((GetWindowLongPtrW(field, GWL_STYLE) & CBS_DROPDOWNLIST) == CBS_DROPDOWN) {
                Rect bounds = HwndClientRect(field);
                int textHeight = PlatformFontLineHeight(font);
                int pad = DpiScaleByDpi(GetDpi(), 10);
                MoveWindow(info.hwndItem, pad, (bounds.dy - textHeight) / 2,
                           std::max(1, bounds.dx - pad - DpiScaleByDpi(GetDpi(), 30)), textHeight, TRUE);
            }
        }
    }
    if (field == searchButton || field == clearSearchButton) return;
    SetWindowRgn(field, nullptr, TRUE);
    SetWindowSubclass(field, SettingsFieldProc, 1, (DWORD_PTR)this);
}

void SettingsWnd::PaintField(HWND field, HDC dc) {
    int saved = SaveDC(dc);
    auto px = [this](int value) { return DpiScaleByDpi(GetDpi(), value); };
    Rect bounds = HwndClientRect(field);
    COMBOBOXINFO info{sizeof(info)};
    bool combo = GetComboBoxInfo(field, &info) != FALSE;
    bool editable = combo && (GetWindowLongPtrW(field, GWL_STYLE) & CBS_DROPDOWNLIST) == CBS_DROPDOWN;
    if (editable) {
        Rect edit = HwndMapRectToWindow(HwndWindowRect(info.hwndItem), HWND_DESKTOP, field);
        ExcludeClipRect(dc, edit.x, edit.y, edit.Right(), edit.Bottom());
    }
    Color surface = SettingsSurface();
    Color foreground = IsWindowEnabled(field) ? ThemeWindowTextColor() : ThemeWindowTextDisabledColor();
    bool focused = GetFocus() == field || IsChild(field, GetFocus());
    Color border = SettingsBorder(focused);
    Color fill = !combo && (SendMessageW(field, BM_GETSTATE, 0, 0) & BST_PUSHED)
                     ? ChromeStyle::Overlay(surface, foreground, 24)
                     : surface;
    GfxHdc gfx(dc);
    gfx.FillRect(bounds, surface);
    int stroke = std::max(1, px(1));
    gfx.FillRoundedRect(bounds, px(12), border);
    Rect inner{stroke, stroke, std::max(1, bounds.dx - 2 * stroke), std::max(1, bounds.dy - 2 * stroke)};
    gfx.FillRoundedRect(inner, std::max(0, px(12) - 2 * stroke), fill);
    if (!editable) {
        WCHAR text[512]{};
        GetWindowTextW(field, text, dimof(text));
        if (combo) {
            int index = (int)SendMessageW(field, CB_GETCURSEL, 0, 0);
            if (index >= 0 && SendMessageW(field, CB_GETLBTEXTLEN, index, 0) < dimof(text))
                SendMessageW(field, CB_GETLBTEXT, index, (LPARAM)text);
        }
        Rect label{px(10), 0, std::max(1, bounds.dx - px(combo ? 40 : 20)), bounds.dy};
        gfx.DrawText(ToUtf8Temp(WStr(text)), label,
                     gfxTextVCenter | gfxTextSingleLine | gfxTextEllipsis | (combo ? 0 : gfxTextCenter), font,
                     foreground);
    }
    if (combo) {
        int centerX = bounds.dx - px(15);
        int centerY = bounds.dy / 2;
        gfx.DrawLineAA({centerX - px(3), centerY - px(1)}, {centerX, centerY + px(2)}, foreground, (float)stroke);
        gfx.DrawLineAA({centerX, centerY + px(2)}, {centerX + px(3), centerY - px(1)}, foreground, (float)stroke);
    }
    RestoreDC(dc, saved);
}

void SettingsWnd::OnPaint(WindowBase::PaintEvent* event) {
    Color background = SettingsBackground();
    Color surface = SettingsSurface();
    Color foreground = ThemeWindowTextColor();
    Color secondary = SettingsSecondary();
    int dpi = GetDpi();
    auto px = [dpi](int value) { return DpiScaleByDpi(dpi, value); };
    Gfx* gfx = GfxCreate(event->hdc);
    Rect client = HwndClientRect(event->w->hwnd);
    gfx->FillRect(client, background);
    if (event->w == this) {
        gfx->FillRect({0, 0, px(kSettingsSidebarDip), client.dy}, surface);
        HWND focused = GetFocus();
        bool searchFocused = (search && focused == search->hwnd) || (searchButton && focused == searchButton) ||
                             (clearSearchButton && focused == clearSearchButton);
        Color searchBorder = SettingsBorder(searchFocused);
        int stroke = std::max(1, px(1));
        Rect searchInner{searchRect.x + stroke, searchRect.y + stroke, searchRect.dx - 2 * stroke,
                         searchRect.dy - 2 * stroke};
        gfx->FillRoundedRect(searchRect, px(12), searchBorder);
        gfx->FillRoundedRect(searchInner, std::max(0, px(12) - 2 * stroke), surface);
        gfx->DrawText(SettingsText(StrL("Settings"), StrL("设置")), {px(20), px(17), px(160), px(35)}, gfxTextVCenter,
                      font, foreground);
        Str query = search ? search->GetTextTemp() : Str{};
        Str title = len(query) > 0 ? SettingsText(StrL("Search results"), StrL("搜索结果")) : SettingsCategory(page);
        PlatformFont* titleFont = GetUserGuiFontEx(StrL("Microsoft YaHei"), px(20), true, false);
        gfx->DrawText(title, {px(kSettingsSidebarDip + 16), px(14), client.dx - px(kSettingsSidebarDip + 32), px(38)},
                      gfxTextVCenter | gfxTextEllipsis, titleFont, foreground);
    } else {
        PlatformFont* detailFont = GetUserGuiFont(StrL("Microsoft YaHei"), px(12));
        bool any = false;
        for (auto* card : cards) {
            if (card->top < 0) {
                continue;
            }
            any = true;
            Rect rect{px(2), card->top - scrollY, client.dx - px(8), card->height};
            if (rect.Bottom() <= 0 || rect.y >= client.dy) {
                continue;
            }
            gfx->FillRoundedRect(rect, px(8), surface);
            Rect title = card->titleBounds;
            title.y += card->top - scrollY;
            Rect detail = card->detailBounds;
            detail.y += card->top - scrollY;
            Rect category = card->categoryBounds;
            category.y += card->top - scrollY;
            if (category.dy > 0)
                gfx->DrawText(SettingsCategory(card->page), category, gfxTextVCenter | gfxTextEllipsis, detailFont,
                              secondary);
            gfx->DrawText(card->title, title, gfxTextWrap, font, foreground);
            gfx->DrawText(card->detail, detail, gfxTextWrap, detailFont, secondary);
        }
        if (!any) {
            gfx->DrawText(SettingsText(StrL("No matching settings"), StrL("未找到匹配的设置")),
                          {px(20), px(24), client.dx - px(40), px(40)}, gfxTextVCenter, font, secondary);
        }
    }
    delete gfx;
}

bool SettingsWnd::HasUnsavedChanges() {
    if (!str::EqI(startTheme, gSettings->theme)) return true;
    for (auto* card : cards) {
        if (!card->field || !IsWindowEnabled(card->field)) continue;
        if (card->boolField && card->initialBool != (SendMessageW(card->field, BM_GETCHECK, 0, 0) == BST_CHECKED))
            return true;
        if (card->combo && !str::Eq(card->initialText, card->control->GetTextTemp())) return true;
    }
    return false;
}

struct SettingsAdvancedRequest {
    HWND owner = nullptr;
    Str query;
    int command = CmdAdvancedSettings;
#if IS_DEBUG
    bool testOnly = false;
#endif
};

static void OpenAdvancedAfterSettings(SettingsAdvancedRequest* request) {
#if IS_DEBUG
    if (request->testOnly) {
        str::ReplaceWithCopy(&gSettingsTestAdvancedQuery, request->query);
        str::Free(request->query);
        delete request;
        return;
    }
#endif
    auto* owner = FindMainWindowByHwnd(request->owner);
    if (owner) {
        if (request->command == CmdOpenSettingsFile)
            OpenSettingsFileInEditor();
        else
            ShowAdvancedSettingsDialogQuery(owner, request->query);
    }
    str::Free(request->query);
    delete request;
}

bool SettingsWnd::HandoffAdvanced(Str query, int decision, int command) {
    if (decision == 3) return false;
    auto* request = new SettingsAdvancedRequest{win->hwndFrame, str::Dup(query), command};
#if IS_DEBUG
    request->testOnly = testOnly;
#endif
    OnOk();
    uitask::Post(MkFunc0<SettingsAdvancedRequest>(OpenAdvancedAfterSettings, request), "SettingsAdvancedHandoff");
    return true;
}

void SettingsWnd::OnCommand(WindowBase::CommandEvent* event) {
    int command = LOWORD(event->wparam);
    if (HIWORD(event->wparam) != BN_CLICKED) {
        if (command == kSettingsSearchButtonId || command == kSettingsClearButtonId) SearchFocusChanged();
        return;
    }
    if (command == kSettingsSearchButtonId || command == kSettingsClearButtonId) {
        SearchAction(command);
    } else if (command >= 0x6000 && command < 0x6006) {
        SetPage(command - 0x6000);
    } else if (command == IDOK) {
        OnOk();
    } else if (command == IDCANCEL) {
        OnCancel();
    } else if (command == kSettingsAdvancedSearchId) {
        HandoffAdvanced(search->GetTextTemp(), 0);
    } else if (command == CmdAdvancedSettings) {
        HandoffAdvanced(page == 3 ? StrL("ExternalViewers") : page == 4 ? StrL("Shortcuts") : Str{}, 0);
    } else if (command == CmdOpenSettingsFile) {
        HandoffAdvanced({}, 0, CmdOpenSettingsFile);
    } else if (command == CmdCheckUpdate && event->lparam) {
        SumatraLaunchBrowser(StrL("https://github.com/yuzhounh/SumatraX/releases"));
    } else if (command > 0 && win && IsWindow(win->hwndFrame)) {
        for (auto* card : cards) {
            if (!card->control && card->field == (HWND)event->lparam) {
                PostMessageW(win->hwndFrame, WM_COMMAND, command, 0);
                break;
            }
        }
    }
}

void SettingsWnd::OnPreTranslate(WindowBase::PreTranslateEvent* event) {
    if (event->msg->message == WM_LBUTTONDOWN || event->msg->message == WM_RBUTTONDOWN)
        SendMessageW(hwnd, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    if (event->msg->message == WM_KEYUP && event->msg->wParam == VK_ESCAPE) searchEscapeCleared = false;
    if (event->msg->message == WM_KEYDOWN && searchImeComposing && GetFocus() == search->hwnd) return;
    if (event->msg->message == WM_KEYDOWN && event->msg->wParam == VK_ESCAPE) {
        if (searchEscapeCleared) {
            event->didHandle = true;
            return;
        }
        if (GetWindowTextLengthW(search->hwnd) > 0) {
            searchEscapeCleared = true;
            SearchAction(kSettingsClearButtonId);
        } else
            OnCancel();
        event->didHandle = true;
        return;
    }
    if (event->msg->message == WM_KEYDOWN && event->msg->wParam == VK_RETURN) {
        HWND focused = GetFocus();
        if (focused == search->hwnd || focused == searchButton || focused == clearSearchButton) {
            if (focused == clearSearchButton)
                SendMessageW(clearSearchButton, BM_CLICK, 0, 0);
            else if (focused == searchButton)
                SendMessageW(searchButton, BM_CLICK, 0, 0);
            else
                SearchAction(kSettingsSearchButtonId);
            event->didHandle = true;
            return;
        }
    }
    if (event->msg->message == WM_KEYDOWN && event->msg->wParam == VK_TAB) {
        SendMessageW(hwnd, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
        Vec<HWND> order;
        VecAppend(order, searchButton);
        VecAppend(order, search->hwnd);
        if (GetWindowTextLengthW(search->hwnd) > 0) VecAppend(order, clearSearchButton);
        for (HWND button : navigation) VecAppend(order, button);
        for (auto* card : cards) {
            if (card->top >= 0 && card->field && IsWindowEnabled(card->field)) VecAppend(order, card->field);
        }
        if (noSearchResults) VecAppend(order, advancedSearchButton);
        HWND focused = GetFocus();
        int index = -1;
        for (int i = 0; i < len(order); i++) {
            if (order[i] == focused || IsChild(order[i], focused)) index = i;
        }
        int direction = (GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1;
        int next = (index + direction + len(order)) % len(order);
        EnsureFieldVisible(order[next]);
        HwndSetFocus(order[next]);
        event->didHandle = true;
        return;
    }
    if (event->msg->message == WM_KEYDOWN &&
        (event->msg->wParam == VK_TAB || event->msg->wParam == VK_RETURN || event->msg->wParam == VK_ESCAPE)) {
        event->didHandle = IsDialogMessageW(hwnd, event->msg) != FALSE;
    }
}

void SettingsWnd::OnContentMessage(WindowBase::WndProcEvent* event) {
    if (event->msg == WM_CTLCOLORSTATIC || event->msg == WM_CTLCOLORBTN || event->msg == WM_CTLCOLOREDIT) {
        HWND field = (HWND)event->lparam;
        bool matching = field == versionLabel || (search && field == search->hwnd);
        for (auto* card : cards) {
            if (card->boolField && card->field == field) matching = true;
        }
        if (matching) {
            RefreshSurfaces();
            HDC dc = (HDC)event->wparam;
            SetTextColor(dc, IsWindowEnabled(field) ? ThemeWindowTextColor() : ThemeWindowTextDisabledColor());
            SetBkColor(dc, surfaceColor);
            SetBkMode(dc, TRANSPARENT);
            event->result = (LRESULT)surfaceBrush;
            event->didHandle = true;
            return;
        }
    }
    int requested = scrollY;
    Rect viewport = content ? HwndClientRect(content->hwnd) : Rect{};
    int maxScroll = std::max(0, contentDy - viewport.dy);
    if (event->msg == WM_MOUSEWHEEL) {
        UINT lines = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        wheelRemainder += GET_WHEEL_DELTA_WPARAM(event->wparam);
        int steps = wheelRemainder / WHEEL_DELTA;
        wheelRemainder %= WHEEL_DELTA;
        requested -= steps * (lines == WHEEL_PAGESCROLL ? viewport.dy : DpiScaleByDpi(GetDpi(), 24) * (int)lines);
    } else if (event->msg == WM_VSCROLL) {
        SCROLLINFO info{sizeof(info), SIF_TRACKPOS};
        OverlayScrollbarGetInfo(scrollBar, &info);
        switch (LOWORD(event->wparam)) {
            case SB_THUMBTRACK:
            case SB_THUMBPOSITION:
                requested = info.nTrackPos;
                break;
            case SB_PAGEUP:
                requested -= viewport.dy;
                break;
            case SB_PAGEDOWN:
                requested += viewport.dy;
                break;
            case SB_LINEUP:
                requested -= DpiScaleByDpi(GetDpi(), 24);
                break;
            case SB_LINEDOWN:
                requested += DpiScaleByDpi(GetDpi(), 24);
                break;
        }
    } else if (event->msg == WM_DRAWITEM) {
        auto* item = (DRAWITEMSTRUCT*)event->lparam;
        if (item->hwndItem == versionLabel) {
            GfxHdc gfx(item->hDC);
            Rect rect = ToRect(item->rcItem);
            gfx.FillRect(rect, SettingsSurface());
            int line = DpiScaleByDpi(GetDpi(), 22);
            gfx.DrawText(StrL("SumatraX"), {rect.x, rect.y, rect.dx, line}, gfxTextVCenter, font,
                         ThemeWindowTextColor());
            auto* versionFont = GetUserGuiFont(StrL("Microsoft YaHei"), DpiScaleByDpi(GetDpi(), 11));
            gfx.DrawText(StrL(CURR_VERSION_STRA), {rect.x, rect.y + line, rect.dx, line},
                         gfxTextVCenter | gfxTextEllipsis, versionFont, SettingsSecondary());
            event->result = TRUE;
            event->didHandle = true;
            return;
        }
        if (item->CtlID == kSettingsSearchButtonId || item->CtlID == kSettingsClearButtonId) {
            Gfx* gfx = GfxCreate(item->hDC);
            Rect rect{item->rcItem.left, item->rcItem.top, item->rcItem.right - item->rcItem.left,
                      item->rcItem.bottom - item->rcItem.top};
            Color surface = SettingsSurface();
            Color foreground = ThemeWindowTextColor();
            bool focused = (item->itemState & ODS_FOCUS) != 0;
            bool pressed = (item->itemState & ODS_SELECTED) != 0;
            Color background = pressed   ? ChromeStyle::Overlay(surface, foreground, 30)
                               : focused ? ChromeStyle::Overlay(surface, foreground, 15)
                                         : surface;
            gfx->FillRect(rect, surface);
            gfx->FillRoundedRect(rect, DpiScaleByDpi(GetDpi(), 12), background);
            int size = DpiScaleByDpi(GetDpi(), 16);
            const char* source = item->CtlID == kSettingsSearchButtonId ? gIconSearch : gIconClose;
            Pixmap* icon = GetCachedPixmapForSvg(Str(source), size, size, foreground);
            if (icon) gfx->DrawPixmap(icon, {rect.x + (rect.dx - size) / 2, rect.y + (rect.dy - size) / 2, size, size});
            delete gfx;
            event->result = TRUE;
            event->didHandle = true;
            return;
        }
        if (item->CtlID >= 0x6000 && item->CtlID < 0x6006) {
            bool selected = (int)item->CtlID - 0x6000 == page;
            Gfx* gfx = GfxCreate(item->hDC);
            Rect rect{item->rcItem.left, item->rcItem.top, item->rcItem.right - item->rcItem.left,
                      item->rcItem.bottom - item->rcItem.top};
            Color bg = SettingsSurface();
            bool highContrast = ThemeUsesHighContrastColors();
            Color itemBackground = selected ? (highContrast ? SysHighlightBgColor() : ThemeHotBackgroundColor()) : bg;
            Color foreground = selected && highContrast ? SysHighlightTextColor() : ThemeWindowTextColor();
            gfx->FillRect(rect, bg);
            gfx->FillRoundedRect(rect, DpiScaleByDpi(GetDpi(), 6), itemBackground);
            if ((item->itemState & ODS_FOCUS) && !(item->itemState & ODS_NOFOCUSRECT)) {
                int inset = DpiScaleByDpi(GetDpi(), 3);
                gfx->DrawRect({rect.x + inset, rect.y + inset, rect.dx - 2 * inset, rect.dy - 2 * inset}, foreground,
                              std::max(1, DpiScaleByDpi(GetDpi(), 1)));
            }
            Rect icon{rect.x + DpiScaleByDpi(GetDpi(), 12), rect.y + DpiScaleByDpi(GetDpi(), 13),
                      DpiScaleByDpi(GetDpi(), 16), DpiScaleByDpi(GetDpi(), 16)};
            SettingsNavIcon(gfx, item->CtlID - 0x6000, icon, foreground, itemBackground);
            WCHAR text[128]{};
            GetWindowTextW(item->hwndItem, text, dimof(text));
            rect.x += DpiScaleByDpi(GetDpi(), 40);
            rect.dx -= DpiScaleByDpi(GetDpi(), 46);
            gfx->DrawText(ToUtf8Temp(WStr(text)), rect, gfxTextVCenter | gfxTextEllipsis, font, foreground);
            delete gfx;
            event->result = TRUE;
            event->didHandle = true;
        }
        return;
    } else {
        return;
    }
    scrollY = std::max(0, std::min(requested, maxScroll));
    Reflow();
    event->result = 0;
    event->didHandle = true;
}

bool SettingsWnd::Create(MainWindow* mainWin) {
    win = mainWin;
#if IS_DEBUG
    testOnly = gSettingsTestHidden;
#endif
    autoLayout = false;
    showInverseSearch = gSettings && gSettings->enableTeXEnhancements && CanAccessDisk();
    startTheme = str::Dup(gSettings->theme);
    startLightTheme = str::Dup(gSettings->lastLightTheme);
    startDarkTheme = str::Dup(gSettings->lastDarkTheme);
    CreateCustomArgs args;
    args.title = SettingsText(StrL("Settings"), StrL("设置"));
    args.visible = false;
    args.style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    args.exStyle = WS_EX_CONTROLPARENT;
    args.font = font;
    args.owner = win ? win->hwndFrame : nullptr;
    args.icon = LoadIconW(GetInstance(), MAKEINTRESOURCEW(GetAppIconID()));
    CreateCustom(args);
    if (!hwnd) {
        return false;
    }
    SetFont(GetUserGuiFont(StrL("Microsoft YaHei"), DpiScaleByDpi(GetDpi(), 13)));
    onSize = MkMethod1<SettingsWnd, WindowBase::SizeEvent*, &SettingsWnd::OnSize>(this);
    onGetMinMaxInfo = MkMethod1<SettingsWnd, WindowBase::GetMinMaxInfoEvent*, &SettingsWnd::OnMinMax>(this);
    onDpiChanged = MkMethod1<SettingsWnd, WindowBase::DpiChangedEvent*, &SettingsWnd::OnDpi>(this);
    onPaint = MkMethod1<SettingsWnd, WindowBase::PaintEvent*, &SettingsWnd::OnPaint>(this);
    onCommand = MkMethod1<SettingsWnd, WindowBase::CommandEvent*, &SettingsWnd::OnCommand>(this);
    onWndProc = MkMethod1<SettingsWnd, WindowBase::WndProcEvent*, &SettingsWnd::OnContentMessage>(this);
    onPreTranslate = MkMethod1<SettingsWnd, WindowBase::PreTranslateEvent*, &SettingsWnd::OnPreTranslate>(this);
    content = new WindowBase;
    content->autoLayout = false;
    CreateCustomArgs contentArgs;
    contentArgs.parent = hwnd;
    contentArgs.style = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN;
    contentArgs.exStyle = WS_EX_CONTROLPARENT;
    contentArgs.font = font;
    content->CreateCustom(contentArgs);
    content->onPaint = onPaint;
    content->onCommand = onCommand;
    content->onWndProc = onWndProc;
    content->onPreTranslate = onPreTranslate;
    CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER, IID_IAccPropServices,
                     (void**)&accessibility);
    Edit::CreateArgs searchArgs;
    searchArgs.parent = hwnd;
    searchArgs.font = font;
    searchArgs.withFrame = false;
    searchArgs.centerTextVert = true;
    searchArgs.cueText = SettingsText(StrL("Search settings"), StrL("搜索设置"));
    search = new Edit;
    search->Create(searchArgs);
    SendMessageW(search->hwnd, EM_SETCUEBANNER, TRUE, (LPARAM)CWStrTemp(searchArgs.cueText));
    search->onTextChanged = MkMethod0<SettingsWnd, &SettingsWnd::QueryChanged>(this);
    search->onFocus = MkMethod0<SettingsWnd, &SettingsWnd::SearchFocusChanged>(this);
    search->onKillFocus = MkMethod0<SettingsWnd, &SettingsWnd::SearchFocusChanged>(this);
    SetWindowSubclass(search->hwnd, SettingsSearchEditProc, 1, (DWORD_PTR)this);
    searchButton = CreateWindowExW(0, L"BUTTON", CWStrTemp(SettingsText(StrL("Search"), StrL("搜索"))),
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_NOTIFY, 0, 0, 1, 1, hwnd,
                                   (HMENU)(INT_PTR)kSettingsSearchButtonId, GetInstance(), nullptr);
    clearSearchButton = CreateWindowExW(0, L"BUTTON", CWStrTemp(SettingsText(StrL("Clear search"), StrL("清除搜索"))),
                                        WS_CHILD | WS_TABSTOP | BS_OWNERDRAW | BS_NOTIFY, 0, 0, 1, 1, hwnd,
                                        (HMENU)(INT_PTR)kSettingsClearButtonId, GetInstance(), nullptr);
    SendMessageW(searchButton, WM_SETFONT, (WPARAM)font->GetHFont(), TRUE);
    SendMessageW(clearSearchButton, WM_SETFONT, (WPARAM)font->GetHFont(), TRUE);
    searchTip = wstr::Dup(ToWStrTemp(SettingsText(StrL("Search"), StrL("搜索"))));
    clearSearchTip = wstr::Dup(ToWStrTemp(SettingsText(StrL("Clear search"), StrL("清除搜索"))));
    searchTooltip =
        CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT,
                        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd, nullptr, GetInstance(), nullptr);
    if (searchTooltip) {
        TOOLINFOW tool{};
        tool.cbSize = sizeof(tool);
        tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS | TTF_TRANSPARENT;
        tool.hwnd = hwnd;
        tool.uId = (UINT_PTR)searchButton;
        tool.lpszText = const_cast<WCHAR*>(searchTip.s);
        SendMessageW(searchTooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
        tool.uId = (UINT_PTR)clearSearchButton;
        tool.lpszText = const_cast<WCHAR*>(clearSearchTip.s);
        SendMessageW(searchTooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
        SendMessageW(searchTooltip, WM_SETFONT,
                     (WPARAM)GetUserGuiFont(StrL("Microsoft YaHei"), DpiScaleByDpi(GetDpi(), 12))->GetHFont(), TRUE);
    }
    for (int i = 0; i < 6; i++) {
        navigation[i] = CreateWindowExW(0, L"BUTTON", CWStrTemp(SettingsCategory(i)),
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 1, 1, hwnd,
                                        (HMENU)(INT_PTR)(0x6000 + i), GetInstance(), nullptr);
        SendMessageW(navigation[i], WM_SETFONT, (WPARAM)font->GetHFont(), TRUE);
    }
    versionLabel = CreateWindowExW(0, L"STATIC", L"SumatraX\n" CURR_VERSION_STR, WS_CHILD | WS_VISIBLE | SS_OWNERDRAW,
                                   0, 0, 1, 1, hwnd, nullptr, GetInstance(), nullptr);
    SendMessageW(versionLabel, WM_SETFONT, (WPARAM)font->GetHFont(), TRUE);
    advancedSearchButton = CreateWindowExW(
        0, L"BUTTON", CWStrTemp(SettingsText(StrL("Search in advanced settings"), StrL("在高级设置中搜索"))),
        WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 1, 1, content->hwnd, (HMENU)(INT_PTR)kSettingsAdvancedSearchId,
        GetInstance(), nullptr);
    SendMessageW(advancedSearchButton, WM_SETFONT, (WPARAM)font->GetHFont(), TRUE);
    dropTheme = MakeDropDown(content->hwnd, font, IsUIRtl(), false);
    StrVec themeNames;
    themeNames.Append(SettingsText(StrL("Follow Windows"), StrL("跟随系统")));
    for (int i = 0; i < ThemeGetCount(); i++) {
        Str name = ThemeGetNameAt(i);
        if (str::EqI(name, StrL("Light"))) name = SettingsText(StrL("Light"), StrL("浅色"));
        if (str::EqI(name, StrL("Dark"))) name = SettingsText(StrL("Dark"), StrL("深色"));
        themeNames.Append(name);
    }
    dropTheme->SetItems(themeNames);
    CbSetCurrentSelection(dropTheme, str::EqI(gSettings->theme, StrL("System")) ? 0 : ThemeGetCurrentIndex() + 1);
    Card(0, SettingsText(StrL("Theme"), StrL("主题")),
         SettingsText(StrL("Applied and saved immediately."), StrL("修改后立即应用并保存。")), dropTheme);
    dropTheme->onSelectionChanged = MkMethod0<SettingsWnd, &SettingsWnd::PreviewTheme>(this);
    dropLanguage = MakeDropDown(content->hwnd, font, IsUIRtl(), false);
    StrVec languageNames;
    int languageIndex = 0;
    for (int i = 0; i < trans::GetLangsCount(); i++) {
        Str code = trans::GetLangCodeByIdxTemp(i);
        languages.Append(code);
        Str name = trans::GetLangNameByIdxTemp(i);
        if (str::EqI(code, StrL("cn"))) {
            name = StrL("简体中文");
        } else if (str::EqI(code, StrL("tw"))) {
            name = StrL("繁體中文");
        } else if (str::EqI(code, StrL("ja"))) {
            name = StrL("日本語");
        } else if (str::EqI(code, StrL("kr"))) {
            name = StrL("한국어");
        } else if (str::EqI(code, StrL("de"))) {
            name = StrL("Deutsch");
        } else if (str::EqI(code, StrL("fr"))) {
            name = StrL("Français");
        } else if (str::EqI(code, StrL("es"))) {
            name = StrL("Español");
        } else if (str::EqI(code, StrL("ru"))) {
            name = StrL("Русский");
        } else if (str::EqI(code, StrL("it"))) {
            name = StrL("Italiano");
        } else if (str::EqI(code, StrL("en"))) {
            name = StrL("English");
        }
        languageNames.Append(name);
        if (str::EqI(code, trans::GetCurrentLangCode())) {
            languageIndex = i;
        }
    }
    dropLanguage->SetItems(languageNames);
    CbSetCurrentSelection(dropLanguage, languageIndex);
    Card(0, SettingsText(StrL("Language"), StrL("界面语言")),
         SettingsText(StrL("Applied and saved immediately."), StrL("修改后立即应用并保存。")), dropLanguage);
    dropToolbar = MakeDropDown(content->hwnd, font, IsUIRtl(), false);
    StrVec toolbarModes;
    toolbarModes.Append(SettingsText(StrL("Show"), StrL("显示")));
    toolbarModes.Append(SettingsText(StrL("Hide"), StrL("隐藏")));
    toolbarModes.Append(SettingsText(StrL("Overlay"), StrL("悬浮")));
    dropToolbar->SetItems(toolbarModes);
    initialToolbar = ToolbarModeFromPrefs();
    CbSetCurrentSelection(dropToolbar, initialToolbar);
    Card(0, SettingsText(StrL("Toolbar"), StrL("工具栏")),
         SettingsText(StrL("Normal windows: show, hide or overlay."), StrL("普通窗口：显示、隐藏或悬浮。")),
         dropToolbar);
    BoolCard(0, SettingsText(StrL("Menu bar in tabbed windows"), StrL("标签窗口菜单栏")),
             SettingsText(StrL("Menu bar visibility when using tabs."), StrL("使用标签模式时的菜单栏。")),
             &Settings::showMenubarWithTabs);
    BoolCard(0, SettingsText(StrL("Menu bar in separate windows"), StrL("独立窗口菜单栏")),
             SettingsText(StrL("Menu bar visibility without tabs."), StrL("不使用标签模式时的菜单栏。")),
             &Settings::showMenubar);
    dropLayout = MakeDropDown(content->hwnd, font, IsUIRtl(), false);
    FillLayout();
    Card(1, SettingsText(StrL("Default layout"), StrL("默认阅读布局")),
         SettingsText(StrL("Applies to documents without a remembered view."), StrL("用于尚未保存阅读状态的文档。")),
         dropLayout);
    dropZoom = MakeDropDown(content->hwnd, font, IsUIRtl(), true);
    FillZoom();
    Card(1, SettingsText(StrL("Default zoom"), StrL("默认缩放")),
         SettingsText(StrL("Remembered document zoom takes precedence."), StrL("已记住的文档缩放优先。")), dropZoom);
    BoolCard(1, SettingsText(StrL("Bookmarks sidebar"), StrL("书签侧栏")),
             SettingsText(StrL("Show when the document contains bookmarks."), StrL("文档包含书签时显示侧栏。")),
             &Settings::showToc);
    BoolCard(1, SettingsText(StrL("Remember document view"), StrL("记住文档阅读状态")),
             SettingsText(StrL("Keep layout, zoom and position for each document."),
                          StrL("按文档保存布局、缩放与阅读位置。")),
             &Settings::rememberStatePerDocument);
    dropDocumentColors = MakeDropDown(content->hwnd, font, IsUIRtl(), false);
    StrVec colorNames;
    colorNames.Append(SettingsText(StrL("Original document colors"), StrL("文档原始颜色")));
    colorNames.Append(SettingsText(StrL("Smart theme colors"), StrL("智能跟随主题")));
    colorNames.Append(SettingsText(StrL("Legacy inversion"), StrL("传统反色")));
    dropDocumentColors->SetItems(colorNames);
    CbSetCurrentSelection(dropDocumentColors, (int)GetDocumentColorsFollowTheme());
    Card(1, SettingsText(StrL("Document colors"), StrL("文档颜色")),
         SettingsText(StrL("Separate from the window theme; applied immediately."),
                      StrL("与窗口主题分开设置，修改后立即生效。")),
         dropDocumentColors);
    BoolCard(2, SettingsText(StrL("Use tabs"), StrL("使用标签页")),
             SettingsText(StrL("Existing windows may require a restart; no windows are closed automatically."),
                          StrL("现有窗口可能需重启生效，不自动关闭文档。")),
             &Settings::useTabs);
    BoolCard(2, SettingsText(StrL("Reuse instance"), StrL("复用程序实例")),
             SettingsText(StrL("Opening another document reuses an existing instance."),
                          StrL("另开文档时复用已有程序实例。")),
             &Settings::reuseInstance);
    BoolCard(2, SettingsText(StrL("Restore session"), StrL("恢复上次会话")),
             SettingsText(StrL("Requires opened-file history; the preference is kept while disabled."),
                          StrL("依赖最近文件记忆；禁用时保留该项偏好。")),
             &Settings::restoreSession);
    BoolCard(2, SettingsText(StrL("New window position"), StrL("新窗口沿用位置")),
             SettingsText(StrL("Reuse the previous window position."), StrL("沿用原有窗口位置规则。")),
             &Settings::newWindowSamePosition);
    BoolCard(3, SettingsText(StrL("Remember opened files"), StrL("记住最近打开文件")),
             SettingsText(StrL("Turning this off clears opened-file history immediately."),
                          StrL("关闭后立即清理最近文件记录。")),
             &Settings::rememberOpenedFiles);
    if (showInverseSearch) {
        dropInverse = MakeDropDown(content->hwnd, font, IsUIRtl(), true);
        FillInverse();
        Card(3, SettingsText(StrL("TeX inverse search"), StrL("TeX 反向搜索")),
             SettingsText(StrL("Command run when double-clicking a PDF location."),
                          StrL("双击 PDF 位置时调用的现有命令。")),
             dropInverse);
    }
    ActionCard(3, SettingsText(StrL("External viewers and system options"), StrL("外部阅读器与系统选项")),
               SettingsText(StrL("Edit existing advanced fields without changing file associations."),
                            StrL("编辑既有高级字段，不自动更改文件关联。")),
               CmdAdvancedSettings);
    ActionCard(4, SettingsText(StrL("Keyboard shortcuts"), StrL("快捷键说明")),
               SettingsText(StrL("Open the existing shortcut reference."), StrL("查看现有快捷键说明。")),
               CmdHelpOpenKeyboardShortcuts);
    ActionCard(4, SettingsText(StrL("Custom shortcuts"), StrL("自定义快捷键")),
               SettingsText(StrL("Change keyboard shortcuts in advanced settings."), StrL("在高级设置中修改快捷键。")),
               CmdAdvancedSettings);
    Card(5, StrL("SumatraX " CURR_VERSION_STRA),
         SettingsText(StrL("A lightweight reader based on SumatraPDF."), StrL("基于 SumatraPDF 的轻量文档阅读器。")));
    BoolCard(5, SettingsText(StrL("Automatically check for updates"), StrL("自动检查更新")),
             SettingsText(StrL("Fork update provider is not configured; the stored preference is preserved."),
                          StrL("定制版更新源尚未配置，保留原有偏好但暂不启用。")),
             &Settings::checkForUpdates);
    ActionCard(5, SettingsText(StrL("SumatraX releases"), StrL("SumatraX 项目发布页")),
               SettingsText(StrL("No configured fork update provider. Open the project's own releases manually."),
                            StrL("定制版更新源尚未配置，可主动查看项目自己的发布页。")),
               CmdCheckUpdate);
    Card(5, SettingsText(StrL("License"), StrL("开源许可")),
         StrL("GPLv3 · SumatraPDF contributors; third-party licenses remain included."));
    ActionCard(5, SettingsText(StrL("Advanced settings"), StrL("高级设置")),
               SettingsText(StrL("Search and edit all remaining supported settings."),
                            StrL("搜索和编辑未迁入卡片的既有设置。")),
               CmdAdvancedSettings);
    OnRememberOpenedChanged();
    scrollBar = OverlayScrollbarCreate(content->hwnd, OverlayScrollbar::Type::Vert, OverlayScrollbar::Mode::Popup);
    Rect work = GetWorkAreaRect(HwndWindowRect(win->hwndFrame), win->hwndFrame);
    SetWindowPos(hwnd, nullptr, 0, 0, std::min(DpiScaleByDpi(GetDpi(), 940), work.dx),
                 std::min(DpiScaleByDpi(GetDpi(), 680), work.dy), SWP_NOMOVE | SWP_NOZORDER);
    Reflow();
    HwndCenterDialog(hwnd, win ? win->hwndFrame : nullptr);
    UpdateTheme();
    OnThemeChange();
    ready = true;
    accepted = true;
#if IS_DEBUG
    if (testOnly) return true;
#endif
    SetIsVisible(true);
    HwndSetFocus(search->hwnd);
    return true;
}
void ShowSettingsDialog(MainWindow* win) {
    if (!HasPermission(Perm::SavePreferences)) {
        return;
    }
    if (FocusAdvancedSettingsDialog()) return;
    if (gSettingsWnd) {
        HwndSetFocus(gSettingsWnd->hwnd);
        if (gSettingsWnd->search) {
            HwndSetFocus(gSettingsWnd->search->hwnd);
        }
        return;
    }
    auto* wnd = new SettingsWnd();
    wnd->closeOnEsc = false;
    wnd->onBeforeDelete = MkFunc0Void(ClearSettingsWnd);
    wnd->onClose = MkFunc1Void<WindowBase::CloseEvent*>(OnClose);
    wnd->onDestroy = MkFunc1Void<WindowBase::DestroyEvent*>(OnDestroy);
    wnd->SetFont(GetAppFont());
    bool ok = wnd->Create(win);
    if (!ok) {
        delete wnd;
        return;
    }
    gSettingsWnd = wnd;
}

void ShowSettingsDialogPage(MainWindow* win, int category) {
    ShowSettingsDialog(win);
    if (gSettingsWnd) {
        gSettingsWnd->SetPage(std::max(0, std::min(category, 5)));
    }
}

void RequestAdvancedSettings(MainWindow* win, Str query) {
    if (gSettingsWnd && !gSettingsWnd->deleteScheduled)
        gSettingsWnd->HandoffAdvanced(query, 0);
    else
        ShowAdvancedSettingsDialogQuery(win, query);
}

void RequestSettingsFileEditor(MainWindow*) {
    if (gSettingsWnd && !gSettingsWnd->deleteScheduled)
        gSettingsWnd->HandoffAdvanced({}, 0, CmdOpenSettingsFile);
    else
        OpenSettingsFileInEditor();
}

#if IS_DEBUG
static Str SettingsBoolName(bool Settings::* field) {
    if (field == &Settings::showToolbar) return StrL("showToolbar");
    if (field == &Settings::showMenubar) return StrL("showMenubar");
    if (field == &Settings::showMenubarWithTabs) return StrL("showMenubarWithTabs");
    if (field == &Settings::showToc) return StrL("showToc");
    if (field == &Settings::rememberStatePerDocument) return StrL("rememberStatePerDocument");
    if (field == &Settings::useTabs) return StrL("useTabs");
    if (field == &Settings::reuseInstance) return StrL("reuseInstance");
    if (field == &Settings::restoreSession) return StrL("restoreSession");
    if (field == &Settings::newWindowSamePosition) return StrL("newWindowSamePosition");
    if (field == &Settings::rememberOpenedFiles) return StrL("rememberOpenedFiles");
    if (field == &Settings::checkForUpdates) return StrL("checkForUpdates");
    return StrL("unknown");
}

TempStr SettingsHubResultTemp(Str action, Str argument, int value, int* exitCodeOut) {
    str::Builder out;
    auto finish = [&](int code) -> TempStr {
        if (exitCodeOut) *exitCodeOut = code;
        return ToStrTemp(out);
    };
    if (!gCli || !gCli->forTesting || len(gCli->appdataDir) == 0 || !gSettings) {
        out.Append(StrL("ERROR requires -for-testing and an isolated -appdata directory\n"));
        return finish(1);
    }
    if (str::Eq(action, StrL("open")) || str::Eq(action, StrL("openHidden"))) {
        if (len(gWindows) == 0 || !gWindows[0]) {
            out.Append(StrL("NOTREADY no-main-window\n"));
            return finish(2);
        }
        gSettingsTestHidden = str::Eq(action, StrL("openHidden"));
        SendMessageW(gWindows[0]->hwndFrame, WM_COMMAND, CmdOptions, 0);
        gSettingsTestHidden = false;
    }
    SettingsWnd* wnd = gSettingsWnd;
    if (!str::Eq(action, StrL("state")) && !str::Eq(action, StrL("open")) && !str::Eq(action, StrL("openHidden"))) {
        if (!wnd || !wnd->hwnd || wnd->deleteScheduled) {
            out.Append(StrL("NOTREADY no-settings-window\n"));
            return finish(2);
        }
        if (str::Eq(action, StrL("page"))) {
            if (value < 0 || value >= 6) {
                out.Append(StrL("ERROR page must be 0..5\n"));
                return finish(1);
            }
            SendMessageW(wnd->navigation[value], BM_CLICK, 0, 0);
        } else if (str::Eq(action, StrL("query"))) {
            SetWindowTextW(wnd->search->hwnd, CWStrTemp(argument));
        } else if (str::Eq(action, StrL("advancedSearch"))) {
            if (!wnd->noSearchResults) {
                out.Append(StrL("ERROR advanced-search-only-for-no-results\n"));
                return finish(1);
            }
            SendMessageW(wnd->advancedSearchButton, BM_CLICK, 0, 0);
        } else if (str::Eq(action, StrL("focusInput"))) {
            MSG message{};
            message.hwnd = wnd->hwnd;
            message.message = str::Eq(argument, StrL("keyboard")) ? WM_KEYDOWN : WM_LBUTTONDOWN;
            message.wParam = VK_TAB;
            wnd->PreTranslateMessage(message);
        } else if (str::Eq(action, StrL("searchButton"))) {
            SendMessageW(str::Eq(argument, StrL("clear")) ? wnd->clearSearchButton : wnd->searchButton, BM_CLICK, 0, 0);
        } else if (str::Eq(action, StrL("searchKey"))) {
            HwndSetFocus(wnd->search->hwnd);
            MSG message{};
            message.hwnd = wnd->search->hwnd;
            message.message = WM_KEYDOWN;
            message.wParam = str::Eq(argument, StrL("escape")) ? VK_ESCAPE : VK_RETURN;
            wnd->PreTranslateMessage(message);
            if (!wnd->deleteScheduled) {
                message.message = WM_KEYUP;
                wnd->PreTranslateMessage(message);
            }
        } else if (str::Eq(action, StrL("theme"))) {
            int index = -1;
            if (str::EqI(argument, StrL("System"))) index = 0;
            for (int i = 0; i < len(wnd->dropTheme->items) && index < 0; i++) {
                if (str::EqI(argument, wnd->dropTheme->items[i])) index = i;
            }
            if (index < 0) {
                out.Append(StrL("ERROR unknown-theme\n"));
                return finish(1);
            }
            HWND combo = wnd->dropTheme->hwnd;
            SendMessageW(combo, CB_SETCURSEL, index, 0);
            SendMessageW(GetParent(combo), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(combo), CBN_SELCHANGE), (LPARAM)combo);
        } else if (str::Eq(action, StrL("toolbar"))) {
            int mode = str::EqI(argument, StrL("hide"))      ? kToolbarHide
                       : str::EqI(argument, StrL("overlay")) ? kToolbarOverlay
                                                             : kToolbarShow;
            HWND combo = wnd->dropToolbar->hwnd;
            SendMessageW(combo, CB_SETCURSEL, mode, 0);
            SendMessageW(GetParent(combo), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(combo), CBN_SELCHANGE), (LPARAM)combo);
        } else if (str::Eq(action, StrL("history"))) {
            if ((wnd->chkRememberOpened->IsChecked() ? 1 : 0) != (value ? 1 : 0))
                SendMessageW(wnd->chkRememberOpened->hwnd, BM_CLICK, 0, 0);
        } else if (str::Eq(action, StrL("handoff"))) {
            int choice = str::Eq(argument, StrL("save")) ? 1 : str::Eq(argument, StrL("discard")) ? 2 : 3;
            if (choice == 1 && !wnd->chkRememberOpened->IsChecked()) {
                out.Append(StrL("ERROR saving history-disabled preferences is excluded\n"));
                return finish(1);
            }
            bool moved = wnd->HandoffAdvanced(wnd->page == 3   ? StrL("ExternalViewers")
                                              : wnd->page == 4 ? StrL("Shortcuts")
                                                               : Str{},
                                              choice);
            out.Append(fmt("handoff=%d\n", moved ? 1 : 0));
        } else if (str::Eq(action, StrL("resize")) || str::Eq(action, StrL("size"))) {
            int width = 760, height = 520;
            if (sscanf_s(CStrTemp(argument), "%dx%d", &width, &height) != 2) {
                out.Append(StrL("ERROR expected client widthxheight\n"));
                return finish(1);
            }
            RECT frame{0, 0, DpiScaleByDpi(wnd->GetDpi(), std::max(760, width)),
                       DpiScaleByDpi(wnd->GetDpi(), std::max(520, height))};
            AdjustWindowRectEx(&frame, (DWORD)GetWindowLongPtrW(wnd->hwnd, GWL_STYLE), FALSE,
                               (DWORD)GetWindowLongPtrW(wnd->hwnd, GWL_EXSTYLE));
            Rect old = HwndWindowRect(wnd->hwnd);
            Rect work = GetWorkAreaRect(old, wnd->hwnd);
            int dx = std::min((int)(frame.right - frame.left), work.dx),
                dy = std::min((int)(frame.bottom - frame.top), work.dy);
            SetWindowPos(wnd->hwnd, nullptr, std::max(work.x, std::min(old.x, work.Right() - dx)),
                         std::max(work.y, std::min(old.y, work.Bottom() - dy)), dx, dy, SWP_NOZORDER | SWP_NOACTIVATE);
        } else if (str::Eq(action, StrL("focus"))) {
            HWND field = nullptr;
            for (auto* card : wnd->cards) {
                if ((card->boolField && str::Eq(argument, SettingsBoolName(card->boolField))) ||
                    str::EqI(argument, card->title))
                    field = card->field;
            }
            if (str::Eq(argument, StrL("toolbar"))) field = wnd->dropToolbar->hwnd;
            if (str::Eq(argument, StrL("theme"))) field = wnd->dropTheme->hwnd;
            if (str::Eq(argument, StrL("inverseSearch")) && wnd->dropInverse) field = wnd->dropInverse->hwnd;
            if (!field || !IsWindowEnabled(field)) {
                out.Append(StrL("ERROR unavailable-focus-target\n"));
                return finish(1);
            }
            wnd->EnsureFieldVisible(field);
            HwndSetFocus(field);
        } else if (str::Eq(action, StrL("tab"))) {
            MSG message{};
            message.hwnd = GetFocus();
            message.message = WM_KEYDOWN;
            message.wParam = VK_TAB;
            wnd->PreTranslateMessage(message);
        } else if (str::Eq(action, StrL("toggle"))) {
            SettingsCard* target = nullptr;
            for (auto* card : wnd->cards) {
                if (card->boolField && str::Eq(argument, SettingsBoolName(card->boolField))) target = card;
            }
            if (!target || !IsWindowEnabled(target->field) || target->boolField == &Settings::rememberOpenedFiles) {
                out.Append(StrL("ERROR unsupported-or-history-toggle\n"));
                return finish(1);
            }
            SendMessageW(target->field, BM_CLICK, 0, 0);
        } else if (str::Eq(action, StrL("save"))) {
            if (!wnd->chkRememberOpened || !wnd->chkRememberOpened->IsChecked()) {
                out.Append(StrL("ERROR saving history-disabled preferences is excluded from this driver\n"));
                return finish(1);
            }
            wnd->OnOk();
        } else if (str::Eq(action, StrL("cancel"))) {
            wnd->OnCancel();
        } else {
            out.Append(StrL("ERROR unknown-action\n"));
            return finish(1);
        }
    }
    wnd = gSettingsWnd;
    bool open = wnd && wnd->hwnd && !wnd->deleteScheduled;
    out.Append(
        fmt("open=%d page=%d theme=%s settings.useTabs=%d settings.reuseInstance=%d settings.restoreSession=%d\n",
            open ? 1 : 0, wnd ? wnd->page : -1, gSettings->theme, gSettings->useTabs ? 1 : 0,
            gSettings->reuseInstance ? 1 : 0, gSettings->restoreSession ? 1 : 0));
    out.Append(fmt("advancedQuery=%s\n", gSettingsTestAdvancedQuery));
    MainWindow* actual = len(gWindows) > 0 ? gWindows[0] : nullptr;
    out.Append(
        fmt("toolbar.canonical=%d toolbar.stored=%s settings.showMenubar=%d settings.showMenubarWithTabs=%d "
            "actual.toolbar=%d actual.menuTabbed=%d actual.menuSeparate=%d\n",
            ToolbarModeFromPrefs(), gSettings->toolbar, gSettings->showMenubar ? 1 : 0,
            gSettings->showMenubarWithTabs ? 1 : 0,
            actual && actual->hwndToolbar && IsWindowVisible(actual->hwndToolbar) ? 1 : 0,
            actual && actual->hwndMenuReBar && IsWindowVisible(actual->hwndMenuReBar) ? 1 : 0,
            actual && GetMenu(actual->hwndFrame) ? 1 : 0));
    if (!open) return finish(0);
    out.Append(fmt("hiddenTest=%d windowVisible=%d noResults=%d advancedVisible=%d focusCues=%d\n",
                   wnd->testOnly ? 1 : 0, IsWindowVisible(wnd->hwnd) ? 1 : 0, wnd->noSearchResults ? 1 : 0,
                   (GetWindowLongPtrW(wnd->advancedSearchButton, GWL_STYLE) & WS_VISIBLE) ? 1 : 0,
                   (SendMessageW(wnd->hwnd, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) ? 0 : 1));
    Rect client = HwndClientRect(wnd->hwnd), viewport = HwndClientRect(wnd->content->hwnd);
    Rect edit = HwndMapRectToWindow(HwndClientRect(wnd->search->hwnd), wnd->search->hwnd, wnd->hwnd);
    Rect searchButton = HwndMapRectToWindow(HwndClientRect(wnd->searchButton), wnd->searchButton, wnd->hwnd);
    Rect clearButton = HwndMapRectToWindow(HwndClientRect(wnd->clearSearchButton), wnd->clearSearchButton, wnd->hwnd);
    out.Append(fmt(
        "search=%d,%d,%d,%d edit=%d,%d,%d,%d searchButton=%d,%d,%d,%d clearButton=%d,%d,%d,%d "
        "clearVisible=%d ime=%d\n",
        wnd->searchRect.x, wnd->searchRect.y, wnd->searchRect.dx, wnd->searchRect.dy, edit.x, edit.y, edit.dx, edit.dy,
        searchButton.x, searchButton.y, searchButton.dx, searchButton.dy, clearButton.x, clearButton.y, clearButton.dx,
        clearButton.dy, IsWindowVisible(wnd->clearSearchButton) ? 1 : 0, wnd->searchImeComposing ? 1 : 0));
    MINMAXINFO minimum{};
    SendMessageW(wnd->hwnd, WM_GETMINMAXINFO, 0, (LPARAM)&minimum);
    LOGFONTW fontInfo{};
    GetObjectW(wnd->GetHFont(), sizeof(fontInfo), &fontInfo);
    out.Append(
        fmt("layout.client=%d,%d viewport=%d,%d scrollY=%d maxScrollY=%d minimum=%d,%d dpi=%d fontHeight=%d dirty=%d "
            "toolbar.initial=%d toolbar.draft=%d\n",
            client.dx, client.dy, viewport.dx, viewport.dy, wnd->scrollY, std::max(0, wnd->contentDy - viewport.dy),
            (int)minimum.ptMinTrackSize.x, (int)minimum.ptMinTrackSize.y, wnd->GetDpi(), (int)fontInfo.lfHeight,
            wnd->HasUnsavedChanges() ? 1 : 0, wnd->initialToolbar, CbGetCurrentSelection(wnd->dropToolbar)));
    int visible = 0;
    for (auto* card : wnd->cards) {
        if (card->top >= 0) {
            out.Append(fmt("card=%s\n", card->title));
            int comboTextWidth = 0;
            if (card->combo) {
                auto* drop = (DropDown*)card->control;
                int selected = CbGetCurrentSelection(drop);
                if (selected >= 0 && selected < len(drop->items))
                    comboTextWidth = PlatformFontMeasureText(wnd->font, drop->items[selected]).dx;
            }
            out.Append(
                fmt("cardLayout.page=%d height=%d stacked=%d categoryHeight=%d titleHeight=%d "
                    "detailHeight=%d textWidth=%d fieldWidth=%d fieldTop=%d comboTextWidth=%d\n",
                    card->page, card->height, card->stacked ? 1 : 0, card->categoryBounds.dy, card->titleBounds.dy,
                    card->detailBounds.dy, card->titleBounds.dx, card->fieldBounds.dx, card->fieldBounds.y,
                    comboTextWidth));
            visible++;
        }
        if (card->field) {
            Rect bounds = HwndWindowRect(card->field);
            WCHAR type[64]{};
            GetClassNameW(card->field, type, dimof(type));
            bool focused = GetFocus() == card->field || IsChild(card->field, GetFocus());
            out.Append(fmt("control=%s class=%s enabled=%d rect=%d,%d,%d,%d focus=%d help=%s\n", card->title,
                           ToUtf8Temp(WStr(type)), IsWindowEnabled(card->field) ? 1 : 0, bounds.x, bounds.y, bounds.dx,
                           bounds.dy, focused ? 1 : 0, card->detail));
        }
        if (card->boolField) {
            out.Append(fmt("field=%s initial=%d draft=%d settings=%d\n", SettingsBoolName(card->boolField),
                           card->initialBool ? 1 : 0,
                           SendMessageW(card->field, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0,
                           gSettings->*(card->boolField) ? 1 : 0));
        }
    }
    out.Append(fmt("cards=%d visible=%d initialTheme=%s query=%s\n", len(wnd->cards), visible, wnd->startTheme,
                   wnd->search->GetTextTemp()));
    return finish(0);
}
#endif
