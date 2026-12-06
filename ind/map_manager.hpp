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
     * @return bool 是否存在物品
     * @note 要先检查位置是否在边界内
     */
    bool ExistItem(int x, int y);
    /**
     * @brief 获取地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @return Item& 物品引用
     * @note 要先检查物品是否存在
     */
    Item &GetItem(int x, int y);
    /**
     * @brief 设置地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @param item 物品指针
     * @return void 
     * @note 指针归地图管理器所有，地图管理器负责删除
     * @note 要先检查位置是否在边界内
     * @note 要先检查位置是否存在物品
     */
    void SetItem(int x, int y, Item *item);
    /**
     * @brief 删除地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @return void 
     * @note 要先检查位置是否存在物品
     */
    void DeleteItem(int x, int y);
    /**
     * @brief 移动地图上的物品
     * @param x 物品 x 坐标
     * @param y 物品 y 坐标
     * @param tx 目标 x 坐标
     * @param ty 目标 y 坐标
     * @return void 
     * @note 要先检查位置是否存在物品
     */
    void MoveItem(int x, int y, int tx, int ty);
    /**
     * @brief 查找地图上的物品
     * @param item 物品指针
     * @return std::pair<int, int> 物品坐标
     * @note 如果物品不存在，返回 {0, 0}，注意检查返回的坐标是否存在物品
     */
    std::pair<int, int> FindItem(const Item *item);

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
    for (auto &item : items_) {
        item.second->Tick(param);
    }
}

inline bool twn::MapManager::ExistItem(int x, int y)
{
    if (!InBound(x, y)) {
        std::cerr << "ExistItem: out of bound" << std::endl;
        return false;
    }
    return items_.find(Map(x, y)) != items_.end();
}

inline twn::MapManager::Item &twn::MapManager::GetItem(int x, int y)
{
    if (!ExistItem(x, y)) {
        std::cerr << "GetItem: item not found" << std::endl;
        exit(-1);
    }
    return *items_[Map(x, y)];
}

inline void twn::MapManager::SetItem(int x, int y, Item *item) {
    if (ExistItem(x, y)) {
        std::cerr << "SetItem: item already exists" << std::endl;
        exit(-1);
    }
    items_[Map(x, y)] = item;
}

inline void twn::MapManager::MoveItem(int x, int y, int tx, int ty)
{
    if (!ExistItem(x, y)) {
        std::cerr << "MoveItem: item not found" << std::endl;
        exit(-1);
    }
    if (ExistItem(tx, ty)) {
        std::cerr << "MoveItem: item already exists" << std::endl;
        exit(-1);
    }
    items_[Map(tx, ty)] = items_[Map(x, y)];
    items_.erase(Map(x, y));
}

inline void twn::MapManager::DeleteItem(int x, int y) {
    if (!ExistItem(x, y)) {
        std::cerr << "DeleteItem: item not found" << std::endl;
        exit(-1);
    }
    delete items_[Map(x, y)];
    items_.erase(Map(x, y));
}

inline std::pair<int, int> twn::MapManager::FindItem(const Item *item)
{
    for (auto &each : items_) {
        if (each.second == item) {
            return RMap(each.first);
        }
    }
    return {0, 0};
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

