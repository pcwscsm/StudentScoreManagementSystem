#include "charts.h"
#include "services.h"
#include <cmath>

// ============================================================
// GDI 自绘图表：成绩分布饼图 + 分数段柱状图
// ============================================================

struct ChartData {
    int counts[5] = { 0, 0, 0, 0, 0 };   // <60, 60-69, 70-79, 80-89, 90-100
    int total = 0;
    int maxV = -1, minV = 101;
    double avg = 0;
    int pass = 0, fail = 0;
    double passRate = 0;
    std::wstring classLabel;
    std::wstring subjectLabel;
    std::wstring examLabel;
};

static const wchar_t* kBucketNames[5] = {
    L"不及格(<60)", L"及格(60-69)", L"中等(70-79)", L"良好(80-89)", L"优秀(90-100)"
};
static const wchar_t* kBucketShort[5] = { L"<60", L"60-69", L"70-79", L"80-89", L"90-100" };
static const COLORREF kBucketColors[5] = {
    RGB(220, 60, 60), RGB(240, 140, 50), RGB(230, 190, 60),
    RGB(120, 190, 120), RGB(60, 150, 60)
};

static void drawPie(HDC hdc, int cx, int cy, int r, const ChartData* d) {
    HPEN whitePen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
    HGDIOBJ oldPen = SelectObject(hdc, whitePen);
    double start = 0;
    bool only = true;
    for (int i = 0; i < 5; ++i) if (d->counts[i] > 0) only = false;
    for (int i = 0; i < 5; ++i) {
        if (d->counts[i] <= 0) continue;
        double frac = (double)d->counts[i] / d->total;
        HBRUSH brush = CreateSolidBrush(kBucketColors[i]);
        HGDIOBJ oldBrush = SelectObject(hdc, brush);
        if (only || frac >= 0.999) {
            SelectObject(hdc, GetStockObject(NULL_PEN));
            Ellipse(hdc, cx - r, cy - r, cx + r, cy + r);
        } else {
            double end = start + frac * 360.0;
            std::vector<POINT> pts;
            pts.push_back({ cx, cy });
            for (double a = start; a <= end + 0.5; a += 3.0) {
                double rad = a * 3.14159265358979 / 180.0;
                pts.push_back({ cx + (int)(r * cos(rad)), cy + (int)(r * sin(rad)) });
            }
            Polygon(hdc, pts.data(), (int)pts.size());
            SelectObject(hdc, whitePen);
        }
        SelectObject(hdc, oldBrush);
        DeleteObject(brush);
        start += frac * 360.0;
    }
    SelectObject(hdc, oldPen);
    DeleteObject(whitePen);
}

static void drawBar(HDC hdc, const RECT& area, const ChartData* d) {
    int x1 = area.left, yTop = area.top, x2 = area.right, y0 = area.bottom;
    int maxCount = 1;
    for (int i = 0; i < 5; ++i) maxCount = std::max(maxCount, d->counts[i]);
    int barZoneH = (y0 - yTop) - 40;
    int slot = (x2 - x1) / 5;
    HPEN axisPen = CreatePen(PS_SOLID, 1, RGB(80, 80, 80));
    HGDIOBJ oldPen = SelectObject(hdc, axisPen);
    MoveToEx(hdc, x1, y0, nullptr);
    LineTo(hdc, x2, y0);
    for (int i = 0; i < 5; ++i) {
        int bx = x1 + i * slot + slot / 2 - 22;
        int h = d->counts[i] > 0 ? (int)((long long)barZoneH * d->counts[i] / maxCount) : 0;
        if (h < 2 && d->counts[i] > 0) h = 2;
        HBRUSH brush = CreateSolidBrush(kBucketColors[i]);
        HGDIOBJ oldBrush = SelectObject(hdc, brush);
        Rectangle(hdc, bx, y0 - h, bx + 44, y0);
        SelectObject(hdc, oldBrush);
        DeleteObject(brush);
        // 人数标注
        std::wstring t = util::fmt(L"%d", d->counts[i]);
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, bx + 22 - (int)(t.size() * 4), y0 - h - 20, t.c_str(), (int)t.size());
        // 分数段标注
        TextOutW(hdc, bx + 22 - (int)(wcslen(kBucketShort[i]) * 4), y0 + 4,
                 kBucketShort[i], (int)wcslen(kBucketShort[i]));
    }
    SelectObject(hdc, oldPen);
    DeleteObject(axisPen);
}

static void paintChart(HDC hdc, const RECT& rc, const ChartData* d) {
    FillRect(hdc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(40, 40, 40));

    if (!d || d->total <= 0) {
        RECT r = rc;
        DrawTextW(hdc, L"暂无成绩数据，请先录入成绩", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }

    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    std::wstring t = L"【" + d->classLabel + L"】" + d->examLabel + L" " + d->subjectLabel + L" 成绩分布饼图";
    TextOutW(hdc, 30, 12, t.c_str(), (int)t.size());

    // 饼图：半径/中心预留底部图例与统计行的空间，避免文字重叠
    int cx = w / 4, cy = h / 2 - 35;
    int r = std::min(w / 4 - 60, h / 2 - 130);
    if (r < 60) r = 60;
    drawPie(hdc, cx, cy, r, d);

    // 图例（紧凑行距，止于统计行上方）
    int ly = cy + r + 12;
    for (int i = 0; i < 5; ++i) {
        HBRUSH brush = CreateSolidBrush(kBucketColors[i]);
        RECT sq{ cx - r, ly, cx - r + 14, ly + 14 };
        FillRect(hdc, &sq, brush);
        DeleteObject(brush);
        std::wstring legend = std::wstring(kBucketNames[i]) + L"  " +
            util::fmt(L"%d 人 (%.1f%%)", d->counts[i], 100.0 * d->counts[i] / d->total);
        TextOutW(hdc, cx - r + 20, ly - 1, legend.c_str(), (int)legend.size());
        ly += 20;
    }

    // 统计数据行（独立底部区域，与图例、柱状图标签均不重叠）
    std::wstring statsText = util::fmt(
        L"最高分 %d    最低分 %d    平均分 %.1f    及格率 %.1f%%    不及格 %d 人    共 %d 条成绩",
        d->maxV, d->minV, d->avg, d->passRate, d->fail, d->total);
    TextOutW(hdc, 30, h - 28, statsText.c_str(), (int)statsText.size());

    // 柱状图（右半区，底部轴线上抬，避开统计行）
    std::wstring bt = d->subjectLabel + L" 分数段人数柱状图";
    TextOutW(hdc, w / 2 + 30, 12, bt.c_str(), (int)bt.size());
    RECT area{ w / 2 + 30, 45, w - 30, h - 60 };
    drawBar(hdc, area, d);
}

LRESULT CALLBACK ChartCanvasProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        ChartData* d = (ChartData*)GetWindowLongPtrW(h, GWLP_USERDATA);
        RECT rc;
        GetClientRect(h, &rc);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        paintChart(mem, rc, d);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void registerChartCanvas() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = L"ChartCanvasClass";
    wc.lpfnWndProc = ChartCanvasProc;
    RegisterClassExW(&wc);
}

// ============================================================
// 可视化分析窗口
// ============================================================
class ChartsForm : public ModalForm {
public:
    HWND cbClass = nullptr, cbSubject = nullptr, cbExam = nullptr, canvas = nullptr;
    ChartData data;

    LRESULT onCreate(WPARAM, LPARAM) override {
        std::vector<std::wstring> classNames;
        for (auto& c : g_dm->classes) classNames.push_back(c.name);
        mkLabel(hwnd, L"班级：", 15, 18, 50, 24);
        cbClass = mkCombo(hwnd, 70, 15, 150, 300, 0, classNames);
        mkLabel(hwnd, L"科目：", 235, 18, 50, 24);
        std::vector<std::wstring> subjNames{ L"全部科目" };
        for (auto& s : g_dm->subjects) subjNames.push_back(s.name);
        cbSubject = mkCombo(hwnd, 285, 15, 110, 300, 0, subjNames);
        mkLabel(hwnd, L"考试：", 410, 18, 50, 24);
        std::vector<std::wstring> examNames;
        for (auto& e : g_dm->exams) examNames.push_back(e);
        cbExam = mkCombo(hwnd, 460, 15, 110, 300, 0, examNames);
        mkButton(hwnd, L"刷新统计", 585, 14, 100, 28, 1);
        mkLabel(hwnd, L"统计快照自动持久化保存", 695, 20, 220, 20);
        canvas = CreateWindowExW(WS_EX_CLIENTEDGE, L"ChartCanvasClass", L"",
                                 WS_CHILD | WS_VISIBLE, 12, 55, width - 38, height - 75,
                                 hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        SetWindowLongPtrW(canvas, GWLP_USERDATA, (LONG_PTR)&data);
        refresh();
        return 0;
    }

    void refresh() {
        if (!g_dm || g_dm->classes.empty()) return;
        int ci = comboSelected(cbClass);
        if (ci < 0) ci = 0;
        const ClassInfo& cl = g_dm->classes[ci];
        int si = comboSelected(cbSubject);
        std::wstring subjId, subjName = L"全部科目";
        if (si > 0) { subjId = g_dm->subjects[si - 1].id; subjName = g_dm->subjects[si - 1].name; }
        int ei = comboSelected(cbExam);
        std::wstring exam = (ei >= 0 && ei < (int)g_dm->exams.size()) ? g_dm->exams[ei] : L"";

        ChartData d;
        d.classLabel = cl.name;
        d.subjectLabel = subjName;
        d.examLabel = exam;
        double sum = 0;
        for (auto* s : g_dm->studentsInClass(cl.id)) {
            for (auto& sc : g_dm->scores) {
                if (sc.studentId != s->id || sc.examId != exam) continue;
                if (!subjId.empty() && sc.subjectId != subjId) continue;
                if (!g_dm->findSubject(sc.subjectId)) continue;
                int v = sc.value;
                int b = v < 60 ? 0 : v < 70 ? 1 : v < 80 ? 2 : v < 90 ? 3 : 4;
                d.counts[b]++;
                d.total++;
                sum += v;
                if (v > d.maxV) d.maxV = v;
                if (v < d.minV) d.minV = v;
                if (v >= 60) d.pass++; else d.fail++;
            }
        }
        if (d.total > 0) {
            d.avg = util::round1(sum / d.total);
            d.passRate = util::round1(100.0 * d.pass / d.total);
        }
        data = d;
        InvalidateRect(canvas, nullptr, TRUE);

        // 统计快照持久化（含各科平均分与"各科平均分的平均"）
        auto cs = stats::classStats(*g_dm, cl.id, exam);
        std::wstring snap = L"================ 统计快照（持久化保存） ================\n";
        snap += L"班级：" + cl.name + L"   考试：" + exam + L"   科目：" + subjName + L"\n";
        snap += L"保存时间：" + util::nowStr() + L"\n";
        snap += L"------------------------------------------------\n";
        for (auto& st : cs.bySubject)
            snap += util::padCjk(st.subject, 12) + util::fmt(L"平均分 %.1f  最高 %d  最低 %d  及格率 %.1f%%\n",
                    st.avg, st.max, st.min, st.passRate);
        if (cs.overall.cnt > 0)
            snap += util::fmt(L"全科汇总（平均分=各科平均分的平均）：平均分 %.1f  最高分 %d  最低分 %d  及格率 %.1f%%\n",
                              cs.overall.avg, cs.overall.max, cs.overall.min, cs.overall.passRate);
        snap += L"------------------------------------------------\n";
        for (int i = 0; i < 5; ++i)
            snap += util::padCjk(kBucketNames[i], 16) + util::fmt(L"%d 人 (%.1f%%)\n",
                    d.counts[i], d.total ? 100.0 * d.counts[i] / d.total : 0.0);
        util::writeFile(g_dm->statsDir + L"\\" + util::sanitize(cl.name) + L"_" +
                        util::sanitize(exam) + L"_统计快照.txt", snap);
        logsvc::op(*g_dm, L"数据统计", L"生成可视化统计：" + cl.name + L" " + exam + L" " + subjName);
    }

    LRESULT onCommand(WPARAM wp, LPARAM lp) override {
        if (wp == 1) refresh();
        if (lp && HIWORD(wp) == CBN_SELCHANGE) refresh();
        return 0;
    }
};

void showChartsWindow(HWND parent) {
    ChartsForm f;
    f.show(parent, L"数据可视化统计分析（饼图 + 柱状图 + 数据，按考试）", 920, 640);
}
