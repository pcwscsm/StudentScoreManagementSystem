#pragma once
#include "ui_common.h"

// 登录窗口
class LoginWindow : public Window {
public:
    HWND roleCb = nullptr, accEd = nullptr, pwdEd = nullptr;
    LRESULT handle(UINT m, WPARAM w, LPARAM l) override;
    void buildControls();
    void doLogin();
};
