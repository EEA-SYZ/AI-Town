#pragma once
#include <utility>
#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>
#include <json.hpp>
#include <iostream>
#include <algorithm>

namespace twn {

class Item {
public:
    using ROUTINE = void (*)(Item *, int &, void *);
    Item() { id_ = id_next_++; }
    Item(std::string name) : name_(name) { id_ = id_next_++; }
    Item(std::string name, std::string desc) : name_(name), desc_(desc) { id_ = id_next_++; }

    void AppendRoutine(ROUTINE routine, int timer = 0);
    void RemoveRoutine(ROUTINE routine);
    virtual void Tick(void *param);
    void EmitSignal(std::string text, int target = -1, int timer = 10000);
    std::vector<std::string> QuerySignals(int id);

    virtual std::string GetType() const = 0;
    virtual std::string GetDesc() const { return desc_; }
    void SetDesc(std::string desc) { desc_ = desc; }
    std::string GetName() const { return name_; }
    void SetName(std::string name) { name_ = name; }
    int GetId() const { return id_; }
    virtual nlohmann::json GetInteractList() const { return {}; }
    virtual void Interacted(Item *from, int idx) {}

    ~Item() = default;
private:
    struct SIGNAL {
        std::string text;
        int timer = 0;
        int target = -1;
        long long emit_time_;
        int s_id_;
        std::unordered_map<int, bool> received_;
    };

    static long long GetNow();

    static int id_next_;
    int id_;
    int s_id_next_ = 0;
    std::vector<ROUTINE> routines_;
    std::vector<int> timers_;
    std::vector<SIGNAL> signals_;
    std::string name_ = "NONE";
    std::string desc_ = "NONE";
};

} // namespace twn

inline int twn::Item::id_next_ = 0;

inline void twn::Item::Tick(void *param) {
    static auto start = GetNow();
    for (int i = 0; i < routines_.size(); i++) {
        if (GetNow() - start < timers_[i]) continue;
        routines_[i](this, timers_[i], param);
    }
}

inline std::vector<std::string> twn::Item::QuerySignals(int id)
{
    std::vector<std::string> ret;
    for (auto &signal : signals_) {
        if (signal.target == id || signal.target == -1) {
            if (signal.received_[id]) continue;
            signal.received_[id] = true;
            ret.push_back(signal.text);
        }
    }
    auto len = signals_.size();
    for (int i = 0; i < len; i++) {
        auto &signal = signals_[i];
        if (signal.target == id && signal.received_[id] ||
            signal.emit_time_ + signal.timer < GetNow()) {
            std::swap(signals_[i], signals_[len - 1]);
            --len;
            --i;
        }
    }
    signals_.erase(signals_.begin() + len, signals_.end());
    std::sort(signals_.begin(), signals_.end(), [](const SIGNAL &a, const SIGNAL &b) {
        return a.s_id_ < b.s_id_;
    });
    return ret;
}

inline long long twn::Item::GetNow()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

inline void twn::Item::EmitSignal(std::string text, int target, int timer)
{
    signals_.push_back({text, timer, target, GetNow(), s_id_next_++});
}

inline void twn::Item::AppendRoutine(ROUTINE routine, int timer) {
    routines_.push_back(routine);
    timers_.push_back(timer);
}

inline void twn::Item::RemoveRoutine(ROUTINE routine) {
    for (int i = 0; i < routines_.size(); i++) {
        if (routines_[i] == routine) {
            routines_.erase(routines_.begin() + i);
            timers_.erase(timers_.begin() + i);
            return;
        }
    }
}





