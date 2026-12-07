#pragma once
#include <LLM_conversation.hpp>
#include <item.hpp>
#include <unordered_map>
#include <logger.hpp>
#include <utility>
#include <random>
#include <fstream>
#include <param.hpp>

namespace twn {

class Agent : public Item {
public:
    static void Init(std::string url, std::string api_key, std::string model);

    Agent() {}
    Agent(std::string name) : Item(name) {}
    Agent(std::string name, std::string desc) : Item(name, desc) {}
    std::string GetType() const override { return "Agent"; }
    std::string GetDesc() const override;
    const std::string &GetDir() const { return dir_; }

    void Observe(int &timer, const rt::PARAM &param);

    ~Agent() = default;
private:
    static constexpr int K_OBSERVE_RADIUS = 4;
    static constexpr int K_HISTOTY_CAPACITY = 10;
    static std::string sys_prompt_;
    static llm::LLM llm_;
    static std::unordered_map<std::string, std::pair<int, int>> dir_map_;
    std::string dir_ = "+x";
    nlohmann::json history_ = nlohmann::json::array();

    void ProcessHistory(const rt::PARAM &param);
    std::string ProcessConversation();
    nlohmann::json ObserveMap(const rt::PARAM &param, std::pair<int, int> pos);
    bool ExecuteOperation(const std::string &rpl, const rt::PARAM &param);
};

} // namespace twn

inline std::string twn::Agent::sys_prompt_;
inline llm::LLM twn::Agent::llm_;
inline std::unordered_map<std::string, std::pair<int, int>> twn::Agent::dir_map_;

inline void twn::Agent::Init(std::string url, std::string api_key, std::string model) {
    sys_prompt_ = "";
    std::ifstream prompt_file("./prompt/sys_prompt.txt");
    if (!prompt_file.is_open()) {
        logger::Err("Init", "prompt file not found", __FILE__, __LINE__);
        exit(-1);
    }
    std::string str;
    while (prompt_file >> str) {
        sys_prompt_ += str;
    }
    prompt_file.close();
    llm_ = llm::LLM(url, api_key, model);
    dir_map_ = {
        {"+x", {1, 0}},
        {"-x", {-1, 0}},
        {"+y", {0, 1}},
        {"-y", {0, -1}}
    };
}

inline std::string twn::Agent::GetDesc() const
{
    auto desc = Item::GetDesc();
    desc += "\n朝向是" + dir_;
    return desc;
}

inline void twn::Agent::Observe(int &timer, const rt::PARAM &param)
{
    timer += 5000 + rand() % 1000 - 500;
    ProcessHistory(param);
    int att = 5;
    bool succ = false;
    while (att--) {
        auto rpl = ProcessConversation();
        if (!ExecuteOperation(rpl, param)) {
            history_.push_back({{"role", "assistant"}, {"content", rpl}});
            succ = true;
            break;
        }
        timer += (1 << (5 - att)) * 5000 + rand() % 1000 - 500;
    }
    if (!succ) {
        logger::Err("Observe", "failed to observe", __FILE__, __LINE__);
        exit(-1);
    }
}

inline void twn::Agent::ProcessHistory(const rt::PARAM &param)
{
    auto t_pos = param.map_manager->FindItem(this);
    if (!t_pos) {
        logger::Err("ProcessHistory", "failed to find item", __FILE__, __LINE__);
        exit(-1);
    }
    auto pos = *t_pos;
    nlohmann::json json = {
        {"map", ObserveMap(param, pos)},
        {"pos", nlohmann::json::array({pos.first, pos.second})},
        {"dir", dir_},
    };
    history_.push_back({{"role", "user"}, {"content", json.dump()}});
    while (history_.size() > K_HISTOTY_CAPACITY) {
        history_.erase(history_.begin());
    }
}

inline std::string twn::Agent::ProcessConversation()
{
    std::string rpl;
    llm::LLM::USAGE usg;
    auto his_to_send = history_;
    his_to_send.insert(his_to_send.begin(), nlohmann::json{{"role", "system"}, 
        {"content", "你的名字是：" + GetName() + "\n关于你的描述是：" + Item::GetDesc()}});
    his_to_send.insert(his_to_send.begin(),  nlohmann::json{{"role", "system"}, {"content", sys_prompt_}});
    for (auto &item : his_to_send) {
        logger::Log("ProcessConversation", item.dump(), __FILE__, __LINE__);
    }
    std::cout << GetName() << ": ";
    llm_.ExtraTurnWithHistoryStream(his_to_send, [&rpl](std::string text) {
        std::cout << text;
        rpl += text;
        return 0;
    }, [](std::string text) {
        logger::Err("ProcessConversation", text, __FILE__, __LINE__);
        return 0;
    }, &usg);
    std::cout << " [" << usg.total_tokens << " tokens used]" << std::endl;
    logger::Log("ProcessConversation", "rpl: " + rpl, __FILE__, __LINE__);
    logger::Log("ProcessConversation", "usg: " + std::to_string(usg.total_tokens) + "\n\n", __FILE__, __LINE__);
    return rpl;
}

inline nlohmann::json twn::Agent::ObserveMap(const rt::PARAM &param, std::pair<int, int> pos)
{
    auto json = nlohmann::json::array();
    for (int i = -K_OBSERVE_RADIUS; i <= K_OBSERVE_RADIUS; i++) {
        for (int j = -K_OBSERVE_RADIUS; j <= K_OBSERVE_RADIUS; j++) {
            if (i == 0 && j == 0) continue;
            auto [x, y] = pos;
            auto item = param.map_manager->GetItem(x + i, y + j);
            if (!item) continue;
            auto desc = item->GetDesc();
            for (auto &signal : item->QuerySignal(GetId())) {
                desc += "\n" + signal;
            }
            json.push_back({
                {"pos", nlohmann::json::array({x + i, y + j})},
                {"type", item->GetType()},
                {"name", item->GetName()},
                {"desc", desc}
            });
        }
    }
    return json;
}

inline bool twn::Agent::ExecuteOperation(const std::string &rpl, const rt::PARAM &param)
{
    nlohmann::json json = nlohmann::json::parse(rpl, nullptr, false);
    if (json.is_discarded()) {
        return 1;
    }
    auto beha = json["behave"].get<std::string>();
    auto para = json["param"];
    if (beha == "still") {
        ;
    } else if (beha == "speak") {
        auto pstr = para.get<std::string>();
        EmitSignal("说着：“" + pstr + "”");
    } else if (beha == "walk") {
        if (!para.is_number_integer()) {
            return 1;
        }
        auto step = para.get<int>();
        while (step-- > 0) {
            auto t_pos = param.map_manager->FindItem(this);
            if (!t_pos) {
                logger::Err("ExecuteOperation", "failed to find item", __FILE__, __LINE__);
                exit(-1);
            }
            auto [x, y] = *t_pos;
            auto [dx, dy] = dir_map_[dir_];
            param.map_manager->MoveItem(x, y, x + dx, y + dy);
        }
    } else if (beha == "turn") {
        auto pstr = para.get<std::string>();
        if (pstr[0] != '+' && pstr[0] != '-') {
            return 1;
        }
        if (pstr[1] != 'x' && pstr[1] != 'y') {
            return 1;
        }
        dir_ = pstr;
    } else if (beha == "murmur") {
        auto pstr = para.get<std::string>();
        EmitSignal("嘀咕着什么");
    } else {
        return 1;
    }
    return 0;
}


