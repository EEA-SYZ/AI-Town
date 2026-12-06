#pragma once
#include <sstream> // map_manager.hpp 里用到了 std::stringstream，必须先于它引入
#include <map_manager.hpp>
#include <string>

namespace twn {

/**
 * @brief 终端网格渲染器
 *
 * 读取 MapManager 的格子数据，把整个地图画成字符网格：
 * 每个格子占两个字符，按类型着色；朝向用箭头表示。
 * Draw() 每帧调用，只有地图内容变化时才真正重绘。
 *
 * 注意：MapManager 目前只提供非 const 的查询接口（GetItem 等），
 * 因此这里持有的是非 const 引用，渲染本身不会修改地图。
 */
class Renderer {
public:
    explicit Renderer(MapManager &map, bool want_color = true);
    void Draw();

private:
    std::string BuildGrid() const;
    std::string BuildHeader() const;
    std::string BuildLegend() const;
    std::string Paint(const Item &item) const;
    std::string Wrap(const char *ansi, const std::string &text) const;

    MapManager &map_;
    bool color_ = false;
    bool first_frame_ = true;
    std::string last_grid_;
};

} // namespace twn
