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
    static void Init();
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
    static void _Init();
    static constexpr int OBSERVE_RADIUS = 4;
    static constexpr int HISTOTY_CAPACITY = 15;
    static constexpr int HISTOTY_SHRINK = 10;
    static std::string sys_prompt_;
    static std::string summary_prompt_;
    static llm::LLM llm_;
    static std::unordered_map<std::string, std::pair<int, int>> dir_map_;
    std::string dir_ = "+x";
    nlohmann::json history_ = nlohmann::json::array();
    std::string memory_ = "没有更早的对话历史";

    void UpdateMemory(const nlohmann::json &his);
    void InsertSysPrompt(nlohmann::json &his);
    void ProcessHistory(const rt::PARAM &param);
    std::string ProcessConversation();
    nlohmann::json ObserveMap(const rt::PARAM &param, std::pair<int, int> pos);
    bool ExecuteOperation(const std::string &rpl, const rt::PARAM &param);
};

} // namespace twn

inline std::string twn::Agent::sys_prompt_;
inline std::string twn::Agent::summary_prompt_;
inline llm::LLM twn::Agent::llm_;
inline std::unordered_map<std::string, std::pair<int, int>> twn::Agent::dir_map_;

inline void twn::Agent::Init()
{
    _Init();
    llm_ = llm::LLM(true);
}

inline void twn::Agent::Init(std::string url, std::string api_key, std::string model)
{
    _Init();
    llm_ = llm::LLM(url, api_key, model);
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
        timer += (1 << (5 - att)) * 5000 + rand() % 1000 - 500; // TODO: 有问题
    }
    if (!succ) {
        logger::Err("Observe", "failed to observe", __FILE__, __LINE__);
        exit(-1);
    }
}

inline void twn::Agent::_Init()
{
    std::ifstream prompt_file;

    sys_prompt_ = "";
    prompt_file.open("./prompt/sys_prompt.txt");
    if (!prompt_file.is_open()) {
        logger::Err("Init", "prompt file not found", __FILE__, __LINE__);
        exit(-1);
    }
    std::string str;
    while (prompt_file >> str) {
        sys_prompt_ += str;
    }
    prompt_file.close();

    summary_prompt_ = "";
    prompt_file.open("./prompt/summary_prompt.txt");
    if (!prompt_file.is_open()) {
        logger::Err("Init", "prompt file not found", __FILE__, __LINE__);
        exit(-1);
    }
    while (prompt_file >> str) {
        summary_prompt_ += str;
    }
    prompt_file.close();

    dir_map_ = {
        {"+x", {1, 0}},
        {"-x", {-1, 0}},
        {"+y", {0, 1}},
        {"-y", {0, -1}}
    };
}

inline void twn::Agent::UpdateMemory(const nlohmann::json &his)
{
    auto his_to_send = nlohmann::json::array();
    his_to_send.push_back({{"role", "system"}, {"content", summary_prompt_}});
    his_to_send.push_back({{"role", "user"}, {"content", his.dump()}});
    llm::LLM::USAGE usg;
    if (llm_.ExtraTurnWithHistory(his_to_send, memory_, &usg, 500)) {
        logger::Err("UpdateMemory", memory_, __FILE__, __LINE__);
        exit(-1);
    }
    logger::Log();
    logger::Log("UpdateMemory", his_to_send.dump(), __FILE__, __LINE__);
    logger::Log("UpdateMemory", GetName() + "'s memory is updated to " + memory_ + 
        "\nusg: " + std::to_string(usg.total_tokens), __FILE__, __LINE__);
    logger::Log();
}

inline void twn::Agent::InsertSysPrompt(nlohmann::json &his)
{
    his.insert(his.begin(), nlohmann::json{{"role", "system"}, 
        {"content", "你早期记忆的总结：" + memory_}});
    his.insert(his.begin(), nlohmann::json{{"role", "system"}, 
        {"content", "你的名字是：" + GetName() + "\n关于你的描述是：" + Item::GetDesc()}});
    his.insert(his.begin(),  nlohmann::json{{"role", "system"}, {"content", sys_prompt_}});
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
    if (history_.size() > HISTOTY_CAPACITY) {
        auto his_to_shrink = nlohmann::json::array();
        for (int i = 0; i < HISTOTY_SHRINK; i++) {
            his_to_shrink.push_back(history_.front());
            history_.erase(history_.begin());
        }
        InsertSysPrompt(his_to_shrink);
        UpdateMemory(his_to_shrink);
    }
}

inline std::string twn::Agent::ProcessConversation()
{
    std::string rpl;
    llm::LLM::USAGE usg;
    auto his_to_send = history_;
    InsertSysPrompt(his_to_send);
    logger::Log();
    for (auto &item : his_to_send) {
        logger::Log("ProcessConversation", item["content"], __FILE__, __LINE__);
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
    logger::Log("ProcessConversation", "usg: " + std::to_string(usg.total_tokens), __FILE__, __LINE__);
    logger::Log();
    return rpl;
}

inline nlohmann::json twn::Agent::ObserveMap(const rt::PARAM &param, std::pair<int, int> pos)
{
    auto json = nlohmann::json::array();
    for (int i = -OBSERVE_RADIUS; i <= OBSERVE_RADIUS; i++) {
        for (int j = -OBSERVE_RADIUS; j <= OBSERVE_RADIUS; j++) {
            if (i == 0 && j == 0) continue;
            if (i * i + j * j > OBSERVE_RADIUS * OBSERVE_RADIUS) continue;
            auto [x, y] = pos;
            auto item = param.map_manager->GetItem(x + i, y + j);
            if (!item) continue;
            auto desc = item->GetDesc();
            for (auto &signal : item->QuerySignals(GetId())) {
                desc += "\n" + signal;
            }
            json.push_back({
                {"id", item->GetId()},
                {"pos", nlohmann::json::array({x + i, y + j})},
                {"type", item->GetType()},
                {"name", item->GetName()},
                {"desc", desc},
                {"interact_list", item->GetInteractList()}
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
        step = std::min(step, 5);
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
    } else if (beha == "interact") {
        auto _id = para["id"];
        auto _idx = para["idx"];
        if (_id.is_number_integer() && _idx.is_number_integer()) {
            auto id = _id.get<int>();
            auto idx = _idx.get<int>();
            EmitSignal("interact " + std::to_string(idx), id);
        } else {
            return 1;
        }
    } else {
        return 1;
    }
    return 0;
}


