#include <QApplication>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QMessageBox>
#include <QTimer>
#include <QStyle>
#include <QIcon>
#include <windows.h>

// 全局变量
static bool g_ctrlPressed = false;
static bool g_shiftPressed = false;
static HHOOK g_keyboardHook = NULL;
static HHOOK g_mouseHook = NULL;
static QSystemTrayIcon *g_trayIcon = nullptr;
static bool g_isSending = false;  // 防止递归触发

// 发送 Ctrl+] 组合键
void SendCtrlRightBracket() {
    if (g_isSending) return;  // 防止递归
    g_isSending = true;

    INPUT inputs[6] = {};
    int idx = 0;

    // 1. 临时释放 Shift（因为用户还在按着）
    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = VK_SHIFT;
    inputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
    idx++;

    // 短暂延迟
    SendInput(idx, inputs, sizeof(INPUT));
    Sleep(20);
    idx = 0;

    // 2. 发送 Ctrl+]（此时Ctrl还是按下的，我们只需要发送]键）
    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = VK_OEM_6;  // ] 键
    inputs[idx].ki.dwFlags = 0;
    idx++;

    inputs[idx].type = INPUT_KEYBOARD;
    inputs[idx].ki.wVk = VK_OEM_6;
    inputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
    idx++;

    SendInput(idx, inputs, sizeof(INPUT));

    // 显示托盘通知
    if (g_trayIcon) {
        g_trayIcon->showMessage(
            "热键触发",
            "已发送 Ctrl+]",
            QSystemTrayIcon::Information,
            1500
            );
    }

    Sleep(20);
    g_isSending = false;

    // 注意：Shift会在用户物理释放时自然恢复，无需手动恢复
}

// 键盘钩子回调函数
LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        KBDLLHOOKSTRUCT *kbd = (KBDLLHOOKSTRUCT *)lParam;

        // 如果正在发送按键，直接放行
        if (g_isSending) {
            return CallNextHookEx(g_keyboardHook, nCode, wParam, lParam);
        }

        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
            if (kbd->vkCode == VK_LCONTROL || kbd->vkCode == VK_RCONTROL) {
                g_ctrlPressed = true;
            } else if (kbd->vkCode == VK_LSHIFT || kbd->vkCode == VK_RSHIFT) {
                g_shiftPressed = true;
            }
        } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
            if (kbd->vkCode == VK_LCONTROL || kbd->vkCode == VK_RCONTROL) {
                g_ctrlPressed = false;
            } else if (kbd->vkCode == VK_LSHIFT || kbd->vkCode == VK_RSHIFT) {
                g_shiftPressed = false;
            }
        }
    }
    return CallNextHookEx(g_keyboardHook, nCode, wParam, lParam);
}

// 鼠标钩子回调函数
LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        // 如果正在发送按键，直接放行
        if (g_isSending) {
            return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
        }

        if (wParam == WM_MOUSEWHEEL) {
            MSLLHOOKSTRUCT *mouse = (MSLLHOOKSTRUCT *)lParam;
            short wheelDelta = (short)HIWORD(mouse->mouseData);

            // 检测鼠标滚轮向上 (wheelDelta > 0)
            if (wheelDelta > 0) {
                if (g_ctrlPressed && g_shiftPressed) {
                    // 在新线程中发送按键，避免阻塞钩子
                    QTimer::singleShot(0, []() {
                        SendCtrlRightBracket();
                    });

                    // 阻止原始滚轮事件传递
                    return 1;
                }
            }
        }
    }
    return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
}

class TrayApplication : public QObject {
    Q_OBJECT

public:
    TrayApplication(QObject *parent = nullptr) : QObject(parent) {
        setupTrayIcon();
        installHooks();
    }

    ~TrayApplication() {
        uninstallHooks();
    }

private:
    QSystemTrayIcon *trayIcon;
    QMenu *trayMenu;

    void setupTrayIcon() {
        // 创建托盘图标
        trayIcon = new QSystemTrayIcon(this);
        g_trayIcon = trayIcon;

        // 设置图标 (使用系统默认图标)
        QIcon icon = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
        trayIcon->setIcon(icon);
        trayIcon->setToolTip("全局热键监控程序\nCtrl+Shift+滚轮↑ → Ctrl+]");

        // 创建右键菜单
        trayMenu = new QMenu();

        QAction *aboutAction = new QAction("关于", this);
        QAction *statusAction = new QAction("状态信息", this);
        QAction *testAction = new QAction("测试 Ctrl+]", this);
        QAction *quitAction = new QAction("退出", this);

        connect(aboutAction, &QAction::triggered, this, &TrayApplication::showAbout);
        connect(statusAction, &QAction::triggered, this, &TrayApplication::showStatus);
        connect(testAction, &QAction::triggered, this, &TrayApplication::testHotkey);
        connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

        trayMenu->addAction(aboutAction);
        trayMenu->addAction(statusAction);
        trayMenu->addAction(testAction);
        trayMenu->addSeparator();
        trayMenu->addAction(quitAction);

        trayIcon->setContextMenu(trayMenu);

        // 双击托盘图标显示状态
        connect(trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::DoubleClick) {
                showStatus();
            }
        });

        // 显示托盘图标
        trayIcon->show();

        // 显示启动消息
        trayIcon->showMessage(
            "程序已启动",
            "全局热键监控程序正在运行\n热键: Ctrl+Shift+滚轮↑ → Ctrl+]",
            QSystemTrayIcon::Information,
            3000
            );
    }

    void installHooks() {
        HINSTANCE hInstance = GetModuleHandle(NULL);

        g_keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardHookProc, hInstance, 0);
        g_mouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseHookProc, hInstance, 0);

        if (!g_keyboardHook || !g_mouseHook) {
            QMessageBox::warning(
                nullptr,
                "警告",
                "钩子安装失败！\n请以管理员权限运行此程序。"
                );
        }
    }

    void uninstallHooks() {
        if (g_keyboardHook) {
            UnhookWindowsHookEx(g_keyboardHook);
            g_keyboardHook = NULL;
        }
        if (g_mouseHook) {
            UnhookWindowsHookEx(g_mouseHook);
            g_mouseHook = NULL;
        }
    }

private slots:
    void showAbout() {
        QMessageBox::information(
            nullptr,
            "关于",
            "全局热键监控程序 v1.1\n\n"
            "功能：\n"
            "• 监听: Ctrl+Shift+鼠标滚轮↑\n"
            "• 重定向为: Ctrl+]\n"
            "• 原始热键会被阻止，避免自我触发\n\n"
            "使用说明：\n"
            "1. 程序在后台运行，显示在系统托盘\n"
            "2. 双击托盘图标查看状态\n"
            "3. 右键托盘图标可测试或退出程序\n\n"
            "注意: 需要管理员权限"
            );
    }

    void showStatus() {
        QString status = QString(
                             "全局热键监控状态\n\n"
                             "键盘钩子: %1\n"
                             "鼠标钩子: %2\n"
                             "正在发送: %3\n\n"
                             "监听热键: Ctrl+Shift+滚轮↑\n"
                             "发送热键: Ctrl+]\n\n"
                             "当前状态:\n"
                             "Ctrl: %4\n"
                             "Shift: %5"
                             ).arg(
                                 g_keyboardHook ? "✓ 已安装" : "✗ 未安装",
                                 g_mouseHook ? "✓ 已安装" : "✗ 未安装",
                                 g_isSending ? "是" : "否",
                                 g_ctrlPressed ? "按下" : "释放",
                                 g_shiftPressed ? "按下" : "释放"
                                 );

        QMessageBox::information(nullptr, "状态信息", status);
    }

    void testHotkey() {
        trayIcon->showMessage(
            "测试模式",
            "即将发送 Ctrl+]...\n请在文本编辑器中查看效果",
            QSystemTrayIcon::Information,
            2000
            );

        QTimer::singleShot(2000, []() {
            SendCtrlRightBracket();
        });
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // 设置应用程序信息
    app.setApplicationName("GlobalHotkeyMonitor");
    app.setApplicationVersion("1.1");
    app.setOrganizationName("MyCompany");

    // 检查系统托盘是否可用
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox::critical(
            nullptr,
            "错误",
            "系统托盘不可用！"
            );
        return 1;
    }

    // 检查管理员权限
    BOOL isAdmin = FALSE;
    PSID adminGroup = NULL;
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;

    if (AllocateAndInitializeSid(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(NULL, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }

    if (!isAdmin) {
        int ret = QMessageBox::warning(
            nullptr,
            "权限警告",
            "当前未以管理员权限运行！\n\n"
            "全局热键可能无法正常工作。\n"
            "建议右键程序选择以管理员身份运行。\n\n"
            "是否继续运行？",
            QMessageBox::Yes | QMessageBox::No
            );

        if (ret == QMessageBox::No) {
            return 0;
        }
    }

    // 设置退出时不立即退出，等待所有窗口关闭
    app.setQuitOnLastWindowClosed(false);

    TrayApplication trayApp;

    return app.exec();
}

#include "main.moc"
