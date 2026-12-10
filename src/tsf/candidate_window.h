#pragma once
#include "common.h"
#include <string>
#include <vector>

// Small popup list that shows the raw text + Bangla suggestions under the caret.
class CandidateWindow {
public:
    ~CandidateWindow() { Destroy(); }
    // `anchor` = screen rect of the composing text (may be empty -> caret fallback)
    void Update(const std::vector<std::u16string>& items, int sel, const RECT* anchor);
    void Hide();
    void Destroy();

private:
    bool Create();
    void Paint(HDC dc);
    void Layout();
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

    HWND hwnd_ = nullptr;
    std::vector<std::u16string> items_;
    int sel_ = 0;
    int first_ = 0;
    int rowH_ = 0, width_ = 0, height_ = 0, dpi_ = 96;
    int visible_ = 0;
};
