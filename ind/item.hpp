#pragma once
#include <utility>
#include <chrono>
#include <string>
#include <vector>
#include <iostream>
#include <algorithm>

namespace twn {

class Item {
public:
    using ROUTINE = void (*)(Item *, int &, void *);
    Item() = default;
    Item(std::string name) : name_(name) {}
    Item(std::string name, std::string desc) : name_(name), desc_(desc) {}

    void AppendRoutine(ROUTINE routine, int timer = 0);
    void RemoveRoutine(ROUTINE routine);
    virtual void Tick(void *param);

    virtual std::string GetType() const = 0;
    virtual std::string GetDesc() const { return desc_; }
    void SetDesc(std::string desc) { desc_ = desc; }
    std::string GetName() const { return name_; }
    void SetName(std::string name) { name_ = name; }

    ~Item() = default;
private:
    std::vector<ROUTINE> routines_;
    std::vector<int> timers_;
    std::string name_ = "NONE";
    std::string desc_ = "NONE";
};

} // namespace twn

inline void twn::Item::Tick(void *param) {
    auto get_now = [](){
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();
    };
    static auto start = get_now();
    for (int i = 0; i < routines_.size(); i++) {
        if (get_now() - start < timers_[i]) continue;
        routines_[i](this, timers_[i], param);
    }
}

inline void twn::Item::AppendRoutine(ROUTINE routine, int timer) {
    routines_.push_back(routine);
    timers_.push_back(timer);
}

inline bool operator==(std::pair<twn::Item::ROUTINE, int> routine, twn::Item::ROUTINE other) {
    return routine.first == other;
}

inline void twn::Item::RemoveRoutine(ROUTINE routine) {
    routines_.erase(std::remove(routines_.begin(), routines_.end(), routine), routines_.end());
}





