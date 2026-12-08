#pragma once
#include <item.hpp>
#include <string>
#include <logger.hpp>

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
    void InteractedRoutine(int &timer, rt::PARAM &param);
protected:
    static const int INTERACT_RADIUS = 4;
private:
    std::string type_;
};

/**
 * @brief 石头
 */
class Stone : public Prop {
public:
    Stone() : Prop("Stone") {}
    Stone(std::string name, std::string desc) : Prop("Stone", name, desc) {}
    nlohmann::json GetInteractList() const override { return {
        {1, "踢一下"},
        {2, "敲一下"}
    }; }
    void Interacted(Item *from, int idx) override {
        switch (idx)
        {
        case 1:
        from->EmitSignal("正踢了一下石头");
            EmitSignal("没有任何变化", from->GetId());
            break;
        case 2:
            from->EmitSignal("正敲了一下石头");
            EmitSignal("发出了咚咚咚的声音");
            break;
        default:
            break;
        }
    }
};

/**
 * @brief 房子
 */
class House : public Prop {
public:
    House() : Prop("House") {}
    House(std::string name, std::string desc) : Prop("House", name, desc) {}
    nlohmann::json GetInteractList() const override { return {
        {1, "巴拉一下"},
        {2, "倚靠"},
        {3, "进入"}
    }; }
    void Interacted(Item *from, int idx) override {
        switch (idx)
        {
        case 1:
            from->EmitSignal("正巴拉了一下房子，手被墙上的灰蹭白了");
            EmitSignal("墙上的灰落下来了一点", from->GetId());
            break;
        case 2:
            from->EmitSignal("正倚靠着房子");
            break;
        case 3:
            from->EmitSignal("正试图进入房子，但好像没找到门");
            EmitSignal("这个房子没有门", from->GetId());
            break;
        default:
            break;
        }
    }
};

/**
 * @brief 墙
 */
class Wall : public Prop {
public:
    Wall() : Prop("Wall") {}
    Wall(std::string name, std::string desc) : Prop("Wall", name, desc) {}
    nlohmann::json GetInteractList() const override { return {
        {1, "倚靠"},
        {2, "锤击"}
    }; }
    void Interacted(Item *from, int idx) override {
        switch (idx)
        {
        case 1:
            from->EmitSignal("正倚靠着墙");
            break;
        case 2:
            from->EmitSignal("正锤击了一下墙");
            EmitSignal("墙发出沉闷的隆隆隆的声音");
            break;
        default:
            break;
        }
    }
};

} // namespace twn

inline void twn::Prop::InteractedRoutine(int &timer, rt::PARAM &param)
{
    timer += 1000;
    auto &map = param.map_manager;
    for (auto &agent : map->GetAgents()) {
        for (auto &signal : agent->QuerySignals(GetId())) {
            if (signal == "") continue;
            std::string opt;
            int idx;
            std::stringstream(signal) >> opt >> idx;
            if (opt == "interact") {
                auto p = map->FindItem(this);
                auto q = map->FindItem(agent);
                if (!p || !q) {
                    logger::Err("Prop::InteractedRoutine", "Prop not found", __FILE__, __LINE__);
                    continue;
                }
                auto [x, y] = *p;
                auto [r, s] = *q;
                if ((x - r) * (x - r) + (y - s) * (y - s) > INTERACT_RADIUS * INTERACT_RADIUS) continue;
                Interacted(agent, idx);
            }
        }
    }
}


