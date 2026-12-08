#pragma once
#include <item.hpp>
#include <unordered_map>
#include <vector>
#include <iostream>

namespace twn {

class MapManager : public Item {
public:
    void Tick(void *param) override;
    std::string GetType() const override { return "MapManager"; }

    /**
     * @brief 地图边界
     * @param type 地图边界类型
     * 如果 type 为 SQUARE，则 l, r, b, t 为边界坐标；
     * 如果 type 为 CIRCLE，则 r 为圆半径
     */
    struct MAP_BOUND {
        enum TYPE {
            SQUARE,
            CIRCLE,
        } type;
        MAP_BOUND(TYPE _tp, int _l, int _r, int _b, int _t) : type(_tp), l(_l), r(_r), b(_b), t(_t)
        {
            l = std::min(l, 0);
            r = std::max(r, 0);
            b = std::min(b, 0);
            t = std::max(t, 0);
        }
        int l, r, b, t;
    };
    MapManager() = default;
    /**
     * @brief 构造函数
     * @param bound 地图边界
     */
    MapManager(const MAP_BOUND &bound) : bound_(bound) {}
    MapManager(int l, int r, int b, int t) : bound_(MAP_BOUND::TYPE::SQUARE, l, r, b, t) {}
    MapManager(int r) : bound_(MAP_BOUND::TYPE::CIRCLE, -r, r, -r, r) {}

    void SetBound(const MAP_BOUND &bound) { bound_ = bound; }
    MAP_BOUND GetBound() const { return bound_; }
    
    /**
     * @brief 检查位置是否在边界内
     * @param x 位置 x 坐标
     * @param y 位置 y 坐标
     * @return bool 是否在边界内
     */
    bool InBound(int x, int y) const;
    /**
     * @brief 检查地图上是否存在物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @return bool 是否存在物品，如果位置不在边界内，返回 false
     */
    bool ExistItem(int x, int y);
    /**
     * @brief 获取地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @return Item* 物品指针
     * @note 如果位置不在边界内或不存在物品，返回 nullptr
     */
    Item *GetItem(int x, int y);
    /**
     * @brief 设置地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @param item 物品指针
     * @return bool 是否成功设置物品
     * @note 成功为 false，失败为 true
     * @note 指针归地图管理器所有，地图管理器负责删除
     */
    bool SetItem(int x, int y, Item *item);
    /**
     * @brief 删除地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @return bool 是否成功删除物品
     * @note 成功为 false，失败为 true
     */
    bool DeleteItem(int x, int y);
    /**
     * @brief 移动地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @param tx 目标 x 坐标
     * @param ty 目标 y 坐标
     * @return bool 是否成功移动物品
     * @note 成功为 false，失败为 true
     */
    bool MoveItem(int x, int y, int tx, int ty);
    /**
     * @brief 查找地图上的物品
     * @param item 物品指针
     * @return std::pair<int, int>* 物品坐标指针
     * @note 如果物品不存在，返回 nullptr
     * @note 不要保存返回的指针
     */
    std::pair<int, int> *FindItem(const Item *item);
    std::vector<Item *> GetAgents();

    ~MapManager();
private:
    using MAP_T = std::string;
    MAP_T Map(int x, int y) const;
    std::pair<int, int> RMap(MAP_T map) const;
    
    MAP_BOUND bound_{MAP_BOUND::SQUARE, -10, 10, -10, 10};
    std::unordered_map<MAP_T, Item *> items_;
};

} // namespace twn

inline twn::MapManager::~MapManager() {
    for (auto &item : items_) {
        delete item.second;
    }
}

inline void twn::MapManager::Tick(void *param)
{
    Item::Tick(param);
    auto t_items = items_;
    for (auto &item : t_items) {
        item.second->Tick(param);
    }
}

inline bool twn::MapManager::InBound(int x, int y) const {
    switch (bound_.type) {
    case twn::MapManager::MAP_BOUND::SQUARE:
    default:
        return x >= bound_.l && x <= bound_.r && y >= bound_.b && y <= bound_.t;
    case twn::MapManager::MAP_BOUND::CIRCLE:
        return x * x + y * y <= bound_.r * bound_.r;
    }
}

inline bool twn::MapManager::ExistItem(int x, int y)
{
    if (!InBound(x, y)) {
        return false;
    }
    return items_.find(Map(x, y)) != items_.end();
}

inline twn::MapManager::Item *twn::MapManager::GetItem(int x, int y)
{
    if (!ExistItem(x, y)) {
        return nullptr;
    }
    return items_[Map(x, y)];
}

inline bool twn::MapManager::SetItem(int x, int y, Item *item) {
    if (!InBound(x, y) || ExistItem(x, y)) {
        return true;
    }
    items_[Map(x, y)] = item;
    return false;
}

inline bool twn::MapManager::MoveItem(int x, int y, int tx, int ty)
{
    if (!ExistItem(x, y)) {
        return true;
    }
    if (!InBound(tx, ty) || ExistItem(tx, ty)) {
        return true;
    }
    items_[Map(tx, ty)] = items_[Map(x, y)];
    items_.erase(Map(x, y));
    return false;
}

inline bool twn::MapManager::DeleteItem(int x, int y) {
    if (!ExistItem(x, y)) {
        return true;
    }
    delete items_[Map(x, y)];
    items_.erase(Map(x, y));
    return false;
}

inline std::pair<int, int> *twn::MapManager::FindItem(const Item *item)
{
    static std::pair<int, int> pos;
    for (auto &each : items_) {
        if (each.second == item) {
            pos = RMap(each.first);
            return &pos;
        }
    }
    return nullptr;
}

inline std::vector<twn::Item *> twn::MapManager::GetAgents()
{
    std::vector<Item *> agents;
    for (auto &each : items_) {
        if (each.second->GetType() == "Agent") {
            agents.push_back(each.second);
        }
    }
    return agents;
}

inline twn::MapManager::MAP_T twn::MapManager::Map(int x, int y) const 
{
    return std::to_string(x) + " " + std::to_string(y);
}

inline std::pair<int,int> twn::MapManager::RMap(MAP_T map) const
{
    int x, y;
    std::stringstream(map) >> x >> y;
    return {x, y};    
}

