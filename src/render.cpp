#include <render.hpp>
#include <agent.hpp>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

bool StdoutIsTty()
{
#ifdef _WIN32
    return _isatty(_fileno(stdout)) != 0;
#else
    return isatty(fileno(stdout)) != 0;
#endif
}

void EnableVirtualTerminal()
{
#ifdef _WIN32
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle == INVALID_HANDLE_VALUE) {
        return;
    }
    DWORD mode = 0;
    if (!GetConsoleMode(handle, &mode)) {
        return;
    }
    // ENABLE_VIRTUAL_TERMINAL_PROCESSING，让控制台支持 ANSI 转义序列
    SetConsoleMode(handle, mode | 0x0004);
#endif
}

char DirectionArrow(const std::string &dir)
{
    if (dir == "+x") return '>';
    if (dir == "-x") return '<';
    if (dir == "+y") return '^';
    if (dir == "-y") return 'v';
    return '?';
}

// 取名字首字母；非 ASCII 名字（如中文）显示占位符，避免只输出半个 UTF-8 字符
char NameInitial(const std::string &name)
{
    if (name.empty()) {
        return '?';
    }
    const unsigned char first = static_cast<unsigned char>(name[0]);
    if (first < 0x21 || first > 0x7e) {
        return '?';
    }
    return static_cast<char>(std::toupper(first));
}

} // namespace

twn::Renderer::Renderer(MapManager &map, bool want_color)
    : map_(map), color_(want_color && StdoutIsTty())
{
#ifdef _WIN32
    if (StdoutIsTty()) {
        // Windows 控制台默认代码页不是 UTF-8，不改的话中文图例会乱码
        SetConsoleOutputCP(CP_UTF8);
    }
#endif
    if (color_) {
        EnableVirtualTerminal();
    }
}

std::string twn::Renderer::Wrap(const char *ansi, const std::string &text) const
{
    if (!color_) {
        return text;
    }
    return std::string(ansi) + text + "\033[0m";
}

std::string twn::Renderer::Paint(const Item &item) const
{
    if (const auto *agent = dynamic_cast<const Agent *>(&item)) {
        std::string cell;
        cell += NameInitial(agent->GetName());
        cell += DirectionArrow(agent->GetDir());
        return Wrap("\033[96m", cell); // 亮青色
    }
    if (item.GetType() == "house") {
        return Wrap("\033[33m", "HH"); // 黄色
    }
    if (item.GetType() == "stone") {
        return Wrap("\033[90m", "##"); // 灰色
    }
    return Wrap("\033[35m", "**");     // 其他类型：紫色
}

std::string twn::Renderer::BuildHeader() const
{
    const MapManager::MAP_BOUND bound = map_.GetBound();
    const int width = bound.r - bound.l + 1;
    const int height = bound.t - bound.b + 1;
    std::ostringstream out;
    out << "AI Town  " << width << "x" << height
        << "  x[" << bound.l << ".." << bound.r << "]"
        << " y[" << bound.b << ".." << bound.t << "]\n";
    return out.str();
}

std::string twn::Renderer::BuildLegend() const
{
    std::ostringstream out;
    out << "A/B=agent  ##=stone  HH=house  ..=empty  箭头=朝向(> < ^ v)\n";
    return out.str();
}

std::string twn::Renderer::BuildGrid() const
{
    const MapManager::MAP_BOUND bound = map_.GetBound();
    std::ostringstream out;
    for (int y = bound.t; y >= bound.b; y--) {
        out << std::setw(4) << y << ' ';
        for (int x = bound.l; x <= bound.r; x++) {
            Item *item = map_.GetItem(x, y);
            if (item == nullptr) {
                out << "..";
            } else {
                out << Paint(*item);
            }
        }
        out << '\n';
    }
    return out.str();
}

void twn::Renderer::Draw()
{
    const std::string grid = BuildGrid();
    if (!first_frame_ && grid == last_grid_) {
        return;
    }
    last_grid_ = grid;

    const std::string frame = BuildHeader() + grid + BuildLegend();
    if (color_) {
        // 默认保留历史输出（对话记录不会被刷掉）；设置 TWN_CLEAR=1 改为单屏刷新
        if (std::getenv("TWN_CLEAR") != nullptr) {
            std::cout << "\033[2J\033[H";
        }
        std::cout << frame << std::flush;
    } else {
        std::cout << frame << std::flush;
    }
    first_frame_ = false;
}
