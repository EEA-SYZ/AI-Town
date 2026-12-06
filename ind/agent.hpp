#pragma once
#include <LLM_conversation.hpp>
#include <item.hpp>
#include <unordered_map>
#include <utility>
#include <random>
#include <fstream>
#include <param.hpp>

namespace twn {

class Agent : public Item {
public:
    static void Init(std::string url, std::string api_key, std::string model);

    Agent() { history_.push_back({{"role", "system"}, {"content", sys_prompt_}}); }
    Agent(std::string name) : Item(name) { history_.push_back({{"role", "system"}, {"content", sys_prompt_}}); }
    Agent(std::string name, std::string des) : Item(name, des) { history_.push_back({{"role", "system"}, {"content", sys_prompt_}}); }
    std::string GetType() const override { return "Agent"; }
    std::string GetDes() const override;

    void Observe(int &timer, const rt::PARAM &param);

    ~Agent() = default;
private:
    static std::string sys_prompt_;
    static llm::LLM llm_;
    static std::unordered_map<std::string, std::pair<int, int>> dir_map_;
    std::string dir_ = "+x";
    nlohmann::json history_ = nlohmann::json::array();

    nlohmann::json ObserveMap(const rt::PARAM &param, std::pair<int, int> pos);
    bool ExecuteOperation(const std::string &rpl);
};

} // namespace twn

std::string twn::Agent::sys_prompt_;
llm::LLM twn::Agent::llm_;
std::unordered_map<std::string, std::pair<int, int>> twn::Agent::dir_map_;

void twn::Agent::Init(std::string url, std::string api_key, std::string model) {
    sys_prompt_ = "";
    std::ifstream prompt_file("./prompt/sys_prompt.txt");
    if (!prompt_file.is_open()) {
        std::cerr << "Init: prompt file not found" << std::endl;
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

inline std::string twn::Agent::GetDes() const
{
    auto des = Item::GetDes();
    des += "\n朝向是" + dir_;
    return des;
}

inline void twn::Agent::Observe(int &timer, const rt::PARAM &param)
{
    timer += 5000 + rand() % 1000 - 500;
    auto pos = param.map_manager->FindItem(this);
    nlohmann::json json = {
        {"name", GetName()},
        {"map", ObserveMap(param, pos)},
        {"pos", nlohmann::json::array({pos.first, pos.second})},
        {"dir", dir_},
        {"des", Item::GetDes()}
    };
    history_.push_back({{"role", "user"}, {"content", json.dump()}});
    std::string rpl;
    llm::LLM::USAGE usg;
    llm_.ExtraTurnWithHistoryStream(history_, [&rpl](std::string text) {
        std::cout << text;
        rpl += text;
        return 0;
    }, [](std::string text) {
        std::cout << "[ERROR: " << text << "]";
        return 0;
    }, &usg);
    std::cout << "[" << usg.total_tokens << " tokens used]";
    std::cout << std::endl;
    ExecuteOperation(rpl);
    history_.push_back({{"role", "assistant"}, {"content", rpl}});
}

nlohmann::json twn::Agent::ObserveMap(const rt::PARAM &param, std::pair<int, int> pos)
{
    return nlohmann::json::array();
}

inline bool twn::Agent::ExecuteOperation(const std::string & rpl)
{
    return false;
}


