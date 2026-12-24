/*
 * The Win32 calls port/launcher makes, on Qt: the Windows launcher's C files are
 * compiled unmodified against win32/ and these functions, so both launchers have
 * the same options. A call or constant missing here is a build error.
 *
 * Windows are HWNDs over widgets, placed by the pixel as the launcher asks (Qt
 * scales them). Paths keep the backslashes of the shared readers until used.
 */
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
extern "C"
{
#include "update.h"
}

#include "launcher_qt.h"

#include <QtWidgets>
#include <linux/input-event-codes.h>

#include <deque>
#include <map>
#include <mutex>
#include <string>

struct PortWindow
{
    QWidget *widget = nullptr;
    HWND parent = nullptr;
    WNDPROC proc = nullptr;
    int id = 0;
    DWORD style = 0;
    bool enabled = true;
};

namespace
{
std::map<std::wstring, WNDCLASSW> classes;
std::map<QWidget *, HWND> windows;
std::deque<MSG> queue;
std::mutex queueLock;
bool quitting = false;
QFont drawFont;

QString text(const wchar_t *s) { return s ? QString::fromWCharArray(s) : QString(); }

void copy(const QString &s, wchar_t *out, int size)
{
    const std::wstring w = s.toStdWString();
    if (size > 0)
    {
        out[w.copy(out, size - 1)] = 0;
    }
}

void post(HWND h, UINT m, WPARAM w, LPARAM l)
{
    {
        std::lock_guard<std::mutex> lock(queueLock);
        queue.push_back({h, m, w, l});
    }
    if (auto *d = QAbstractEventDispatcher::instance(qApp->thread()))
    {
        d->wakeUp();
    }
}

template <class T> T *as(HWND h) { return h ? qobject_cast<T *>(h->widget) : nullptr; }

void command(HWND h, int code)
{
    if (h->parent)
    {
        SendMessageW(h->parent, WM_COMMAND, MAKEWPARAM(h->id, code), (LPARAM)h);
    }
}

/* evdev key -> Win32 virtual key; scan code and extended bit as WM_KEYDOWN has them */
int virtualKey(int key, int *scan, int *extended)
{
    static const std::map<int, int> keys = {{KEY_BACKSPACE, VK_BACK},
                                            {KEY_TAB, VK_TAB},
                                            {KEY_ENTER, VK_RETURN},
                                            {KEY_KPENTER, VK_RETURN},
                                            {KEY_LEFTSHIFT, VK_SHIFT},
                                            {KEY_RIGHTSHIFT, VK_SHIFT},
                                            {KEY_LEFTCTRL, VK_CONTROL},
                                            {KEY_RIGHTCTRL, VK_CONTROL},
                                            {KEY_LEFTALT, VK_MENU},
                                            {KEY_RIGHTALT, VK_MENU},
                                            {KEY_CAPSLOCK, VK_CAPITAL},
                                            {KEY_ESC, VK_ESCAPE},
                                            {KEY_SPACE, VK_SPACE},
                                            {KEY_PAGEUP, VK_PRIOR},
                                            {KEY_PAGEDOWN, VK_NEXT},
                                            {KEY_END, VK_END},
                                            {KEY_HOME, VK_HOME},
                                            {KEY_LEFT, VK_LEFT},
                                            {KEY_UP, VK_UP},
                                            {KEY_RIGHT, VK_RIGHT},
                                            {KEY_DOWN, VK_DOWN},
                                            {KEY_INSERT, VK_INSERT},
                                            {KEY_DELETE, VK_DELETE},
                                            {KEY_KPASTERISK, VK_MULTIPLY},
                                            {KEY_KPPLUS, VK_ADD},
                                            {KEY_KPMINUS, VK_SUBTRACT},
                                            {KEY_KPDOT, VK_DECIMAL},
                                            {KEY_KPSLASH, VK_DIVIDE},
                                            {KEY_SEMICOLON, VK_OEM_1},
                                            {KEY_EQUAL, VK_OEM_PLUS},
                                            {KEY_COMMA, VK_OEM_COMMA},
                                            {KEY_MINUS, VK_OEM_MINUS},
                                            {KEY_DOT, VK_OEM_PERIOD},
                                            {KEY_SLASH, VK_OEM_2},
                                            {KEY_GRAVE, VK_OEM_3},
                                            {KEY_LEFTBRACE, VK_OEM_4},
                                            {KEY_BACKSLASH, VK_OEM_5},
                                            {KEY_RIGHTBRACE, VK_OEM_6},
                                            {KEY_APOSTROPHE, VK_OEM_7},
                                            {KEY_0, '0'},
                                            {KEY_F11, VK_F11},
                                            {KEY_KP0, 0x60},
                                            {KEY_KP1, 0x61},
                                            {KEY_KP2, 0x62},
                                            {KEY_KP3, 0x63},
                                            {KEY_KP4, 0x64},
                                            {KEY_KP5, 0x65},
                                            {KEY_KP6, 0x66},
                                            {KEY_KP7, 0x67},
                                            {KEY_KP8, 0x68},
                                            {KEY_KP9, 0x69}};
    static const char *const rows[] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    static const int starts[] = {KEY_Q, KEY_A, KEY_Z};

    *scan = key == KEY_RIGHTSHIFT ? 0x36 : 0;
    *extended = key == KEY_RIGHTCTRL || key == KEY_RIGHTALT || key == KEY_KPENTER;
    for (int r = 0; r < 3; r++)
    {
        if (key >= starts[r] && key < starts[r] + (int)strlen(rows[r]))
        {
            return rows[r][key - starts[r]];
        }
    }
    if (key >= KEY_1 && key <= KEY_9)
    {
        return '1' + key - KEY_1;
    }
    if (key >= KEY_F1 && key <= KEY_F10)
    {
        return VK_F1 + key - KEY_F1;
    }
    const auto it = keys.find(key);
    return it == keys.end() ? 0 : it->second;
}

/* Feeds the keys the launcher reads itself to its message loop. */
struct Filter : QObject
{
    bool eventFilter(QObject *o, QEvent *e) override
    {
        auto *w = qobject_cast<QWidget *>(o);
        if (!w)
        {
            return false;
        }
        const auto top = windows.find(w->window());
        if (top == windows.end())
        {
            return false;
        }
        switch (e->type())
        {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::Wheel:
        case QEvent::KeyPress:
        case QEvent::Shortcut:
            if (!top->second->enabled)
            {
                return true; /* behind a dialog */
            }
            break;
        default:
            return false;
        }
        if (e->type() != QEvent::KeyPress)
        {
            return false;
        }
        auto *k = static_cast<QKeyEvent *>(e);
        const bool enter = k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter;
        if (k->key() != Qt::Key_Escape && w != w->window() && !(enter && qobject_cast<QLineEdit *>(w)))
        {
            return false;
        }
        int scan, extended;
        const int vk = virtualKey((int)k->nativeScanCode() - 8, &scan, &extended);
        const auto h = windows.find(w);
        if (vk)
        {
            post(h == windows.end() ? top->second : h->second, WM_KEYDOWN, vk,
                 ((LPARAM)scan << 16) | ((LPARAM)extended << 24));
        }
        return true;
    }
};

struct Top : QWidget
{
    using QWidget::QWidget;
    void closeEvent(QCloseEvent *e) override
    {
        const HWND h = windows[this];
        e->ignore();
        if (h->enabled)
        {
            SendMessageW(h, WM_CLOSE, 0, 0);
        }
    }
};

/* Wrapped text laid out for Segoe UI: a smaller font where this one is wider. */
void fit(QLabel *l)
{
    QFont f = l->font();
    while (l->wordWrap() && l->heightForWidth(l->width()) > l->height() && f.pixelSize() > 9)
    {
        f.setPixelSize(f.pixelSize() - 1);
        l->setFont(f);
    }
}

void listState(HWND h, int row, UINT now, UINT before)
{
    NMLISTVIEW n = {{h, (UINT_PTR)h->id, LVN_ITEMCHANGED}, row, now, before, LVIF_STATE};
    SendMessageW(h->parent, WM_NOTIFY, h->id, (LPARAM)&n);
}

QWidget *control(HWND h, const std::wstring &cls, const QString &caption, DWORD style, QWidget *parent)
{
    if (cls == L"BUTTON")
    {
        const int kind = style & 0xF;
        if (kind == BS_GROUPBOX)
        {
            return new QGroupBox(caption, parent);
        }
        if (kind == BS_CHECKBOX || kind == BS_AUTOCHECKBOX)
        {
            auto *b = new QCheckBox(caption, parent);
            QObject::connect(b, &QCheckBox::clicked,
                             [=](bool on)
                             {
                                 if (kind == BS_CHECKBOX)
                                 {
                                     b->setChecked(!on);
                                 }
                                 command(h, BN_CLICKED);
                             });
            return b;
        }
        auto *b = new QPushButton(caption, parent);
        b->setDefault(kind == BS_DEFPUSHBUTTON);
        QObject::connect(b, &QPushButton::clicked, [=] { command(h, BN_CLICKED); });
        return b;
    }
    if (cls == L"COMBOBOX")
    {
        auto *c = new QComboBox(parent);
        QObject::connect(c, &QComboBox::activated, [=] { command(h, CBN_SELCHANGE); });
        return c;
    }
    if (cls == L"EDIT")
    {
        auto *l = new QLineEdit(caption, parent);
        if (style & ES_PASSWORD)
        {
            l->setEchoMode(QLineEdit::Password);
        }
        QObject::connect(l, &QLineEdit::textChanged, [=] { command(h, EN_CHANGE); });
        return l;
    }
    if (cls == L"LISTBOX")
    {
        auto *l = new QListWidget(parent);
        if (style & LBS_MULTICOLUMN)
        {
            l->setFlow(QListView::TopToBottom);
            l->setWrapping(true);
            l->setResizeMode(QListView::Adjust);
        }
        QObject::connect(l, &QListWidget::currentRowChanged,
                         [=](int row)
                         {
                             if (row >= 0)
                             {
                                 command(h, LBN_SELCHANGE);
                             }
                         });
        QObject::connect(l, &QListWidget::itemDoubleClicked, [=] { command(h, LBN_DBLCLK); });
        return l;
    }
    if (cls == L"LISTVIEW")
    {
        auto *t = new QTreeWidget(parent);
        t->setRootIsDecorated(false);
        t->setColumnCount(0);
        QObject::connect(t, &QTreeWidget::currentItemChanged,
                         [=](QTreeWidgetItem *now)
                         {
                             if (now)
                             {
                                 listState(h, t->indexOfTopLevelItem(now), LVIS_SELECTED, 0);
                             }
                         });
        QObject::connect(t, &QTreeWidget::itemChanged,
                         [=](QTreeWidgetItem *i, int)
                         {
                             const bool on = i->checkState(0) == Qt::Checked;
                             const int row = t->indexOfTopLevelItem(i);
                             if (row >= 0)
                             {
                                 listState(h, row, INDEXTOSTATEIMAGEMASK(on ? 2 : 1),
                                           INDEXTOSTATEIMAGEMASK(on ? 1 : 2));
                             }
                         });
        return t;
    }
    auto *l = new QLabel(caption, parent);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(!(style & (SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_PATHELLIPSIS)));
    l->setAlignment(((style & 3) == SS_CENTER  ? Qt::AlignHCenter
                     : (style & 3) == SS_RIGHT ? Qt::AlignRight
                                               : Qt::AlignLeft) |
                    ((style & SS_CENTERIMAGE) ? Qt::AlignVCenter : Qt::AlignTop));
    return l;
}
} // namespace

extern "C"
{
/* --- windows --- */
WORD RegisterClassW(const WNDCLASSW *wc)
{
    classes[wc->lpszClassName] = *wc;
    return 1;
}
BOOL GetClassInfoW(HINSTANCE, LPCWSTR cls, WNDCLASSW *wc)
{
    const auto i = classes.find(cls);
    if (i == classes.end())
    {
        return FALSE;
    }
    *wc = i->second;
    return TRUE;
}

HWND CreateWindowExW(DWORD, LPCWSTR cls, LPCWSTR caption, DWORD style, int x, int y, int w, int h, HWND parent,
                     HMENU id, HINSTANCE, LPVOID)
{
    const HWND window = new PortWindow;
    window->parent = parent;
    window->id = (int)(intptr_t)id;
    window->style = style;
    if (!wcscmp(cls, TOOLTIPS_CLASSW))
    {
        return window;
    }
    const auto top = classes.find(cls);
    if (top != classes.end())
    {
        window->proc = top->second.lpfnWndProc;
        window->widget = new Top(parent ? parent->widget : nullptr, parent ? Qt::Dialog : Qt::Window);
        window->widget->setWindowTitle(text(caption));
        window->widget->setFocusPolicy(Qt::StrongFocus);
        window->widget->setFixedSize(w, h);
        if (x != CW_USEDEFAULT)
        {
            window->widget->move(x, y);
        }
    }
    else
    {
        window->widget = control(window, cls, text(caption), style, parent->widget);
        /* a drop-down's height is its open list's */
        window->widget->setGeometry(x, y, w, !wcscmp(cls, WC_COMBOBOXW) ? 24 : h);
        if (style & WS_DISABLED)
        {
            window->widget->setEnabled(false);
        }
        window->widget->show();
    }
    windows[window->widget] = window;
    return window;
}

BOOL DestroyWindow(HWND h)
{
    if (!IsWindow(h))
    {
        return FALSE;
    }
    if (h->proc)
    {
        h->proc(h, WM_DESTROY, 0, 0);
    }
    for (QWidget *c : h->widget->findChildren<QWidget *>())
    {
        const auto i = windows.find(c);
        if (i != windows.end())
        {
            i->second->widget = nullptr;
            windows.erase(i);
        }
    }
    windows.erase(h->widget);
    h->widget->hide();
    h->widget->deleteLater();
    h->widget = nullptr;
    return TRUE;
}

BOOL IsWindow(HWND h) { return h && h->widget; }
BOOL IsWindowVisible(HWND h) { return IsWindow(h) && h->widget->isVisible(); }
BOOL ShowWindow(HWND h, int)
{
    h->widget->show();
    h->widget->raise();
    h->widget->activateWindow();
    return TRUE;
}
BOOL UpdateWindow(HWND h)
{
    h->widget->repaint();
    return TRUE;
}
BOOL RedrawWindow(HWND h, const RECT *, HANDLE, UINT)
{
    h->widget->update();
    return TRUE;
}
BOOL EnableWindow(HWND h, BOOL on)
{
    if (!IsWindow(h))
    {
        return FALSE;
    }
    h->enabled = on;
    if (!h->proc)
    {
        h->widget->setEnabled(on);
    }
    return TRUE;
}
BOOL IsWindowEnabled(HWND h) { return IsWindow(h) && h->enabled; }
HWND SetFocus(HWND h)
{
    h->widget->setFocus();
    return nullptr;
}
BOOL SetForegroundWindow(HWND h)
{
    if (IsWindow(h))
    {
        h->widget->activateWindow();
    }
    return TRUE;
}
BOOL GetWindowRect(HWND h, RECT *r)
{
    const QPoint p = h->widget->mapToGlobal(QPoint());
    *r = {p.x(), p.y(), p.x() + h->widget->width(), p.y() + h->widget->height()};
    return TRUE;
}
BOOL AdjustWindowRect(RECT *, DWORD, BOOL) { return TRUE; }
BOOL EnumWindows(WNDENUMPROC, LPARAM) { return TRUE; }
DWORD GetWindowThreadProcessId(HWND, DWORD *) { return 0; }
HWND GetWindow(HWND, UINT) { return nullptr; }
BOOL AllowSetForegroundWindow(DWORD) { return TRUE; }
HWND GetDlgItem(HWND h, int id)
{
    for (const auto &i : windows)
    {
        if (i.second->parent == h && i.second->id == id && !i.second->proc)
        {
            return i.second;
        }
    }
    return nullptr;
}
BOOL CheckDlgButton(HWND h, int id, UINT on)
{
    SendMessageW(GetDlgItem(h, id), BM_SETCHECK, on, 0);
    return TRUE;
}
UINT IsDlgButtonChecked(HWND h, int id) { return (UINT)SendMessageW(GetDlgItem(h, id), BM_GETCHECK, 0, 0); }
LRESULT SendDlgItemMessageW(HWND h, int id, UINT m, WPARAM w, LPARAM l)
{
    return SendMessageW(GetDlgItem(h, id), m, w, l);
}

BOOL SetWindowTextW(HWND h, LPCWSTR s)
{
    const QString t = text(s);
    if (QThread::currentThread() != qApp->thread())
    {
        QMetaObject::invokeMethod(qApp, [=] { SetWindowTextW(h, t.toStdWString().c_str()); });
        return TRUE;
    }
    if (!IsWindow(h))
    {
        return FALSE;
    }
    if (auto *l = as<QLabel>(h))
    {
        l->setText((h->style & (SS_ENDELLIPSIS | SS_PATHELLIPSIS))
                       ? l->fontMetrics().elidedText(t, (h->style & SS_PATHELLIPSIS) ? Qt::ElideMiddle : Qt::ElideRight,
                                                     l->width())
                       : t);
        fit(l);
    }
    else if (auto *b = as<QAbstractButton>(h))
    {
        b->setText(t);
    }
    else if (auto *e = as<QLineEdit>(h))
    {
        e->setText(t);
    }
    else
    {
        h->widget->setWindowTitle(t);
    }
    return TRUE;
}
BOOL SetWindowTextA(HWND h, const char *s) { return SetWindowTextW(h, QString::fromUtf8(s).toStdWString().c_str()); }
int GetWindowTextW(HWND h, wchar_t *out, int size)
{
    const auto *e = as<QLineEdit>(h);
    const auto *b = as<QAbstractButton>(h);
    copy(e ? e->text() : b ? b->text() : h->widget->windowTitle(), out, size);
    return (int)wcslen(out);
}
UINT GetDlgItemTextW(HWND h, int id, wchar_t *out, int size) { return GetWindowTextW(GetDlgItem(h, id), out, size); }
BOOL SetDlgItemTextW(HWND h, int id, LPCWSTR s) { return SetWindowTextW(GetDlgItem(h, id), s); }

/* --- messages --- */
LRESULT SendMessageW(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (!h)
    {
        return 0;
    }
    if (m == TTM_ADDTOOLW)
    {
        const auto *t = (const TOOLINFOW *)l;
        const HWND target = (HWND)t->uId;
        if (IsWindow(target))
        {
            target->widget->setToolTip("<qt>" + text(t->lpszText).toHtmlEscaped().replace('\n', "<br>") + "</qt>");
        }
        return 1;
    }
    if (!h->widget)
    {
        return 0;
    }
    if (h->proc)
    {
        return h->proc(h, m, w, l);
    }
    if (m == WM_SETFONT)
    {
        if (w)
        {
            h->widget->setFont(*(QFont *)w);
        }
        if (auto *l = as<QLabel>(h))
        {
            fit(l);
        }
        return 0;
    }
    if (auto *b = as<QCheckBox>(h))
    {
        if (m == BM_SETCHECK)
        {
            b->setChecked(w == BST_CHECKED);
        }
        return b->isChecked() ? BST_CHECKED : BST_UNCHECKED;
    }
    if (auto *c = as<QComboBox>(h))
    {
        switch (m)
        {
        case CB_ADDSTRING:
            c->addItem(text((const wchar_t *)l));
            return c->count() - 1;
        case CB_DELETESTRING:
            c->removeItem((int)w);
            return c->count();
        case CB_GETCOUNT:
            return c->count();
        case CB_GETCURSEL:
            return c->currentIndex();
        case CB_SETCURSEL:
            c->setCurrentIndex((int)w);
            return (LRESULT)w;
        case CB_GETLBTEXT:
            wcscpy((wchar_t *)l, c->itemText((int)w).toStdWString().c_str());
            return 0;
        }
    }
    if (auto *b = as<QListWidget>(h))
    {
        const QSignalBlocker quiet(b); /* only the player's choices are told */
        switch (m)
        {
        case LB_ADDSTRING:
            b->addItem(text((const wchar_t *)l));
            return b->count() - 1;
        case LB_RESETCONTENT:
            b->clear();
            return 0;
        case LB_GETCURSEL:
            return b->currentRow();
        case LB_SETCURSEL:
            b->setCurrentRow((int)w);
            return 0;
        case LB_SETCOLUMNWIDTH:
            b->setGridSize(QSize((int)w, b->fontMetrics().height() + 2));
            return 0;
        case LB_SETITEMDATA:
            b->item((int)w)->setData(Qt::UserRole, (qlonglong)l);
            return 0;
        case LB_GETITEMDATA:
            return (LRESULT)b->item((int)w)->data(Qt::UserRole).toLongLong();
        }
    }
    if (auto *e = as<QLineEdit>(h))
    {
        if (m == EM_LIMITTEXT)
        {
            e->setMaxLength((int)w);
        }
    }
    return 0;
}
BOOL PostMessageW(HWND h, UINT m, WPARAM w, LPARAM l)
{
    post(h, m, w, l);
    return TRUE;
}
LRESULT DefWindowProcW(HWND h, UINT m, WPARAM, LPARAM)
{
    if (m == WM_CLOSE)
    {
        DestroyWindow(h);
    }
    return 0;
}
void PostQuitMessage(int) { quitting = true; }

/* One message, or WM_NULL after Qt has handled events: the launcher's dialogs check their state each turn. */
BOOL GetMessageW(MSG *msg, HWND, UINT, UINT)
{
    for (int turn = 0;; turn++)
    {
        {
            std::lock_guard<std::mutex> lock(queueLock);
            if (!queue.empty())
            {
                *msg = queue.front();
                queue.pop_front();
                return TRUE;
            }
        }
        if (quitting)
        {
            quitting = false;
            *msg = {};
            return FALSE;
        }
        if (turn)
        {
            *msg = {};
            return TRUE;
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    }
}
BOOL PeekMessageW(MSG *, HWND, UINT, UINT, UINT)
{
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    return FALSE;
}
BOOL TranslateMessage(const MSG *) { return TRUE; }
LRESULT DispatchMessageW(const MSG *m)
{
    return m->message && IsWindow(m->hwnd) && m->hwnd->proc ? m->hwnd->proc(m->hwnd, m->message, m->wParam, m->lParam)
                                                            : 0;
}
BOOL IsDialogMessageW(HWND h, MSG *m)
{
    if (m->message != WM_KEYDOWN || m->wParam != VK_RETURN || !IsWindow(h))
    {
        return FALSE;
    }
    for (auto *b : h->widget->findChildren<QPushButton *>())
    {
        if (b->isDefault() && b->isEnabled())
        {
            b->click();
            return TRUE;
        }
    }
    return FALSE;
}

/* --- list view (Mods) --- */
void ListView_InsertColumn(HWND h, int i, const LVCOLUMNW *c)
{
    auto *t = as<QTreeWidget>(h);
    t->setColumnCount(i + 1);
    t->headerItem()->setText(i, text(c->pszText));
    t->setColumnWidth(i, c->cx);
}
void ListView_InsertItem(HWND h, const LVITEMW *i)
{
    auto *t = as<QTreeWidget>(h);
    auto *r = new QTreeWidgetItem;
    r->setText(0, text(i->pszText));
    r->setCheckState(0, Qt::Unchecked);
    t->insertTopLevelItem(i->iItem, r);
}
void ListView_SetItemText(HWND h, int row, int col, const wchar_t *s)
{
    as<QTreeWidget>(h)->topLevelItem(row)->setText(col, text(s));
}
void ListView_GetItemText(HWND h, int row, int col, wchar_t *out, int size)
{
    copy(as<QTreeWidget>(h)->topLevelItem(row)->text(col), out, size);
}
void ListView_SetCheckState(HWND h, int row, BOOL on)
{
    as<QTreeWidget>(h)->topLevelItem(row)->setCheckState(0, on ? Qt::Checked : Qt::Unchecked);
}
void ListView_SetItemState(HWND h, int row, UINT, UINT)
{
    auto *t = as<QTreeWidget>(h);
    t->setCurrentItem(t->topLevelItem(row));
}

/* --- text, fonts, cursors --- */
int MessageBoxW(HWND h, LPCWSTR s, LPCWSTR title, UINT flags)
{
    QMessageBox b(IsWindow(h) ? h->widget : nullptr);
    b.setIcon((flags & 0x70) == MB_ICONERROR      ? QMessageBox::Critical
              : (flags & 0x70) == MB_ICONWARNING  ? QMessageBox::Warning
              : (flags & 0x70) == MB_ICONQUESTION ? QMessageBox::Question
                                                  : QMessageBox::Information);
    b.setWindowTitle(text(title));
    b.setTextFormat(Qt::PlainText);
    b.setText(text(s).replace('\\', '/')); /* the shared readers' paths */
    const int kind = flags & 0xF;
    b.setStandardButtons(kind == MB_YESNO         ? QMessageBox::Yes | QMessageBox::No
                         : kind == MB_YESNOCANCEL ? QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel
                                                  : QMessageBox::StandardButtons(QMessageBox::Ok));
    if (flags & MB_DEFBUTTON2)
    {
        b.setDefaultButton(QMessageBox::No);
    }
    const int r = b.exec();
    return r == QMessageBox::Yes ? IDYES : r == QMessageBox::No ? IDNO : r == QMessageBox::Cancel ? IDCANCEL : IDOK;
}
HFONT CreateFontIndirectW(const LOGFONTW *l)
{
    auto *f = new QFont(qApp->font());
    f->setPixelSize(l->lfHeight);
    f->setBold(l->lfWeight >= FW_BOLD);
    return f;
}
int GetObjectW(HGDIOBJ o, int size, void *out)
{
    const auto *f = (const QFont *)o;
    *(LOGFONTW *)out = {f->pixelSize(), f->bold() ? FW_BOLD : 400};
    return size;
}
BOOL DeleteObject(HGDIOBJ o)
{
    delete (QFont *)o;
    return TRUE;
}
BOOL SystemParametersInfoW(UINT, UINT, void *p, UINT)
{
    ((NONCLIENTMETRICSW *)p)->lfMessageFont = {12, 400};
    return TRUE;
}
HDC GetDC(HWND) { return &drawFont; }
int ReleaseDC(HWND, HDC) { return 1; }
HGDIOBJ SelectObject(HDC, HGDIOBJ o)
{
    if (o)
    {
        drawFont = *(QFont *)o;
    }
    return nullptr;
}
int GetDeviceCaps(HDC, int) { return 96; } /* Qt scales */
BOOL GetTextExtentPoint32W(HDC, LPCWSTR s, int n, SIZE *z)
{
    const QFontMetrics m(drawFont);
    *z = {m.horizontalAdvance(QString::fromWCharArray(s, n)), m.height()};
    return TRUE;
}
int SetBkMode(HDC, int) { return 0; }
HBRUSH GetSysColorBrush(int) { return nullptr; }
int GetSystemMetrics(int) { return qApp->style()->pixelMetric(QStyle::PM_ScrollBarExtent); }
HCURSOR LoadCursor(HINSTANCE, int c) { return (HCURSOR)(intptr_t)c; }
HICON LoadIcon(HINSTANCE, int) { return nullptr; }
HCURSOR SetCursor(HCURSOR c)
{
    if (c)
    {
        QApplication::setOverrideCursor(Qt::WaitCursor);
    }
    else
    {
        QApplication::restoreOverrideCursor();
    }
    return nullptr;
}
/* --- system --- */
BOOL SetProcessDPIAware(void) { return TRUE; }
DWORD GetModuleFileNameW(HMODULE, wchar_t *out, DWORD size)
{
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    copy(QFile::decodeName(path), out, size);
    return (DWORD)wcslen(out);
}
BOOL CreateProcessW(LPCWSTR app, wchar_t *, void *, void *, BOOL, DWORD, void *, LPCWSTR dir, STARTUPINFOW *,
                    PROCESS_INFORMATION *pi)
{
    const QString name = QFileInfo(text(app).replace('\\', '/')).completeBaseName();
    const QString program = gameProgram(QCoreApplication::applicationDirPath(), name);
    qint64 pid = 0;
    *pi = {};
    if (!QProcess::startDetached(program, {}, text(dir).replace('\\', '/'), &pid))
    {
        return FALSE;
    }
    pi->dwProcessId = (DWORD)pid;
    return TRUE;
}
HINSTANCE ShellExecuteA(HWND, const char *, const char *file, const char *, const char *, int)
{
    char path[MAX_PATH];
    if (port_host_path(file, path))
    {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromLocal8Bit(path)));
    }
    return nullptr;
}
PIDLIST_ABSOLUTE SHBrowseForFolderW(const BROWSEINFOW *b)
{
    const QString d = QFileDialog::getExistingDirectory(b->hwndOwner->widget, text(b->lpszTitle));
    return d.isEmpty() ? nullptr : wcsdup(d.toStdWString().c_str());
}
BOOL SHGetPathFromIDListW(PIDLIST_ABSOLUTE l, wchar_t *out)
{
    wcsncpy(out, l, MAX_PATH - 1);
    out[MAX_PATH - 1] = 0;
    return TRUE;
}
void CoTaskMemFree(void *p) { free(p); }

/* --- update.c replaces Windows executables; on Linux the button opens the releases page --- */
void update_cleanup(void) {}
void update_check_async(HWND) {}
int update_run(HWND)
{
    QDesktopServices::openUrl(QUrl("https://github.com/fmil95/rewraithed/releases"));
    return 0;
}
}

QString gameProgram(const QString &folder, const QString &name)
{
    const QString beside = folder + '/' + name;
    return QFile::exists(beside) ? beside : folder + "/../games/" + name;
}

void startLauncher(QApplication &app)
{
    static Filter filter;
    app.setStyle("Fusion");
    app.setWindowIcon(QIcon(":/rewraithed-launcher.ico"));
    app.setDesktopFileName("rewraithed-launcher");
    app.setQuitOnLastWindowClosed(false);
    app.installEventFilter(&filter);
    wchar_t none[] = L"";
    wWinMain(nullptr, nullptr, none, SW_SHOWNORMAL);
}
