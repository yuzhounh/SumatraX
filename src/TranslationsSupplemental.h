/* Copyright 2026 SumatraX.
   Supplemental Translations for Chinese (Simplified and Traditional). */

#pragma once

namespace trans {

struct SupplementalEntry {
    const char* en;
    const char* cn;
    const char* tw;
};

static const SupplementalEntry gSupplementalEntries[] = {
    {"&Settings...", "设置(&S)...", "設定(&S)..."},
    {"Settings...", "设置...", "設定..."},
    {"&Advanced Settings...", "高级设置(&A)...", "進階設定(&A)..."},
    {"Advanced Settings...", "高级设置...", "進階設定..."},
    {"&Open Advanced Settings File...", "打开高级设置文件(&O)...", "開啟進階設定檔案(&O)..."},
    {"Open Advanced Settings File...", "打开高级设置文件...", "開啟進階設定檔案..."},
    {"Change Language", "更改语言(&L)...", "變更語言(&L)..."},
    {"&Theme", "主题(&T)", "佈景主題(&T)"},
    {"Reading & view", "阅读与视图", "閱讀與檢視"},
    {"Go to", "跳转", "跳轉"},
    {"File operations", "文件操作", "檔案操作"},
    {"Tools", "工具", "工具"},
    {"Favorites & tab groups", "收藏与标签组", "我的最愛與分頁群組"},
    {"Complete menu", "完整菜单", "完整功能表"},
    {"&Translate with", "翻译为(&T)", "翻譯為(&T)"},
    {"Translate with", "翻译为", "翻譯為"},
    {"S&earch with", "搜索为(&S)", "搜尋為(&S)"},
    {"Search with", "搜索为", "搜尋為"},
    {"&Google", "Google(&G)", "Google(&G)"},
    {"&Bing", "Bing(&B)", "Bing(&B)"},
    {"&DeepL", "DeepL(&D)", "DeepL(&D)"},
    {"&Wikipedia", "维基百科(&W)", "維基百科(&W)"},
    {"Google Sc&holar", "Google 学术(&H)", "Google 學術(&H)"},
    {"Claude C&ode", "Claude Code(&O)", "Claude Code(&O)"},
    {"G&rok Build", "Grok Build(&R)", "Grok Build(&R)"},
    {"OpenAI Code&x", "OpenAI Codex(&X)", "OpenAI Codex(&X)"},
    {"A&ntigravity", "Antigravity(&N)", "Antigravity(&N)"},
    {"Antigravity", "Antigravity", "Antigravity"},
    {"Antigravity chat", "Antigravity 对话", "Antigravity 對話"},
    {"Antigravity chat...", "Antigravity 对话...", "Antigravity 對話..."},
    {"Translate Selection with Antigravity...", "使用 Antigravity 翻译所选内容...", "使用 Antigravity 翻譯選取內容..."},
    {"Visual Search With Google &Lens", "通过 Google 智能镜头搜索(&L)", "透過 Google 智慧鏡頭搜尋(&L)"},
    {"Search with Google Lens", "使用 Google 智能镜头搜索", "使用 Google 智慧鏡頭搜尋"},
    {"Search Image with Google Lens", "使用 Google 智能镜头搜索图片", "使用 Google 智慧鏡頭搜尋圖片"},
    {"Search Page with Google Lens", "使用 Google 智能镜头搜索整页", "使用 Google 智慧鏡頭搜尋整頁"},
    {"Select C&urrent Page", "选择当前页(&P)", "選取目前頁(&P)"},
    {"Select Current Page", "选择当前页", "選取目前頁"},
    {"Copy As &Image To Clipboard", "复制为图片到剪贴板(&I)", "複製為圖片到剪貼簿(&I)"},
    {"Copy Selection As Image", "复制所选内容为图片", "複製選取內容為圖片"},
    {"&Save As Image...", "另存为图片(&S)...", "另存為圖片(&S)..."},
    {"Save As Image...", "另存为图片...", "另存為圖片..."},
    {"&Print Selection...", "打印所选内容(&P)...", "列印選取內容(&P)..."},
    {"Print Selection...", "打印所选内容...", "列印選取內容..."},
    {"&Selection As Image", "所选内容为图片(&S)", "選取內容為圖片(&S)"},
    {"&Zoom To Selection", "缩放到所选内容(&Z)", "縮放到選取內容(&Z)"},
    {"Zoom: To Selection", "缩放: 到所选内容", "縮放: 到選取內容"},
    {"&To Selection", "到所选内容(&T)", "到選取內容(&T)"},
    {"Selected &Image", "所选图片(&I)", "選取的圖片(&I)"},
    {"Select Text With Keyboard", "使用键盘选择文本", "使用鍵盤選取文字"},
    {"Fit &Visible", "适合可见内容(&V)", "符合可見內容(&V)"},
    {"Fit Visible", "适合可见内容", "符合可見內容"},
    {"Zoom: Fit Visible", "缩放: 适合可见内容", "縮放: 符合可見內容"},
    {"Page Aspect", "保持页面比例", "保持頁面比例"},
    {"Convert PDF to Images...", "将 PDF 转换为图片...", "將 PDF 轉換為圖片..."},
    {"Convert PDF to Images", "将 PDF 转换为图片", "將 PDF 轉換為圖片"},
    {"Convert page to &PDF", "将页面转换为 &PDF", "將頁面轉換為 &PDF"},
    {"Convert To PDF...", "转换为 PDF(&P)...", "轉換為 PDF(&P)..."},
    {"Convert to PDF...", "转换为 PDF...", "轉換為 PDF..."},
    {"Convert to PDF", "转换为 PDF", "轉換為 PDF"},
    {"Merge PDF...", "合并 PDF...", "合併 PDF..."},
    {"Merge PDF", "合并 PDF", "合併 PDF"},
    {"Sign Document...", "签名文档...", "簽署文件..."},
    {"Sign Document", "签名文档", "簽署文件"},
    {"Si&gn With Image", "使用图片签名(&G)", "使用圖片簽名(&G)"},
    {"Sign With Image", "使用图片签名", "使用圖片簽名"},
    {"Insert Image...", "插入图片...", "插入圖片..."},
    {"Image From Fi&le...", "来自文件的图片(&L)...", "來自檔案的圖片(&L)..."},
    {"Open Directory in Director&y Opus", "在 Directory Opus 中打开目录(&Y)", "在 Directory Opus 中開啟目錄(&Y)"},
    {"Open using &SumatraPDF File Picker...", "使用 &SumatraPDF 文件选择器打开...",
     "使用 &SumatraPDF 檔案選擇器開啟..."},
    {"Open using &Windows File Picker...", "使用 &Windows 文件选择器打开...", "使用 &Windows 檔案選擇器開啟..."},
    {"Open File With SumatraPDF File Picker...", "使用 SumatraPDF 文件选择器打开文件...",
     "使用 SumatraPDF 檔案選擇器開啟檔案..."},
    {"Open File With Windows File Picker...", "使用 Windows 文件选择器打开文件...",
     "使用 Windows 檔案選擇器開啟檔案..."},
    {"Use SumatraPDF File Picker", "使用 SumatraPDF 文件选择器", "使用 SumatraPDF 檔案選擇器"},
    {"SumatraPDF File Picker", "SumatraPDF 文件选择器", "SumatraPDF 檔案選擇器"},
    {"Open File Without History...", "打开文件且不保留历史记录...", "開啟檔案且不保留歷史記錄..."},
    {"Open Recent File", "打开最近的文件", "開啟最近的檔案"},
    {"Delete File And Open Next", "删除当前文件并打开下一个", "刪除目前檔案並開啟下一個"},
    {"Delete Cached Files", "清除缓存文件", "清除快取檔案"},
    {"Save changes", "保存更改", "儲存變更"},
    {"Save Changes", "保存更改", "儲存變更"},
    {"Save to new file", "保存到新文件", "儲存至新檔案"},
    {"Discard changes", "放弃更改", "放棄變更"},
    {"Discard Changes", "放弃更改", "放棄變更"},
    {"Save Shortc&ut...", "保存快捷方式(&U)...", "儲存捷徑(&U)..."},
    {"New Window", "新建窗口", "新視窗"},
    {"&Automatically Scroll", "自动滚动(&A)", "自動捲動(&A)"},
    {"Automatically Scroll", "自动滚动", "自動捲動"},
    {"Automatically Scroll Faster", "加快自动滚动速度", "加快自動捲動速度"},
    {"Automatically Scroll Slower", "减慢自动滚动速度", "減慢自動捲動速度"},
    {"&Trim Empty Margins", "裁剪空白边距(&T)", "裁切空白邊界(&T)"},
    {"&Uniform Page Width", "统一页面宽度(&U)", "統一頁面寬度(&U)"},
    {"Page Grid", "页面网格", "頁面格線"},
    {"Configure Page Grid...", "配置页面网格...", "配置頁面格線..."},
    {"Read&ing Bar", "阅读指示条(&I)", "閱讀指示條(&I)"},
    {"Reading Bar", "阅读指示条", "閱讀指示條"},
    {"Reading Bar Invert", "反转阅读指示条颜色", "反轉閱讀指示條顏色"},
    {"Transparency Gri&d", "透明背景网格(&D)", "透明背景格線(&D)"},
    {"Navigate Thumbnails", "缩略图导航", "縮圖導覽"},
    {"Sho&w Thumbnails", "显示缩略图(&T)", "顯示縮圖(&T)"},
    {"Show &Thumbnails", "显示缩略图(&T)", "顯示縮圖(&T)"},
    {"Sh&ow Toolbar", "显示工具栏(&O)", "顯示工具列(&O)"},
    {"Show Me&nu", "显示菜单(&M)", "顯示功能表(&M)"},
    {"Fulls&creen", "全屏(&F)", "全螢幕(&F)"},
    {"&Browse Files In Folder...", "浏览文件夹中的文件(&B)...", "瀏覽資料夾中的檔案(&B)..."},
    {"Browse Files In Folder...", "浏览文件夹中的文件...", "瀏覽資料夾中的檔案..."},
    {"&Previous File In Folder", "文件夹中的上一个文件(&P)", "資料夾中的上一個檔案(&P)"},
    {"&Next File In Folder", "文件夹中的下一个文件(&N)", "資料夾中的下一個檔案(&N)"},
    {"Go To Home Page", "前往主页", "前往首頁"},
    {"Go to Favorite", "前往收藏", "前往我的最愛"},
    {"Generate Table Of Contents", "生成目录", "產生目錄"},
    {"Follow Link With Keyboard", "键盘跟随链接", "鍵盤跟隨連結"},
    {"Fix Default App For Extension", "修复文件扩展名默认应用", "修復副檔名預設關聯"},
    {"Create &Under Cursor", "在光标处创建(&U)", "在游標處建立(&U)"},
    {"Create From Selection", "从选区创建", "從選取內容建立"},
    {"Copy Annotation", "复制注释", "複製註解"},
    {"Cut Annotation", "剪切注释", "剪下註解"},
    {"Paste Annotation", "粘贴注释", "貼上註解"},
    {"Find Annotation", "查找注释", "尋找註解"},
    {"Sho&w Comment", "显示批注(&W)", "顯示註解(&W)"},
    {"Show Comment", "显示批注", "顯示註解"},
    {"&Highlight Form Fields", "高亮表单字段(&H)", "凸顯表單欄位(&H)"},
    {"&Highlighter", "高亮画笔(&H)", "螢光筆(&H)"},
    {"Highlighter", "高亮画笔", "螢光筆"},
    {"Insert Te&xt", "插入文本(&X)", "插入文字(&X)"},
    {"Insert Text Snippet", "插入文本片段", "插入文字片段"},
    {"Apply Redactions", "应用密文遮盖", "套用塗黑遮蓋"},
    {"Redo", "重做", "重做"},
    {"Undo", "撤销", "復原"},
    {"Document Properties...", "文档属性(&D)...", "文件屬性(&D)..."},
    {"Show Keyboard Shortcuts", "显示快捷键说明", "顯示快速鍵說明"},
    {"Change eBook Settings...", "更改电子书设置...", "變更電子書設定..."},
    {"Toggle Citation Hover Preview", "切换引用悬浮预览", "切換引用懸浮預覽"},
    {"Toggle Disable Links", "切换禁用链接", "切換停用連結"},
    {"Toggle Edit PDF", "切换编辑 PDF 模式", "切換編輯 PDF 模式"},
    {"Toggle Free Pan", "切换自由平移", "切換自由平移"},
    {"Toggle Grayscale", "切换灰度模式", "切換灰階模式"},
    {"Toggle Highlight Form Fields", "切换高亮表单字段", "切換凸顯表單欄位"},
    {"Toggle Laser Pointer", "切换激光笔", "切換雷射筆"},
    {"Toggle Page Boxes", "切换页面边界框", "切換頁面邊界框"},
    {"Toggle Page Grid", "切换页面网格", "切換頁面格線"},
    {"Toggle Read Aloud", "切换朗读", "切換朗讀"},
    {"Toggle Show Images", "切换显示图片", "切換顯示圖片"},
    {"Toggle Thumbnails", "切换缩略图", "切換縮圖"},
    {"Toggle Transparency Grid", "切换透明背景网格", "切換透明背景格線"},
    {"Toggle Trim Empty Margins", "切换裁剪空白边距", "切換裁切空白邊界"},
    {"Toggle Uniform Page Width", "切换统一页面宽度", "切換統一頁面寬度"},
    {"Toggle Windows Previewer", "切换 Windows 预览处理程序", "切換 Windows 預覽處理常式"},
    {"Toggle Windows Search Filter", "切换 Windows 搜索筛选器", "切換 Windows 搜尋篩選器"},
    {"Toggle Boolean Setting", "切换布尔设置", "切換布林設定"},
    {"Read Aloud: Show In Toolbar", "朗读: 在工具栏显示", "朗讀: 在工具列顯示"},
    {"Show Generated HTML", "显示生成的 HTML", "顯示產生的 HTML"},
    {"Debug: Show Fit Content Area", "调试: 显示适应内容区域", "偵錯: 顯示符合內容區域"},
    {"Debug: Toggle DPI Override", "调试: 切换 DPI 覆盖", "偵錯: 切換 DPI 覆寫"},
};

static bool EqIgnoreAmpersand(Str a, Str b) {
    const char* sa = a.s;
    const char* ea = a.s + a.len;
    const char* sb = b.s;
    const char* eb = b.s + b.len;
    while (sa < ea && sb < eb) {
        if (*sa == '&' && (sa + 1 < ea) && *(sa + 1) != '&') {
            sa++;
            continue;
        }
        if (*sb == '&' && (sb + 1 < eb) && *(sb + 1) != '&') {
            sb++;
            continue;
        }
        if (*sa != *sb) {
            return false;
        }
        sa++;
        sb++;
    }
    while (sa < ea && *sa == '&') sa++;
    while (sb < eb && *sb == '&') sb++;
    return sa == ea && sb == eb;
}

inline Str GetSupplementalTranslation(Str s, Str langCode) {
    if (len(s) == 0) {
        return {};
    }
    bool isCn = str::EqI(langCode, StrL("cn"));
    bool isTw = str::EqI(langCode, StrL("tw"));
    if (!isCn && !isTw) {
        return {};
    }

    // 1. Exact match pass
    for (size_t i = 0; i < dimof(gSupplementalEntries); i++) {
        const auto& entry = gSupplementalEntries[i];
        if (str::Eq(s, Str(entry.en))) {
            const char* tr = isCn ? entry.cn : entry.tw;
            return tr ? Str(tr) : Str{};
        }
    }

    // 2. Ignore '&' pass
    for (size_t i = 0; i < dimof(gSupplementalEntries); i++) {
        const auto& entry = gSupplementalEntries[i];
        if (EqIgnoreAmpersand(s, Str(entry.en))) {
            const char* tr = isCn ? entry.cn : entry.tw;
            return tr ? Str(tr) : Str{};
        }
    }

    return {};
}

} // namespace trans
