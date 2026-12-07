#pragma once
#include <item.hpp>
#include <string>

namespace twn {

/**
 * @brief 场景道具基类
 *
 * 道具不会自己行动，只作为被观察的对象存在。
 * 子类只需要给出自己的类型名。
 */
class Prop : public Item {
public:
    Prop(std::string type) : type_(std::move(type)) {}
    Prop(std::string type, std::string name, std::string desc)
        : Item(name, desc), type_(std::move(type)) {}
    std::string GetType() const override { return type_; }
private:
    std::string type_;
};

/**
 * @brief 石头
 */
class Stone : public Prop {
public:
    Stone() : Prop("stone") {}
    Stone(std::string name, std::string desc) : Prop("stone", name, desc) {}
};

/**
 * @brief 房子
 */
class House : public Prop {
public:
    House() : Prop("house") {}
    House(std::string name, std::string desc) : Prop("house", name, desc) {}
};

/**
 * @brief 墙
 */
class Wall : public Prop {
public:
    Wall() : Prop("wall") {}
    Wall(std::string name, std::string desc) : Prop("wall", name, desc) {}
};

} // namespace twn
