/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"
#include <cmath>
#include <utility>
#include "base/Win.h"
#include "base/Pixmap.h"
#include "gui/Dpi.h"
#include "gui/ChromeStyle.h"

#include "gui/UIModels.h"

#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/TabsCtrl.h"

// Forward declaration - defined in MainWindow.cpp
struct MainWindow;
MainWindow* FindMainWindowByHwnd(HWND hwnd);

//--- Tabs
//
// TabsCtrl is a VirtCtrl hosted in its own child HWND so the frame can
// SetWindowPos it, and so the drag loop can capture the mouse and map to
// screen coordinates. Each tab is a TabCtrl child with a VirtCloseButton.

static Kind kindTabs = "tabs";
static Kind kindTabCtrl = "tabCtrl";

using Gdiplus::Bitmap;
using Gdiplus::CompositingQualityHighQuality;
using Gdiplus::Font;
using Gdiplus::Graphics;
using Gdiplus::SolidBrush;
using Gdiplus::StringAlignmentCenter;
using Gdiplus::StringFormat;
using Gdiplus::TextRenderingHintClearTypeGridFit;
using Gdiplus::UnitPixel;

static const WStr kTabsCtrlClassName = L"SumatraTabsCtrlClass";

// hwnd is kept LTR (like the canvas); UI direction comes from the parent frame
static bool IsTabsRtl(HWND hwnd) {
    HWND parent = GetParent(hwnd);
    return parent && HwndIsRtl(parent);
}

TabInfo::~TabInfo() {
    str::Free(text);
    str::Free(tooltip);
    str::Free(pageText);
}

static Gdiplus::Color GdipCol(Color c) {
    return GdiRgbFromColor(c);
}

// the text stays readable on a tab that carries a color of its own
static Color TabTextColorForBackground(Color text, Color tabBg) {
    if (abs((int)GetLightness(text) - (int)GetLightness(tabBg)) >= 80) {
        return text;
    }
    return IsLightColor(tabBg) ? kColBlack : kColWhite;
}

static Pixmap* gAppIconPixmap = nullptr;

static Pixmap* GetAppIconPixmap(int size) {
    if (gAppIconPixmap && gAppIconPixmap->width == size) {
        return gAppIconPixmap;
    }
    if (gAppIconPixmap) {
        if (gAppIconPixmap->hbmp) {
            DeleteObject(gAppIconPixmap->hbmp);
        }
        delete gAppIconPixmap;
        gAppIconPixmap = nullptr;
    }

    HICON hIcon =
        (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, LR_DEFAULTCOLOR);
    if (!hIcon) {
        HWND root = GetForegroundWindow();
        if (root) {
            hIcon = (HICON)GetClassLongPtr(root, GCLP_HICONSM);
        }
    }
    if (!hIcon) {
        return nullptr;
    }

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HDC hdcMem = CreateCompatibleDC(nullptr);
    HBITMAP hbm = CreateDIBSection(hdcMem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hbm || !bits) {
        if (hdcMem) {
            DeleteDC(hdcMem);
        }
        return nullptr;
    }
    HGDIOBJ oldBmp = SelectObject(hdcMem, hbm);
    DrawIconEx(hdcMem, 0, 0, hIcon, size, size, 0, nullptr, DI_NORMAL);
    SelectObject(hdcMem, oldBmp);
    DeleteDC(hdcMem);

    auto* pm = new Pixmap();
    pm->width = size;
    pm->height = size;
    pm->stride = size * 4;
    pm->format = PixmapFormat::BGRA8;
    pm->hasAlpha = true;
    pm->premultiplied = false;
    pm->hbmp = hbm;
    pm->data = (u8*)bits;
    gAppIconPixmap = pm;
    return pm;
}

//--- TabCtrl: one tab

// Tab bodies fill their slots; the concave bottom feet extend into adjacent slots.
constexpr int kTabFootDip = ChromeStyle::tabFoot;
constexpr int kTabRadiusDip = ChromeStyle::tabRadius;
// gap between the tab's top and the card
constexpr int kTabCardMarginYDip = ChromeStyle::tabTop;
constexpr int kTabInactiveCloseDip = 84;
constexpr int kTabContentPadDip = 8;
constexpr int kTabCloseEdgeDip = 4;
constexpr UINT_PTR kTabAnimationTimer = 1;
constexpr int kTabAnimationMs = 200;

struct TabVisualGeometry {
    Rect card;
    Rect icon;
    int foot = 0;
    int radius = 0;
};

// paints the tab (background, title, dirty dot) and hosts its ✕. It doesn't own
// its TabInfo: the control's `tabs` does
struct TabCtrl : VirtCtrl {
    TabsCtrl* tabsCtrl = nullptr;
    TabInfo* ti = nullptr;
    VirtCloseButton* closeBtn = nullptr;
    Size idealSize;
    // the ✕ glyph itself, inside the close button's larger hit area
    Rect rClose;
    int targetX = 0;
    int animationFromX = 0;
    ULONGLONG animationStart = 0;
    bool positioned = false;

    TabCtrl();
    ~TabCtrl() override = default;

    int Idx();
    bool IsSelected();
    bool IsUnderMouse();
    bool CloseVisible();
    TabVisualGeometry VisualGeometry(Rect r);
    Color BgColor();

    Size GetIdealSize() override;
    void SetBounds(Rect) override;
    void MoveTo(Rect, bool animate);
    bool Animate(ULONGLONG now);
    void Paint(VirtPaintCtx&) override;
    void OnMouseDown(VirtMouseEvent*);
    void OnMouseUp(VirtMouseEvent*);
    void OnGetTooltip(VirtTooltipEvent*);
    void OnCloseClick(VirtMouseEvent* ev = nullptr);
};

struct TabCloseButton : VirtCloseButton {
    void Paint(VirtPaintCtx& ctx) override {
        Rect r = ctx.content;
        bool hovered = HasFlag(vwfHovered);
        HWND hwnd = GetHwnd();
        int mirrorDx = HwndIsRtl(hwnd) ? HwndClientRect(hwnd).dx : 0;
        if (mirrorDx) {
            r.x = mirrorDx - r.Right();
        }
        if (hovered) {
            ctx.gfx->FillEllipse(r, GetColor(kColCloseCircleHover));
        }
        int cx = r.x + r.dx / 2;
        int cy = r.y + r.dy / 2;
        int arm = std::min(DpiScale(8), std::min(r.dx, r.dy)) / 2;
        Color color = GetColor(hovered ? kColCloseXHover : kColCloseX);
        float stroke = (float)DpiScale(140) / 100.0f;
        ctx.gfx->DrawLineAA({cx - arm, cy - arm}, {cx + arm, cy + arm}, color, stroke);
        ctx.gfx->DrawLineAA({cx + arm, cy - arm}, {cx - arm, cy + arm}, color, stroke);
    }
};

TabCtrl::TabCtrl() {
    kind = kindTabCtrl;
    colorDefaults = gColsTab;
    nColors = kColTabCount;
    onMouseDown = MkMethod1<TabCtrl, VirtMouseEvent*, &TabCtrl::OnMouseDown>(this);
    onMouseUp = MkMethod1<TabCtrl, VirtMouseEvent*, &TabCtrl::OnMouseUp>(this);
    onGetTooltip = MkMethod1<TabCtrl, VirtTooltipEvent*, &TabCtrl::OnGetTooltip>(this);
    closeBtn = new TabCloseButton();
    closeBtn->onClick = MkMethod1<TabCtrl, VirtMouseEvent*, &TabCtrl::OnCloseClick>(this);
    closeBtn->visibility = Visibility::Collapse;
    AddChild(closeBtn);
}

int TabCtrl::Idx() {
    return tabsCtrl ? VecFind(tabsCtrl->tabs, ti) : -1;
}

bool TabCtrl::IsSelected() {
    int idx = Idx();
    if (idx < 0) {
        return false;
    }
    TabsCtrl* tc = tabsCtrl;
    if (tc->IsValidIdx(tc->tabForceShowSelected)) {
        return idx == tc->tabForceShowSelected;
    }
    return idx == tc->selectedIdx;
}

bool TabCtrl::IsUnderMouse() {
    return tabsCtrl && tabsCtrl->tabHighlighted == Idx();
}

Color TabCtrl::BgColor() {
    Color selected = GetColor(kColTabBg);
    Color inactive = GetColor(kColTabInactiveBg);
    bool isSelected = IsSelected();
    bool isUnderMouse = IsUnderMouse();
    // a tab with a color of its own keeps it, shaded when it isn't selected
    if (!IsSpecialColor(ti->tabColor)) {
        if (isSelected) {
            return ti->tabColor;
        }
        return AccentColor(ti->tabColor, isUnderMouse ? 35 : 25);
    }
    if (isSelected) {
        return selected;
    }
    return isUnderMouse ? AccentColor(inactive, 10) : inactive;
}

Size TabCtrl::GetIdealSize() {
    return idealSize;
}

void TabCtrl::SetBounds(Rect r) {
    VirtCtrl::SetBounds(r);
    if (r.IsEmpty()) {
        rClose = {r.x, r.y, 0, 0};
        closeBtn->SetBounds(rClose);
        closeBtn->visibility = Visibility::Collapse;
        return;
    }
    int size = std::min(DpiScale(ChromeStyle::closeHit), std::min(r.dx, r.dy));
    int pad = std::min(DpiScale(kTabCloseEdgeDip), std::max(0, (r.dx - size) / 2));
    int x = IsTabsRtl(GetHwnd()) ? r.x + pad : r.Right() - pad - size;
    int y = r.y + (r.dy - size) / 2 + (tabsCtrl ? tabsCtrl->ContentDy() : 0);
    rClose = {x, y, size, size};
    closeBtn->padding = {};
    closeBtn->SetBounds(rClose);
    closeBtn->visibility = CloseVisible() ? Visibility::Visible : Visibility::Collapse;
}

// Active tabs reserve the close target before the favicon, as Chrome does.
bool TabCtrl::CloseVisible() {
    return bounds.dx > 0 && ti->canClose &&
           (IsSelected() || bounds.dx >= DpiScaleByDpi(DpiGetForHwnd(GetHwnd()), kTabInactiveCloseDip));
}

TabVisualGeometry TabCtrl::VisualGeometry(Rect r) {
    DpiScope scope(GetHwnd());
    TabVisualGeometry result;
    result.foot = std::min(DpiScale(kTabFootDip), std::max(0, (r.dx - DpiScale(12)) / 4));
    int marginY = std::min(DpiScale(kTabCardMarginYDip), std::max(0, (r.dy - 1) / 2));
    int offset = tabsCtrl ? tabsCtrl->ContentDy() : 0;
    int y = std::max(r.y, std::min(r.Bottom() - 1, r.y + marginY + offset));
    int padding = std::min(DpiScale(kTabContentPadDip), std::max(0, r.dx / 2));
    result.card = {r.x + padding, y, std::max(0, r.dx - 2 * padding),
                   std::max(1, std::min(r.dy - 2 * marginY, r.Bottom() - y))};
    result.radius = std::max(0, std::min(DpiScale(kTabRadiusDip), std::min(r.dx / 4, result.card.dy / 2)));
    bool close = CloseVisible();
    bool showIcon = !close || r.dx - 2 * DpiScale(kTabContentPadDip) >= DpiScale(16 + 16 + 4);
    int size = showIcon ? std::max(0, std::min(DpiScale(16), std::min(r.dx, result.card.dy))) : 0;
    bool centerIcon = !close && result.card.dx < DpiScale(16);
    int x = centerIcon ? r.x + (r.dx - size) / 2 : IsTabsRtl(GetHwnd()) ? result.card.Right() - size : result.card.x;
    int centerY = r.y + r.dy / 2 + offset;
    int iconY = std::max(r.y, std::min(r.Bottom() - size, centerY - size / 2));
    result.icon = {x, iconY, size, size};
    return result;
}

static void PaintTabBackground(Gfx* gfx, Rect r, int radius, int foot, Color color) {
    radius = std::min(radius, r.dy / 2);
    foot = std::min(foot, r.dy / 2);
    Vec<Point> quads;
    auto addBand = [&](int y1, int y2, int inset1, int inset2) {
        VecAppend(quads, {r.x + inset1, y1});
        VecAppend(quads, {r.Right() - inset1, y1});
        VecAppend(quads, {r.Right() - inset2, y2});
        VecAppend(quads, {r.x + inset2, y2});
    };
    auto arcInset = [](int radius, int y) {
        return radius - (int)std::lround(std::sqrt((double)radius * radius - (double)y * y));
    };
    // Fill the contour directly so the feet never erase a neighboring tab's background.
    for (int y = 0; y < radius; y++) {
        addBand(r.y + y, r.y + y + 1, arcInset(radius, radius - y), arcInset(radius, radius - y - 1));
    }
    if (r.dy > radius + foot) {
        addBand(r.y + radius, r.Bottom() - foot, 0, 0);
    }
    for (int y = 0; y < foot; y++) {
        addBand(r.Bottom() - foot + y, r.Bottom() - foot + y + 1, -arcInset(foot, y), -arcInset(foot, y + 1));
    }
    gfx->FillQuads(quads.els, len(quads) / 4, color);
}

void TabCtrl::Paint(VirtPaintCtx& ctx) {
    Gfx* gfx = ctx.gfx;
    HWND hwnd = GetHwnd();
    Rect r = ctx.bounds;
    if (r.IsEmpty()) {
        return;
    }
    Color tabBgCol = BgColor();
    bool isSelected = IsSelected();
    bool isUnderMouse = IsUnderMouse();
    bool isRtl = IsTabsRtl(hwnd);
    PlatformFont* font = tabsCtrl->GetFont();

    // content is centered on cy, which contentDy lifts to the caption buttons' center line
    int offY = tabsCtrl->ContentDy();
    int cy = r.y + (r.dy / 2) + offY;
    TabVisualGeometry geometry = VisualGeometry(r);
    int foot = geometry.foot;
    Rect cardRect = geometry.card;
    int radius = geometry.radius;

    if (isSelected || isUnderMouse) {
        Color fill = isSelected
                         ? (IsSpecialColor(ti->tabColor) ? ChromeStyle::Surface(IsLightColor(tabBgCol)) : tabBgCol)
                         : ChromeStyle::Overlay(ChromeStyle::Bar(IsLightColor(tabBgCol)),
                                                ChromeStyle::Text(IsLightColor(tabBgCol)), 0x1A);
        Rect background = {r.x, cardRect.y, r.dx, r.Bottom() - cardRect.y};
        Rect clip = {r.x - foot, r.y, r.dx + 2 * foot, r.dy};
        gfx->PushClip(clip.Intersect(ctx.clip));
        PaintTabBackground(gfx, background, radius, foot, fill);
        gfx->PopClip();
    }
    gfx->PushClip(r);

    Color textColor;
    if (isSelected) {
        Color cardBg = IsSpecialColor(ti->tabColor) ? ChromeStyle::Surface(IsLightColor(tabBgCol)) : tabBgCol;
        textColor = TabTextColorForBackground(ChromeStyle::Text(IsLightColor(cardBg)), cardBg);
        closeBtn->SetColor(kColCloseCircle, cardBg);
        closeBtn->SetColor(kColCloseCircleHover, ChromeStyle::Overlay(cardBg, textColor, 0x1A));
        closeBtn->SetColor(kColCloseX, textColor);
        closeBtn->SetColor(kColCloseXHover, textColor);
    } else {
        if (isUnderMouse) {
            Color hoverBg = ChromeStyle::Overlay(ChromeStyle::Bar(IsLightColor(tabBgCol)),
                                                 ChromeStyle::Text(IsLightColor(tabBgCol)), 0x1A);
            textColor = ChromeStyle::Text(IsLightColor(tabBgCol));
            closeBtn->SetColor(kColCloseCircle, hoverBg);
            closeBtn->SetColor(kColCloseCircleHover, ChromeStyle::Overlay(hoverBg, textColor, 0x1A));
            closeBtn->SetColor(kColCloseX, textColor);
            closeBtn->SetColor(kColCloseXHover, textColor);
        } else {
            textColor = ChromeStyle::Text(IsLightColor(tabBgCol));
            closeBtn->SetColor(kColCloseCircle, tabBgCol);
            closeBtn->SetColor(kColCloseCircleHover, ChromeStyle::Overlay(tabBgCol, textColor, 0x1A));
            closeBtn->SetColor(kColCloseX, textColor);
            closeBtn->SetColor(kColCloseXHover, textColor);
        }

        // Draw vertical separator between inactive tabs (like Chrome)
        int myIdx = Idx();
        bool nextIsActiveOrHover = false;
        if (tabsCtrl && myIdx >= 0 && myIdx + 1 < tabsCtrl->TabCount()) {
            TabCtrl* nextTab = tabsCtrl->TabCtrlAt(myIdx + 1);
            if (nextTab && (nextTab->IsSelected() || nextTab->IsUnderMouse())) {
                nextIsActiveOrHover = true;
            }
        }
        if (!isUnderMouse && !nextIsActiveOrHover && myIdx + 1 < tabsCtrl->TabCount()) {
            int sepDx = DpiScale(2);
            int sepDy = DpiScale(18);
            int sepY = cy - (sepDy / 2);
            Color sepCol = IsLightColor(tabBgCol) ? MkRgb(0xA6, 0xAC, 0xB5) : MkRgb(0x4E, 0x52, 0x58);
            int sepX = isRtl ? (r.x - (sepDx / 2)) : (r.x + r.dx - (sepDx / 2));
            gfx->FillRect({sepX, sepY, sepDx, sepDy}, sepCol);
        }
    }

    if (ti->isError) {
        textColor = IsLightColor(tabBgCol) ? MkRgb(0xC4, 0x1E, 0x1E) : MkRgb(0xFF, 0x6A, 0x6A);
    }

    // Draw document favicon on the left (like Chrome)
    Rect rIcon = geometry.icon;
    Pixmap* pm = rIcon.dx > 0 ? GetAppIconPixmap(rIcon.dx) : nullptr;
    if (pm) {
        gfx->DrawPixmap(pm, rIcon);
    }

    // draw text
    Rect rTxt = {cardRect.x, cy - (r.dy / 2), cardRect.dx, r.dy};
    int textGap = DpiScale(8);
    bool closeVisible = CloseVisible();
    if (isRtl) {
        int textLeft = closeVisible ? rClose.Right() : cardRect.x;
        int textRight = rIcon.x - textGap;
        rTxt.x = textLeft;
        rTxt.dx = std::max(0, textRight - textLeft);
    } else {
        int textLeft = rIcon.Right() + textGap;
        int textRight = closeVisible ? rClose.x : cardRect.Right();
        rTxt.x = textLeft;
        rTxt.dx = std::max(0, textRight - textLeft);
    }

    PlatformFont* pageFont = font;
    int pageDx = 0;
    bool showTitle = rTxt.dx >= DpiScale(20);
    if (showTitle && len(ti->pageText) > 0) {
        PlatformFont* scaled = GetScaledPlatformFont(font, 85);
        if (scaled) {
            pageFont = scaled;
        }
        pageDx = gfx->MeasureText(ti->pageText, pageFont).dx;
        if (pageDx + DpiScale(12) >= rTxt.dx) {
            pageDx = 0;
        }
    }

    Rect rFile = rTxt;
    Rect rPage{};
    if (pageDx > 0) {
        if (isRtl) {
            rPage = {rTxt.x, rTxt.y, pageDx, rTxt.dy};
            rFile.x = rTxt.x + pageDx;
            rFile.dx = rTxt.dx - pageDx;
        } else {
            rFile.dx = rTxt.dx - pageDx;
            rPage = {rFile.Right(), rTxt.y, pageDx, rTxt.dy};
        }
    }

    u32 fmt = gfxTextEllipsis | gfxTextVCenter | (isRtl ? gfxTextRight : gfxTextLeft);
    if (showTitle) {
        gfx->DrawText(ti->text, rFile, fmt, font, textColor);
    }
    if (pageDx > 0) {
        Color pageCol = AccentColor(textColor, 40);
        u32 pageFmt = gfxTextVCenter | gfxTextNoClip | (isRtl ? gfxTextRight : gfxTextLeft);
        gfx->DrawText(ti->pageText, rPage, pageFmt, pageFont, pageCol);
    }

    // draw red dot after tab text for dirty (unsaved) tabs
    if (ti->isDirty) {
        int dotRadius = std::max(1, std::min(DpiScale(showTitle ? 3 : 2), r.dx / 4));
        int textDx = showTitle ? std::min(gfx->MeasureText(ti->text, font).dx, rFile.dx) : 0;
        int textEnd = showTitle ? (isRtl ? rFile.Right() : rFile.x + textDx) : rIcon.Right();
        int maxX = (showTitle ? rFile.Right() : r.Right()) - (dotRadius * 2);
        int dotX = std::max(r.x, std::min(textEnd + dotRadius, maxX));
        int dotY = cy - dotRadius;
        gfx->FillEllipse({dotX, dotY, dotRadius * 2, dotRadius * 2}, MkRgb(0xEE, 0x22, 0x22));
    }
    gfx->PopClip();
}

//--- NewTabBtn: the "+" after the last tab

// Chrome-like: a separator, then a "+" with a round hover background
struct NewTabBtn : VirtCtrl {
    TabsCtrl* tabsCtrl = nullptr;
    bool isHovered = false;

    NewTabBtn();
    ~NewTabBtn() override = default;

    void Paint(VirtPaintCtx&) override;
    void OnClick(VirtMouseEvent*);
    void OnMouseEnter();
    void OnMouseLeave();
};

NewTabBtn::NewTabBtn() {
    onClick = MkMethod1<NewTabBtn, VirtMouseEvent*, &NewTabBtn::OnClick>(this);
    onMouseEnter = MkMethod0<NewTabBtn, &NewTabBtn::OnMouseEnter>(this);
    onMouseLeave = MkMethod0<NewTabBtn, &NewTabBtn::OnMouseLeave>(this);
    SetTooltip(StrL("New tab"));
}

void NewTabBtn::OnClick(VirtMouseEvent* ev) {
    if (tabsCtrl && tabsCtrl->onNewTab.IsValid()) {
        tabsCtrl->onNewTab.Call();
    }
    if (ev) {
        ev->didHandle = true;
    }
}

void NewTabBtn::OnMouseEnter() {
    isHovered = true;
    Invalidate();
}

void NewTabBtn::OnMouseLeave() {
    isHovered = false;
    Invalidate();
}

void NewTabBtn::Paint(VirtPaintCtx& ctx) {
    Gfx* gfx = ctx.gfx;
    Rect r = ctx.bounds;
    bool isRtl = IsTabsRtl(GetHwnd());
    bool isLight = IsLightColor(tabsCtrl->GetColor(kColTabBg));

    // separator between the last tab and "+", hidden next to a selected / hovered tab
    int sepDx = DpiScale(2);
    int lastIdx = tabsCtrl->TabCount() - 1;
    TabCtrl* last = tabsCtrl->TabCtrlAt(lastIdx);
    if (last && !last->IsSelected() && !last->IsUnderMouse()) {
        int sepDy = DpiScale(18);
        int sepY = r.y + ((r.dy - sepDy) / 2) + tabsCtrl->ContentDy();
        int sepX = isRtl ? (r.Right() - sepDx) : r.x;
        Color sepCol = isLight ? MkRgb(0xA6, 0xAC, 0xB5) : MkRgb(0x4E, 0x52, 0x58);
        gfx->FillRect({sepX, sepY, sepDx, sepDy}, sepCol);
    }

    int circleSz = DpiScale(ChromeStyle::feedbackSize);
    int cx = isRtl ? (r.x + (r.dx - sepDx) / 2) : (r.x + sepDx + (r.dx - sepDx) / 2);
    int cy = r.y + (r.dy / 2) + tabsCtrl->ContentDy();
    if (isHovered) {
        Color hoverBg = ChromeStyle::Overlay(ChromeStyle::Bar(isLight), ChromeStyle::Text(isLight), 0x1A);
        gfx->FillEllipse({cx - (circleSz / 2), cy - (circleSz / 2), circleSz, circleSz}, hoverBg);
    }

    // slightly bigger "+" glyph (~13 DIP, ~1.4 DIP stroke)
    float arm = (float)DpiScale(13) / 2.0f;
    float thick = (float)DpiScale(14) / 10.0f;
    float fx = (float)cx;
    float fy = (float)cy;
    Color col = ChromeStyle::Text(isLight);
    gfx->DrawLineAA({(int)(fx - arm), cy}, {(int)(fx + arm), cy}, col, thick);
    gfx->DrawLineAA({cx, (int)(fy - arm)}, {cx, (int)(fy + arm)}, col, thick);
}

void TabCtrl::OnMouseDown(VirtMouseEvent* ev) {
    tabsCtrl->OnTabMouseDown(this, *ev);
    ev->didHandle = true;
}

void TabCtrl::OnMouseUp(VirtMouseEvent* ev) {
    // the drag / migration handling needs capture and screen coordinates, so it
    // stays in the host WndProc
    ev->didHandle = true;
}

// VirtRoot::UpdateTooltip shows this. A second TTF_SUBCLASS tooltip on the
// tab HWND used to appear as well, so the tip showed twice.
void TabCtrl::OnGetTooltip(VirtTooltipEvent* ev) {
    if (!tabsCtrl || !tabsCtrl->withToolTips || !ti) {
        return;
    }
    ev->tip = str::DupTemp(ti->tooltip);
}

void TabCtrl::OnCloseClick(VirtMouseEvent*) {
    tabsCtrl->CloseTab(Idx());
}

//--- TabsCtrl host window

static LRESULT CALLBACK TabsCtrlWindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    TabsCtrl* tabs = (TabsCtrl*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        CREATESTRUCT* cs = (CREATESTRUCT*)lparam;
        tabs = (TabsCtrl*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)tabs);
        tabs->hwnd = hwnd;
    }
    if (tabs && tabs->hwnd == hwnd) {
        return tabs->WndProc(hwnd, msg, wparam, lparam);
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static void RegisterTabsCtrlClass() {
    static ATOM atom = 0;
    if (atom) {
        return;
    }
    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(wcex);
    wcex.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wcex.lpfnWndProc = TabsCtrlWindowProc;
    wcex.hInstance = GetInstance();
    wcex.hCursor = GetCachedCursor(IDC_ARROW);
    wcex.lpszClassName = kTabsCtrlClassName.s;
    atom = RegisterClassExW(&wcex);
    ReportIf(!atom);
}

//--- TabsCtrl

TabsCtrl::TabsCtrl() {
    kind = kindTabs;
    colorDefaults = gColsTab;
    nColors = kColTabCount;
}

TabsCtrl::~TabsCtrl() {
    Destroy();
    DeleteVecMembers(tabs);
    // TabCtrl children are owned via VirtCtrl::children
}

void TabsCtrl::Destroy() {
    CancelTabDrag();
    if (hwnd) {
        KillTimer(hwnd, kTabAnimationTimer);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        HwndDestroyWindowSafe(&hwnd);
    }
    if (vroot) {
        // tops do not own us; clear root pointer before deleting
        VecReset(vroot->tops);
        delete vroot;
        vroot = nullptr;
    }
    SetRoot(nullptr);
}

void TabsCtrl::ScheduleRepaint() {
    if (hwnd) {
        HwndScheduleRepaint(hwnd);
    }
}

bool TabsCtrl::IsValidIdx(int idx) {
    return idx >= 0 && idx < TabCount();
}

int TabsCtrl::TabCount() {
    return len(tabs);
}

TabCtrl* TabsCtrl::TabCtrlAt(int idx) {
    if (!IsValidIdx(idx)) {
        return nullptr;
    }
    return tabCtrls[idx];
}

PlatformFont* TabsCtrl::GetFont() const {
    constexpr int kTabTextSizeDip = 13;
    return GetUserGuiFont(StrL("Microsoft YaHei"), DpiScaleByDpi(DpiGetForHwnd(hwnd), kTabTextSizeDip));
}

#if IS_DEBUG
void TabsCtrl::AppendTestBounds(str::Builder& out) {
    Rect client = HwndClientRect(hwnd);
    out.Append(fmt("tabs=%d active=%d bar=%d,%d,%d,%d newButton=%d frozen=%d\n", TabCount(), GetSelected(), client.x,
                   client.y, client.dx, client.dy, NewTabBtnDx(), tabWidthFrozen ? 1 : 0));
    out.Append(fmt("drag=%d index=%d slot=%d x=%d grab=%d,%d capture=%d\n", draggingTab ? 1 : 0, dragTabIdx, dragSlot,
                   dragX, grabLocation.x, grabLocation.y, GetCapture() == hwnd ? 1 : 0));
    for (int i = 0; i < len(tabCtrls); i++) {
        Rect tab = tabCtrls[i]->BoundsInWindow();
        Rect close = tabCtrls[i]->closeBtn->BoundsInWindow();
        TabVisualGeometry geometry = tabCtrls[i]->VisualGeometry(tab);
        Rect icon = geometry.icon;
        out.Append(fmt("tab=%d rect=%d,%d,%d,%d close=%d,%d,%d,%d icon=%d,%d,%d,%d closeVisible=%d compact=%d\n", i,
                       tab.x, tab.y, tab.dx, tab.dy, close.x, close.y, close.dx, close.dy, icon.x, icon.y, icon.dx,
                       icon.dy, tabCtrls[i]->CloseVisible() ? 1 : 0, icon.dx == 0 ? 1 : 0));
    }
}
#endif

void TabsCtrl::SetFont(PlatformFont* fontIn) {
    font = fontIn;
    if (hwnd) {
        HwndSetFont(hwnd, fontIn ? fontIn->GetHFont() : nullptr);
    }
    ScheduleRepaint();
}

void TabsCtrl::SetIsVisible(bool show) {
    VirtCtrl::SetIsVisible(show);
    if (!hwnd) {
        return;
    }
    HwndSetWindowStyle(hwnd, WS_VISIBLE, show);
}

bool TabsCtrl::IsVisible() const {
    return VirtCtrl::IsVisible();
}

// the tab wnds are rebuilt whenever the tab list changes: there are few of them
// and it keeps the tree and the list impossible to get out of step
void TabsCtrl::RebuildTabCtrls() {
    // The tab data may already have changed; do not lay out the old controls.
    draggingTab = false;
    CancelTabDrag();
    incomingSlot = -1;
    animateTabs = false;
    if (hwnd) {
        KillTimer(hwnd, kTabAnimationTimer);
    }
    RemoveAllChildren(true);
    VecReset(tabCtrls);
    newTabBtn = nullptr;
    int n = TabCount();
    for (int i = 0; i < n; i++) {
        auto* w = new TabCtrl();
        w->tabsCtrl = this;
        w->ti = tabs[i];
        VecAppend(tabCtrls, w);
        AddChild(w);
    }
    if (onNewTab.IsValid()) {
        newTabBtn = new NewTabBtn();
        newTabBtn->tabsCtrl = this;
        AddChild(newTabBtn);
    }
}

int TabsCtrl::ContentDy() const {
    return inTitleBar ? contentDy : 0;
}

// width reserved after the last tab for the separator + "+"
int TabsCtrl::NewTabBtnDx() {
    return newTabBtn ? DpiScaleByDpi(DpiGetForHwnd(hwnd), 40) : 0;
}

int TabsCtrl::TabWidthForCount(int width, int count) {
    int foot = DpiScaleByDpi(DpiGetForHwnd(hwnd), kTabFootDip);
    int available = width - foot - std::max(foot, NewTabBtnDx());
    int maxWidth = std::max(1, available / std::max(1, count));
    int preferred = tabWidthFrozen && frozenTabDx > 0 ? frozenTabDx : tabDefaultDx;
    return std::min(preferred, maxWidth);
}

int TabsCtrl::TabStartX(int width, int slotsWidth) {
    int foot = DpiScaleByDpi(DpiGetForHwnd(hwnd), kTabFootDip);
    // The add button's slot already leaves room for the arc on its side.
    return IsTabsRtl(hwnd) ? std::max(std::max(foot, NewTabBtnDx()), width - foot - slotsWidth) : foot;
}

void TabsCtrl::ShowIncomingSlot(int slot) {
    if (incomingSlot == slot) {
        return;
    }
    incomingSlot = slot;
    animateTabs = true;
    LayoutTabs();
    ScheduleRepaint();
}

// Calculates the size of a tab and lays the children out.
void TabsCtrl::LayoutTabs() {
    if (!hwnd || !vroot) {
        return;
    }
    Rect rect = HwndClientRect(hwnd);
    int dy = rect.dy;
    int nTabs = TabCount();
    if (nTabs == 0) {
        // Do not ScheduleRepaint here: an empty bar with a forced repaint can
        // re-enter layout/paint forever if something keeps calling LayoutTabs
        // (issue #5861). The parent hides the control when there are no tabs.
        return;
    }
    int slots = nTabs - (draggingOutside ? 1 : 0) + (incomingSlot >= 0 ? 1 : 0);
    int dx = TabWidthForCount(rect.dx, slots);
    tabSize = {dx, dy};
    if (IsRunningOnWine()) {
        logf("TabsCtrl::LayoutTabs: hwnd=%p client=(%d,%d) tabSize=(%d,%d) nTabs=%d\n", hwnd, rect.dx, rect.dy,
             tabSize.dx, tabSize.dy, nTabs);
    }

    for (int i = 0; i < nTabs; i++) {
        tabCtrls[i]->idealSize = tabSize;
    }

    // pack tabs left-to-right (LTR) or right-aligned with reversed order (RTL)
    bool isRtl = IsTabsRtl(hwnd);
    int btnDx = NewTabBtnDx();
    int x = TabStartX(rect.dx, slots * tabSize.dx);
    if (isRtl && newTabBtn) {
        newTabBtn->SetBounds({rect.x + x - btnDx, rect.y, btnDx, tabSize.dy});
    }
    vroot->SetBounds(rect);
    VirtCtrl::SetBounds(rect);

    for (int i = 0; i < nTabs; i++) {
        int idx = isRtl ? (nTabs - 1 - i) : i;
        TabCtrl* t = tabCtrls[idx];
        if (draggingOutside && idx == dragTabIdx) {
            continue;
        }
        if (incomingSlot >= 0 && i == (isRtl ? nTabs - incomingSlot : incomingSlot)) {
            x += tabSize.dx;
        }
        Rect r = {x, 0, tabSize.dx, tabSize.dy};
        if (draggingTab && !draggingOutside && dragTabIdx >= 0) {
            int slot = idx;
            if (idx == dragTabIdx) {
                r.x = dragX;
            } else {
                if (dragTabIdx < dragSlot && idx > dragTabIdx && idx <= dragSlot) {
                    slot--;
                } else if (dragTabIdx > dragSlot && idx >= dragSlot && idx < dragTabIdx) {
                    slot++;
                }
                r.x += (isRtl ? -1 : 1) * (slot - idx) * tabSize.dx;
            }
        }
        // absolute client coords; TabCtrl::SetBounds rebases via parent origin
        t->MoveTo({rect.x + r.x, rect.y + r.y, r.dx, r.dy}, animateTabs && idx != dragTabIdx);
        x += tabSize.dx;
    }
    if (incomingSlot == nTabs && !isRtl) {
        x += tabSize.dx;
    }
    if (!isRtl && newTabBtn) {
        newTabBtn->SetBounds({rect.x + x, rect.y, btnDx, tabSize.dy});
    }
}

// Finds the index of the tab which contains the given point.
TabsCtrl::MouseState TabsCtrl::TabStateFromMousePosition(const Point& p) {
    TabsCtrl::MouseState res;
    if (p.x < 0 || p.y < 0 || !vroot) {
        return res;
    }
    Point ptLocal{0, 0};
    ILayout* el = ElementFromPoint(vroot, p, &ptLocal);
    VirtCtrl* hit = el ? el->AsVirtCtrl() : nullptr;
    // the only child of a tab is its ✕, so anything below a tab is the ✕
    bool overClose = hit && hit->parent && IsVirtCtrlOfKind(hit->parent, kindTabCtrl);
    TabCtrl* tab = nullptr;
    for (VirtCtrl* w = hit; w; w = w->parent) {
        if (IsVirtCtrlOfKind(w, kindTabCtrl)) {
            tab = (TabCtrl*)w;
            break;
        }
    }
    if (!tab) {
        return res;
    }
    res.tabIdx = tab->Idx();
    res.tabInfo = tab->ti;
    res.overClose = overClose && tab->CloseVisible();
    Rect r = tab->BoundsInWindow();
    Rect rightHalf = r;
    int halfDx = r.dx / 2;
    rightHalf.x = r.x + halfDx;
    rightHalf.dx = halfDx;
    res.inRightHalf = rightHalf.Contains(p);
    return res;
}

// which tab the mouse is on decides the highlight and which ✕ is shown
void TabsCtrl::UpdateHover(int tabUnderMouse) {
    bool changed = (tabHighlighted != tabUnderMouse);
    tabHighlighted = tabUnderMouse;
    int n = TabCount();
    for (int i = 0; i < n; i++) {
        TabCtrl* w = tabCtrls[i];
        auto vis = w->CloseVisible() ? Visibility::Visible : Visibility::Collapse;
        if (w->closeBtn->visibility != vis) {
            w->closeBtn->visibility = vis;
            changed = true;
        }
    }
    if (changed) {
        ScheduleRepaint();
    }
}

HBITMAP TabsCtrl::RenderForDragging(int idx) {
    TabInfo* ti = GetTab(idx);
    TabCtrl* tw = TabCtrlAt(idx);
    if (!ti || !tw) {
        return nullptr;
    }
    Rect r = tw->BoundsInWindow();
    Bitmap bitmap(r.dx, r.dy);
    Graphics* gfx = Graphics::FromImage(&bitmap);
    // DrawString() on a bitmap does not work with CompositingModeSourceCopy - obscure bug.
    gfx->SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    gfx->SetCompositingQuality(CompositingQualityHighQuality);
    gfx->SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    gfx->SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    gfx->SetPageUnit(UnitPixel);

    StringFormat sfFile(StringFormat::GenericDefault());
    sfFile.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sfFile.SetLineAlignment(StringAlignmentCenter);
    sfFile.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    StringFormat sfPage(StringFormat::GenericDefault());
    sfPage.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    sfPage.SetLineAlignment(StringAlignmentCenter);
    sfPage.SetTrimming(Gdiplus::StringTrimmingNone);

    // the drag image is the tab as it looks while selected
    Color bgCol = GetColor(kColTabBg);
    Color textCol = TabTextColorForBackground(GetColor(kColTabText), bgCol);

    SolidBrush br(GdipCol(bgCol));
    Gdiplus::Rect gr(0, 0, r.dx, r.dy);
    gfx->FillRectangle(&br, gr);

    Gdiplus::Font* f = GetFont() ? GetFont()->GetGdiplusFont() : nullptr;
    bool ownedFont = false;
    if (!f && GetFont()) {
        HDC hdc = GetDC(hwnd);
        f = new Font(hdc, GetFont()->GetHFont());
        ReleaseDC(hwnd, hdc);
        ownedFont = true;
    }

    Gdiplus::RectF rTxt(0, 0, (float)r.dx, (float)r.dy);
    rTxt.X += 8;
    rTxt.Width -= (8 + 8);

    int pageDx = 0;
    if (len(ti->pageText) > 0 && GetFont()) {
        pageDx = PlatformFontMeasureText(GetFont(), ti->pageText).dx;
        if (pageDx + 12 >= (int)rTxt.Width) {
            pageDx = 0;
        }
    }
    Gdiplus::RectF rFile = rTxt;
    Gdiplus::RectF rPage = rTxt;
    if (pageDx > 0) {
        rFile.Width = rTxt.Width - (float)pageDx;
        rPage.X = rFile.X + rFile.Width;
        rPage.Width = (float)pageDx;
    }

    br.SetColor(GdipCol(textCol));
    WCHAR* ws = CWStrTemp(ti->text);
    gfx->DrawString(ws, -1, f, rFile, &sfFile, &br);
    if (pageDx > 0) {
        br.SetColor(GdipCol(AccentColor(textCol, 40)));
        WCHAR* wsPage = CWStrTemp(ti->pageText);
        gfx->DrawString(wsPage, -1, f, rPage, &sfPage, &br);
    }
    if (ownedFont) {
        delete f;
    }

    HBITMAP ret;
    bitmap.GetHBITMAP(Gdiplus::Color(255, 255, 255), &ret);
    delete gfx;
    return ret;
}

// must be called after LayoutTabs()
static void TabsCtrlUpdateAfterChangingTabsCount(TabsCtrl* tabs) {
    tabs->CancelTabDrag();
    HWND hwnd = tabs->hwnd;
    if (hwnd && GetCapture() == hwnd) {
        ReleaseCapture();
    }
    tabs->tabBeingClosed = -1;
    Point mousePos = HwndGetCursorPos(hwnd);
    auto tabState = tabs->TabStateFromMousePosition(mousePos);
    bool canClose = tabState.tabInfo && tabState.tabInfo->canClose;
    bool overClose = tabState.overClose && canClose;
    int tabUnderMouse = tabState.tabIdx;
    tabs->UpdateHover(tabUnderMouse);
    tabs->tabHighlightedClose = overClose ? tabUnderMouse : -1;
}

static void TriggerSelectionChanged(TabsCtrl* tabs) {
    if (!tabs->onSelectionChanged.IsValid()) {
        return;
    }
    TabsCtrl::SelectionChangedEvent ev;
    ev.tabs = tabs;
    ev.tabIdx = tabs->selectedIdx;
    tabs->onSelectionChanged.Call(&ev);
}

static bool TriggerSelectionChanging(TabsCtrl* tabs) {
    if (!tabs->onSelectionChanging.IsValid()) {
        // allow changing
        return false;
    }

    TabsCtrl::SelectionChangingEvent ev;
    tabs->onSelectionChanging.Call(&ev);
    return ev.preventChanging;
}

static void TriggerTabClosed(TabsCtrl* tabs, int tabIdx) {
    if ((tabIdx < 0) || !tabs->onTabClosed.IsValid()) {
        return;
    }
    TabsCtrl::ClosedEvent ev;
    ev.tabs = tabs;
    ev.tabIdx = tabIdx;
    tabs->onTabClosed.Call(&ev);
}

static void TriggerTabDragged(TabsCtrl* tabs, int tab1, int tab2) {
    if (!tabs->onTabDragged.IsValid()) {
        return;
    }
    TabsCtrl::DraggedEvent ev;
    ev.tabs = tabs;
    ev.tab1 = tab1;
    ev.tab2 = tab2;
    tabs->onTabDragged.Call(&ev);
}

static void UpdateAfterDrag(TabsCtrl* tabsCtrl, int tabIdxFrom, int tabIdxTo) {
    int nTabs = tabsCtrl->TabCount();
    bool badState =
        (tabIdxFrom == tabIdxTo) || (tabIdxFrom < 0) || (tabIdxTo < 0) || (tabIdxFrom >= nTabs) || (tabIdxTo > nTabs);
    if (badState) {
        logf("tabIdxFrom: %d, tabIdxTo: %d, nTabs: %d\n", tabIdxFrom, tabIdxTo, nTabs);
        ReportDebugIf(true);
        return;
    }

    auto&& tabs = tabsCtrl->tabs;
    TabInfo* moved = tabs[tabIdxFrom];
    VecRemoveAt(tabs, tabIdxFrom);
    if (tabIdxFrom < tabIdxTo) {
        // we moved from left to right e.g. from 1 to 3
        // after removing 1 we insert not at 3 but 2
        tabIdxTo -= 1;
    }
    VecInsertAt(tabs, tabIdxTo, moved);
    TabCtrl* movedCtrl = tabsCtrl->tabCtrls[tabIdxFrom];
    VecRemoveAt(tabsCtrl->tabCtrls, tabIdxFrom);
    VecInsertAt(tabsCtrl->tabCtrls, tabIdxTo, movedCtrl);
    tabsCtrl->SetSelected(tabIdxTo);
    tabsCtrl->LayoutTabs();
    tabsCtrl->UpdateHover(tabIdxTo);
}

// clicking a tab selects it (and arms a possible drag)
void TabsCtrl::OnTabMouseDown(TabCtrl* tab, VirtMouseEvent& ev) {
    int idx = tab->Idx();
    UpdateHover(idx);
    if (idx != selectedIdx) {
        if (TriggerSelectionChanging(this)) {
            return;
        }
        SetSelected(idx);
        TriggerSelectionChanged(this);
        // LoadModelIntoTab() can pump messages; ensure tabs are fully painted.
        HwndRepaintNow(hwnd);
    }
    // SetSelected/TriggerSelectionChanged above can pump messages
    // (LoadModelIntoTab), which may remove tabs and leave idx stale
    TabInfo* ti = GetTab(idx);
    if (!ti || ti->isPinned) {
        return;
    }
    Rect r = tab->BoundsInWindow();
    grabLocation.x = ev.ptWindow.x - r.x;
    grabLocation.y = ev.ptWindow.y - r.y;
    dragStart = ev.ptWindow;
    dragTabIdx = idx;
    dragSlot = idx;
    DragOptionsEvent options{idx};
    if (onTabDragOptions.IsValid()) {
        onTabDragOptions.Call(&options);
    }
    dragCanMigrate = options.canMigrate;
    collapseSourceOnDrag = options.collapseSource;
    SetCapture(hwnd);
}

void TabsCtrl::CloseTab(int idx) {
    if (!IsValidIdx(idx)) {
        return;
    }
    // freeze tab widths so next close button stays under cursor;
    // unfreezes when mouse leaves the tab control
    frozenTabDx = tabSize.dx;
    tabWidthFrozen = true;
    TriggerTabClosed(this, idx);
    // TriggerTabClosed() might have destroyed the window and this TabsCtrl
    if (!FindMainWindowByHwnd(hwnd)) {
        return;
    }
    ScheduleRepaint();
    tabBeingClosed = -1;
}

void TabCtrl::MoveTo(Rect r, bool animate) {
    if (!positioned || !animate || bounds.dy != r.dy) {
        positioned = true;
        animationStart = 0;
        targetX = r.x;
        SetBounds(r);
        return;
    }
    if (targetX != r.x) {
        animationFromX = bounds.x;
        targetX = r.x;
        animationStart = GetTickCount64();
        SetTimer(tabsCtrl->hwnd, kTabAnimationTimer, 15, nullptr);
    }
    if (bounds.dx != r.dx) {
        r.x = bounds.x;
        SetBounds(r);
    }
}

bool TabCtrl::Animate(ULONGLONG now) {
    if (!animationStart) {
        return false;
    }
    double progress = std::min(1.0, double(now - animationStart) / kTabAnimationMs);
    double remaining = 1.0 - progress;
    Rect r = bounds;
    r.x = targetX + (int)std::lround((animationFromX - targetX) * remaining * remaining * remaining);
    SetBounds(r);
    if (progress >= 1.0) {
        animationStart = 0;
    }
    return animationStart != 0;
}

static LRESULT CALLBACK DragPreviewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    if (msg == WM_NCCREATE) {
        auto* create = (CREATESTRUCTW*)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(hwnd, &paint);
        auto bitmap = (HBITMAP)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        BITMAP size{};
        if (GetObjectW(bitmap, sizeof(size), &size)) {
            HDC buffer = CreateCompatibleDC(dc);
            auto previous = SelectObject(buffer, bitmap);
            Rect r = HwndClientRect(hwnd);
            SetStretchBltMode(dc, HALFTONE);
            StretchBlt(dc, 0, 0, r.dx, r.dy, buffer, 0, 0, size.bmWidth, size.bmHeight, SRCCOPY);
            SelectObject(buffer, previous);
            DeleteDC(buffer);
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static HWND CreateDragPreview(HBITMAP bitmap) {
    const WCHAR* name = L"SumatraTabDragPreview";
    static ATOM atom = 0;
    if (!atom) {
        WNDCLASSW wc{};
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = DragPreviewProc;
        wc.hInstance = GetInstance();
        wc.lpszClassName = name;
        atom = RegisterClassW(&wc);
    }
    if (!atom) {
        return nullptr;
    }
    DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    HWND preview = CreateWindowExW(exStyle, name, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetInstance(), bitmap);
    if (preview) {
        SetLayeredWindowAttributes(preview, 0, 245, LWA_ALPHA);
    }
    return preview;
}

static TabsCtrl* DragStrip(HWND strip) {
    if (!strip || GetWindowThreadProcessId(strip, nullptr) != GetCurrentThreadId()) {
        return nullptr;
    }
    WCHAR name[64];
    if (!GetClassNameW(strip, name, dimof(name)) || wcscmp(name, kTabsCtrlClassName.s) != 0) {
        return nullptr;
    }
    return (TabsCtrl*)GetWindowLongPtrW(strip, GWLP_USERDATA);
}

static TabsCtrl* DragStripAt(Point screen, HWND source) {
    POINT p{screen.x, screen.y};
    HWND frame = GetAncestor(WindowFromPoint(p), GA_ROOT);
    if (!frame || GetWindowThreadProcessId(frame, nullptr) != GetCurrentThreadId()) {
        return nullptr;
    }
    HWND strip = FindWindowExW(frame, nullptr, kTabsCtrlClassName.s, nullptr);
    if (!strip || strip == source || !IsWindowVisible(strip)) {
        return nullptr;
    }
    TabsCtrl* tabs = DragStrip(strip);
    if (!tabs || !tabs->onTabMigration.IsValid() ||
        !HwndClientRect(strip).Contains(HwndScreenToClient(strip, screen))) {
        return nullptr;
    }
    return tabs;
}

static void CollapseDragFrame(TabsCtrl* tabs) {
    HWND frame = GetAncestor(tabs->hwnd, GA_ROOT);
    HRGN original = CreateRectRgn(0, 0, 0, 0);
    if (original && GetWindowRgn(frame, original) == ERROR) {
        DeleteObject(original);
        original = nullptr;
    }
    HRGN empty = CreateRectRgn(0, 0, 0, 0);
    // An empty region removes the frame from hit testing while the tab HWND keeps capture.
    if (!empty || !SetWindowRgn(frame, empty, TRUE)) {
        DeleteObject(empty);
        DeleteObject(original);
        return;
    }
    tabs->collapsedFrame = frame;
    tabs->savedFrameRegion = original;
}

static void RestoreDragFrame(HWND frame, HRGN region) {
    if (frame && IsWindow(frame) && SetWindowRgn(frame, region, TRUE)) {
        return;
    }
    if (region) {
        DeleteObject(region);
    }
}

static void ClearDragPreview(TabsCtrl* tabs) {
    if (tabs->dragPreview) {
        HwndDestroyWindowSafe(&tabs->dragPreview);
    }
    if (tabs->dragBitmap) {
        DeleteObject(tabs->dragBitmap);
        tabs->dragBitmap = nullptr;
    }
}

static int FirstUnpinnedTab(TabsCtrl* tabs) {
    int first = 0;
    while (first < tabs->TabCount() && tabs->GetTab(first)->isPinned) {
        first++;
    }
    return first;
}

static Rect PreviewSlot(TabsCtrl* tabs, Point screen, Size tab, Point grab) {
    Rect bounds = HwndClientRect(tabs->hwnd);
    int count = tabs->TabCount();
    int width = tabs->TabWidthForCount(bounds.dx, count + 1);
    int anchor = MulDiv(grab.x, width, std::max(1, tab.dx));
    bool rtl = IsTabsRtl(tabs->hwnd);
    int origin = tabs->TabStartX(bounds.dx, width * (count + 1));
    Point local = HwndScreenToClient(tabs->hwnd, screen);
    int left = std::clamp(local.x - anchor, origin, origin + count * width);
    int slot = (left - origin + width / 2) / width;
    int first = FirstUnpinnedTab(tabs);
    slot = std::clamp(rtl ? count - slot : slot, first, count);
    int limit = origin + (rtl ? count - first : count) * width;
    int start = origin + (rtl ? 0 : first * width);
    tabs->incomingPreviewX = std::clamp(left, start, limit);
    tabs->ShowIncomingSlot(slot);
    Point preview = HwndClientToScreen(tabs->hwnd, {tabs->incomingPreviewX, 0});
    return {preview.x, preview.y, width, bounds.dy};
}

void TabsCtrl::CancelTabDrag() {
    bool wasDragging = draggingTab;
    HWND destination = dragDestination;
    dragDestination = nullptr;
    if (TabsCtrl* target = DragStrip(destination)) {
        target->ShowIncomingSlot(-1);
    }
    ClearDragPreview(this);
    draggingOutside = false;
    draggingTab = false;
    dragTabIdx = -1;
    dragSlot = -1;
    HWND frame = std::exchange(collapsedFrame, nullptr);
    HRGN region = std::exchange(savedFrameRegion, nullptr);
    RestoreDragFrame(frame, region);
    for (auto* t : tabCtrls) {
        t->SetIsVisible(true);
    }
    if (hwnd && GetCapture() == hwnd) {
        ReleaseCapture();
    }
    if (wasDragging && hwnd && vroot) {
        LayoutTabs();
        ScheduleRepaint();
    }
}

void TabsCtrl::UpdateTabDrag(Point p) {
    if (!IsValidIdx(dragTabIdx)) {
        CancelTabDrag();
        return;
    }
    Rect strip = HwndClientRect(hwnd);
    int detachMargin = DpiScale(15);
    bool outside = dragCanMigrate && (collapseSourceOnDrag || p.y < -detachMargin || p.y > strip.dy + detachMargin ||
                                      p.x < 0 || p.x >= strip.dx);
    bool changed = outside != draggingOutside;
    draggingOutside = outside;
    TabCtrl* dragged = TabCtrlAt(dragTabIdx);
    Point screen = HwndClientToScreen(hwnd, p);
    TabsCtrl* target = nullptr;
    if (outside) {
        if (changed) {
            dragBitmap = RenderForDragging(dragTabIdx);
            if (dragBitmap) {
                dragPreview = CreateDragPreview(dragBitmap);
            }
            if (collapseSourceOnDrag && dragPreview) {
                CollapseDragFrame(this);
            }
        }
        target = DragStripAt(screen, hwnd);
    } else if (changed) {
        ClearDragPreview(this);
    }
    HWND destination = target ? target->hwnd : nullptr;
    if (destination != dragDestination) {
        if (TabsCtrl* previous = DragStrip(dragDestination)) {
            previous->ShowIncomingSlot(-1);
        }
        dragDestination = destination;
    }
    dragged->SetIsVisible(!outside);
    if (outside) {
        Rect original = dragged->BoundsInWindow();
        Rect preview{screen.x - grabLocation.x, screen.y - grabLocation.y, original.dx, original.dy};
        if (target) {
            preview = PreviewSlot(target, screen, {original.dx, original.dy}, grabLocation);
        }
        if (dragPreview) {
            SetWindowPos(dragPreview, HWND_TOPMOST, preview.x, preview.y, preview.dx, preview.dy,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
        if (changed) {
            LayoutTabs();
            ScheduleRepaint();
        }
        return;
    }
    bool rtl = IsTabsRtl(hwnd);
    int first = FirstUnpinnedTab(this);
    int origin = TabStartX(strip.dx, TabCount() * tabSize.dx);
    int minX = origin + (rtl ? 0 : first * tabSize.dx);
    int maxX = origin + (TabCount() - 1 - (rtl ? first : 0)) * tabSize.dx;
    dragX = std::clamp(p.x - grabLocation.x, minX, maxX);
    int slot = (dragX - origin + tabSize.dx / 2) / std::max(1, tabSize.dx);
    dragSlot = std::clamp(rtl ? TabCount() - 1 - slot : slot, first, TabCount() - 1);
    LayoutTabs();
    ScheduleRepaint();
}

void TabsCtrl::FinishExternalDrag(Point screen) {
    MigrationEvent ev{};
    ev.tabs = this;
    ev.tabIdx = dragTabIdx;
    ev.moveSource = collapseSourceOnDrag;
    Rect frameRect = HwndWindowRect(GetAncestor(hwnd, GA_ROOT));
    Point tabOrigin = HwndClientToScreen(hwnd, {});
    Rect tabRect = TabCtrlAt(dragTabIdx)->BoundsInWindow();
    ev.windowOrigin = {screen.x - grabLocation.x - (tabOrigin.x + tabRect.x - frameRect.x),
                       screen.y - grabLocation.y - (tabOrigin.y + tabRect.y - frameRect.y)};
    if (TabsCtrl* target = DragStrip(dragDestination)) {
        ev.destination = GetAncestor(target->hwnd, GA_ROOT);
        ev.insertionSlot = target->incomingSlot;
    }
    HWND destination = std::exchange(dragDestination, nullptr);
    HWND frame = std::exchange(collapsedFrame, nullptr);
    HRGN region = std::exchange(savedFrameRegion, nullptr);
    auto notify = onTabMigration;
    CancelTabDrag();
    if (notify.IsValid()) {
        notify.Call(&ev);
    }
    RestoreDragFrame(frame, region);
    if (TabsCtrl* target = DragStrip(destination)) {
        target->ShowIncomingSlot(-1);
    }
}

void TabsCtrl::Paint(VirtPaintCtx&) {
    // children paint themselves; host WM_PAINT fills the background
}

void TabsCtrl::PaintChildren(VirtPaintCtx& ctx) {
    Point origin{ctx.content.x, ctx.content.y};
    TabCtrl* top = TabCtrlAt(draggingTab ? dragTabIdx : selectedIdx);
    for (auto* t : tabCtrls) {
        if (t != top) {
            t->PaintTree(ctx.gfx, origin, ctx.clip);
        }
    }
    if (newTabBtn) {
        newTabBtn->PaintTree(ctx.gfx, origin, ctx.clip);
    }
    if (top) {
        top->PaintTree(ctx.gfx, origin, ctx.clip);
    }
}

LRESULT TabsCtrl::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DpiSetFromHwnd(hwnd);
    if (msg == WM_MOUSEACTIVATE) {
        HWND frame = GetAncestor(hwnd, GA_ROOT);
        if (frame && GetForegroundWindow() == frame) {
            return MA_NOACTIVATE;
        }
    }
    Point mousePos = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    if (WM_MOUSELEAVE == msg) {
        mousePos = HwndGetCursorPos(hwnd);
    }

    TabsCtrl::MouseState tabState;

    bool overClose = false;
    bool canClose = true;
    int tabUnderMouse = -1;

    if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || (msg == WM_MOUSELEAVE)) {
        tabState = TabStateFromMousePosition(mousePos);
        tabUnderMouse = tabState.tabIdx;
        canClose = tabState.tabInfo && tabState.tabInfo->canClose;
        overClose = tabState.overClose && canClose;
        lastMousePos = mousePos;
    }

    if (draggingTab && msg == WM_MOUSEMOVE) {
        UpdateTabDrag(mousePos);
        return 0;
    }

    // Check if mouse has moved beyond system drag threshold
    bool beyondDragThreshold = false;
    if (msg == WM_MOUSEMOVE && GetCapture() == hwnd && !draggingTab) {
        TabCtrl* hlCtrl = TabCtrlAt(dragTabIdx);
        if (hlCtrl) {
            int cxDrag = GetSystemMetrics(SM_CXDRAG);
            int cyDrag = GetSystemMetrics(SM_CYDRAG);
            beyondDragThreshold = (abs(mousePos.x - dragStart.x) > cxDrag) || (abs(mousePos.y - dragStart.y) > cyDrag);
        }
    }

    switch (msg) {
        case WM_TIMER: {
            if (wp != kTabAnimationTimer) {
                break;
            }
            if (draggingTab && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
                CancelTabDrag();
            }
            bool pending = false;
            ULONGLONG now = GetTickCount64();
            for (auto* t : tabCtrls) {
                pending = t->Animate(now) || pending;
            }
            if (!pending && !draggingTab) {
                KillTimer(hwnd, kTabAnimationTimer);
                animateTabs = false;
            }
            ScheduleRepaint();
            return 0;
        }
        case WM_CANCELMODE:
        case WM_CAPTURECHANGED:
            CancelTabDrag();
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) {
                CancelTabDrag();
                return 0;
            }
            break;
        case WM_NCHITTEST: {
            // parts that are HTTRANSPARENT are used to move the window
            if (!inTitleBar || hwnd == GetCapture()) {
                return HTCLIENT;
            }
            mousePos = HwndScreenToClient(hwnd, mousePos);
            tabState = TabStateFromMousePosition(mousePos);
            if (tabState.tabIdx >= 0) {
                return HTCLIENT;
            }
            if (newTabBtn && newTabBtn->BoundsInWindow().Contains(mousePos)) {
                return HTCLIENT;
            }
            return HTTRANSPARENT;
        }

        case WM_SIZE:
            LayoutTabs();
            break;

        case WM_MOUSELEAVE: {
            if (tabWidthFrozen) {
                tabWidthFrozen = false;
                LayoutTabs();
            }
            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }
            tabHighlightedClose = -1;
            UpdateHover(-1);
            break;
        }

        case WM_MOUSEMOVE: {
            TrackMouseLeave(hwnd);
            bool isDragging = (GetCapture() == hwnd);
            if (isDragging && beyondDragThreshold) {
                draggingTab = true;
                animateTabs = true;
                if (vroot) {
                    vroot->HideTooltip();
                }
                SetTimer(hwnd, kTabAnimationTimer, 15, nullptr);
                UpdateTabDrag(mousePos);
                return 0;
            }

            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }

            if (tabHighlighted != tabUnderMouse) {
                UpdateHover(tabUnderMouse);
                return 0;
            }
            int xHl = -1;
            if (overClose && !isDragging) {
                xHl = tabHighlighted;
            }
            if (tabHighlightedClose != xHl) {
                tabHighlightedClose = xHl;
                ScheduleRepaint();
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            if (overClose) {
                tabBeingClosed = tabUnderMouse;
            }
            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (draggingTab) {
                if (dragDestination && !DragStrip(dragDestination)) {
                    CancelTabDrag();
                    return 0;
                }
                UpdateTabDrag(mousePos);
                int from = dragTabIdx;
                int slot = dragSlot;
                bool outside = draggingOutside;
                if (outside) {
                    FinishExternalDrag(HwndClientToScreen(hwnd, mousePos));
                    return 0;
                }
                draggingTab = false;
                dragTabIdx = -1;
                dragSlot = -1;
                // Commit without rebuilding the controls, so their visual positions survive the drop.
                if (slot != from) {
                    int insertion = slot > from ? slot + 1 : slot;
                    TriggerTabDragged(this, from, insertion);
                    UpdateAfterDrag(this, from, insertion);
                } else {
                    LayoutTabs();
                }
                if (GetCapture() == hwnd) {
                    ReleaseCapture();
                }
                ScheduleRepaint();
                return 0;
            }
            bool isDragging = (GetCapture() == hwnd);
            if (isDragging) {
                ReleaseCapture();
            }
            if (tabBeingClosed != -1 && tabUnderMouse == tabBeingClosed && overClose) {
                // the ✕ is a control of its own: it runs CloseTab() from here
                LRESULT res = 0;
                if (vroot) {
                    vroot->OnMessage(msg, wp, lp, res);
                }
                return 0;
            }
            // we don't always get WM_MOUSEMOVE before WM_LBUTTONUP so
            // update the hover state
            UpdateHover(tabUnderMouse);

            LRESULT res = 0;
            if (vroot) {
                vroot->OnMessage(msg, wp, lp, res);
            }
            return 0;
        }

        case WM_MBUTTONDOWN: {
            // middle-clicking unconditionally closes the tab
            tabBeingClosed = tabUnderMouse;
            if (tabBeingClosed < 0 || !canClose) {
                return 0;
            }
            CloseTab(tabBeingClosed);
            return 0;
        }

        case WM_RBUTTONUP:
        case WM_CONTEXTMENU: {
            LRESULT res = 0;
            if (VirtTreeOnMessage(hwnd, vroot, msg, wp, lp, res)) {
                return res;
            }
            break;
        }

        case WM_SETCURSOR: {
            LRESULT res = 0;
            if (VirtTreeOnMessage(hwnd, vroot, msg, wp, lp, res)) {
                return res;
            }
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            // BeginPaint / EndPaint only to consume the update region: ValidateRect
            // doesn't clear it on a hidden control, so WM_PAINT was regenerated
            // forever (fullscreen hides the tab bar), starving the low-priority
            // WM_TIMER that drives smooth wheel scrolling (issue #5865).
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            defer {
                EndPaint(hwnd, &ps);
            };
            if (!IsWindowVisible(hwnd)) {
                return 0;
            }
            Rect clientRc = HwndClientRect(hwnd);
            if (clientRc.IsEmpty()) {
                return 0;
            }
            HDC hdc = GetDC(hwnd);
            Color bgCol = IsLightColor(GetColor(kColTabBg)) ? ChromeStyle::Bar(true) : ChromeStyle::Bar(false);
            if (vroot) {
                PaintVirtTree(vroot, hdc, clientRc, bgCol);
            } else {
                // no tabs: nothing but the background
                HdcFillRect(hdc, clientRc, bgCol);
            }
            ReleaseDC(hwnd, hdc);
            return 0;
        }

        case WM_NCDESTROY:
            // HWND is going away; detach without DestroyWindow
            if (this->hwnd == hwnd) {
                this->hwnd = nullptr;
            }
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND TabsCtrl::Create(TabsCtrl::CreateArgs& args) {
    RegisterTabsCtrlClass();
    withToolTips = args.withToolTips;
    tabDefaultDx = args.tabDefaultDx;
    font = args.font;
    ctrlID = args.ctrlID;

    DWORD style = WS_CHILD | WS_CLIPSIBLINGS | WS_VISIBLE;
    DWORD exStyle = 0;
    if (args.isRtl) {
        exStyle |= WS_EX_LAYOUTRTL | WS_EX_NOINHERITLAYOUT;
    }

    HWND created = CreateWindowExW(exStyle, kTabsCtrlClassName.s, L"", style, 0, 0, 0, 0, args.parent,
                                   (HMENU)(INT_PTR)ctrlID, GetInstance(), this);
    ReportIf(!created || created != hwnd);
    if (!hwnd) {
        return nullptr;
    }
    if (font) {
        HwndSetFont(hwnd, font->GetHFont());
    }

    vroot = new VirtRoot(hwnd);
    // non-owning top: MainWindow owns TabsCtrl, TabsCtrl owns vroot
    Vec<VirtCtrl*> tops;
    VecAppend(tops, this);
    vroot->SetTops(tops);
    return hwnd;
}

Size TabsCtrl::GetIdealSize() {
    Size sz{32, 128};
    return sz;
}

// takes ownership of tab
int TabsCtrl::InsertTab(int idx, TabInfo* tab, bool update, InsertMode mode) {
    ReportIf(idx < 0);
    VecInsertAt(tabs, idx, tab);
    if (mode == InsertMode::Dragged && incomingSlot == idx) {
        incomingSlot = -1;
        auto* ctrl = new TabCtrl();
        ctrl->tabsCtrl = this;
        ctrl->ti = tab;
        VecInsertAt(tabCtrls, idx, ctrl);
        AddChild(ctrl);
        ctrl->MoveTo({incomingPreviewX, 0, tabSize.dx, tabSize.dy}, false);
        animateTabs = true;
    } else {
        RebuildTabCtrls();
    }
    if (update) {
        // LayoutTabs() must be before SetSelected() because SetSelected()
        // triggers sync repaint which paints tab texts in wrong positions
        // because we didn't position them yet in layout.
        LayoutTabs();
        SetSelected(idx);
        TabsCtrlUpdateAfterChangingTabsCount(this);
    }
    return idx;
}

void TabsCtrl::SetPageText(int idx, Str page) {
    TabInfo* tab = GetTab(idx);
    if (!tab) {
        return;
    }
    if (tab->pageText && page && str::Eq(tab->pageText, page)) {
        return;
    }
    str::ReplaceWithCopy(&tab->pageText, page);
    ScheduleRepaint();
}

void TabsCtrl::SetTextAndTooltip(int idx, Str text, Str tooltip2) {
    TabInfo* tab = GetTab(idx);
    if (!tab) {
        return;
    }
    str::ReplaceWithCopy(&tab->text, text);
    str::ReplaceWithCopy(&tab->tooltip, tooltip2);
    LayoutTabs();
    // Immediate paint so F2 rename / path changes show without waiting for
    // hover or the next idle paint (tabs-in-titlebar caption especially).
    HwndRepaintNow(hwnd);
}

void TabsCtrl::SetTabDirty(int idx, bool dirty) {
    TabInfo* tab = GetTab(idx);
    if (tab && tab->isDirty != dirty) {
        tab->isDirty = dirty;
        LayoutTabs();
        // LayoutTabs only schedules a repaint; force it so the dirty (red dot)
        // indicator updates immediately (e.g. right after editing a form field)
        HwndRepaintNow(hwnd);
    }
}

// returns userData because it's not owned by TabsCtrl
UINT_PTR TabsCtrl::RemoveTab(int idx) {
    // GetTabIdx's "not found" is -1; a nested DDE CloseAllTabs / CloseWindow can
    // remove the tab before the outer CloseTab resumes. Do not index tabs[-1].
    if (idx < 0 || idx >= TabCount()) {
        if (idx < -1) {
            ReportIf(true);
        } else {
            logf("TabsCtrl::RemoveTab: out-of-range idx=%d (tabs=%d)\n", idx, TabCount());
        }
        return 0;
    }
    int selectedTab = selectedIdx;
    TabInfo* tab = tabs[idx];
    UINT_PTR userData = tab->userData;
    VecRemoveAt(tabs, idx);
    delete tab;
    RebuildTabCtrls();
    if (TabCount() > 0 && selectedTab >= 0) {
        if (idx < selectedTab) {
            selectedTab--;
        } else if (idx == selectedTab) {
            selectedTab = 0;
        }
        SetSelected(selectedTab);
    } else {
        selectedIdx = -1;
    }
    LayoutTabs();
    TabsCtrlUpdateAfterChangingTabsCount(this);
    return userData;
}

void TabsCtrl::SwapTabs(int idx1, int idx2) {
    TabInfo* tmp = tabs[idx1];
    tabs[idx1] = tabs[idx2];
    tabs[idx2] = tmp;
    RebuildTabCtrls();
}

// Note: the caller should take care of deleting userData
void TabsCtrl::RemoveAllTabs() {
    DeleteVecMembers(tabs);
    VecReset(tabs);
    selectedIdx = -1;
    RebuildTabCtrls();
    LayoutTabs();
    TabsCtrlUpdateAfterChangingTabsCount(this);
}

TabInfo* TabsCtrl::GetTab(int idx) {
    // This is the fail-safe accessor for tab indices that legitimately go out
    // of range: -1 ("no tab") and a stale index that can briefly occur during
    // teardown / DDE-triggered reload. Both are expected, so just bail to
    // nullptr (callers must null-check).
    if (idx < 0 || idx >= len(tabs)) {
        if (idx < -1) {
            // no sentinel ever produces an index below -1: treat as corruption
            ReportIf(true);
        } else if (idx != -1) {
            // idx >= tabs.Size() (idx >= 0): rare - a stale index during teardown
            // or a caller off-by-one. Log a breadcrumb so genuine caller bugs stay
            // diagnosable, without uploading a debug report. -1 ("no tab" sentinel)
            // is ubiquitous, so stay silent for it.
            logf("TabsCtrl::GetTab: out-of-range idx=%d (tabs=%d)\n", idx, len(tabs));
        }
        return nullptr;
    }
    return tabs[idx];
}

int TabsCtrl::GetSelected() {
    return selectedIdx;
}

int TabsCtrl::SetSelected(int idx) {
    int nTabs = TabCount();
    if (idx < 0 || idx >= nTabs) {
        logf("TabsCtrl::SetSelected(): idx: %d, TabsCount(): %d\n", idx, nTabs);
    }
    ReportIf(idx < 0 || idx >= nTabs);
    int prevSelectedIdx = selectedIdx;
    selectedIdx = idx;
    // Hit-testing must use the same topmost tab as painting during the drop animation.
    VirtCtrl* top = TabCtrlAt(idx);
    int childIdx = VecFind(children, top);
    if (childIdx >= 0) {
        VecRemoveAt(children, childIdx);
        VecAppend(children, top);
    }
    UpdateHover(tabHighlighted);
    HwndRepaintNow(hwnd);
    return prevSelectedIdx;
}

void TabsCtrl::SetHighlighted(int idx) {
    int oldSelectedIdx = selectedIdx;
    if (IsValidIdx(tabForceShowSelected)) {
        oldSelectedIdx = tabForceShowSelected;
    }
    int newSelectedIdx = selectedIdx;
    if (IsValidIdx(idx)) {
        newSelectedIdx = idx;
    }
    if (tabForceShowSelected == idx) {
        return;
    }
    tabForceShowSelected = idx;
    if (oldSelectedIdx == newSelectedIdx) {
        return;
    }
    UpdateHover(tabHighlighted);
    HwndRepaintNow(hwnd);
}
