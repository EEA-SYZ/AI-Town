#pragma once
#include <map_manager.hpp>
#include <string>

namespace twn {

/**
 * @brief 终端网格渲染器
 *
 * 读取 MapManager 的格子数据，把整个地图画成字符网格：
 * 每个格子占两个字符，按类型着色；朝向用箭头表示。
 * Draw() 每帧调用，只有地图内容变化时才真正重绘。
 */
class Renderer {
public:
    explicit Renderer(const MapManager &map, bool want_color = true);
    void Draw();

private:
    std::string BuildGrid() const;
    std::string BuildHeader() const;
    std::string BuildLegend() const;
    std::string Paint(const Item &item) const;
    std::string Wrap(const char *ansi, const std::string &text) const;

    const MapManager &map_;
    bool color_ = false;
    bool first_frame_ = true;
    std::string last_grid_;
};

} // namespace twn
