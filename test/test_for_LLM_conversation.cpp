#include <iostream>
#include <string>
#include <dotenv.h>
#include <LLM_conversation.hpp>

int main()
{
    dotenv::init();
    std::string url = dotenv::getenv("URL");
    std::string api_key = dotenv::getenv("API_KEY");
    std::string model = dotenv::getenv("MODEL");
    llm::LLM llm(url, api_key, model);
    
    std::string msg = "讲一个50字左右的笑话";
{
    std::cout << "- Test for SingleChat" << std::endl;
    std::cout << "USER: " + msg << std::endl;
    std::string rpl;
    llm::LLM::USAGE usg;
    if (llm.SingleChat("你是一个聊天助手", msg, rpl, &usg, 50)) {
        std::cout << "ASSISTANT: " << rpl << std::endl;
    } else {
        std::cerr << "[ERROR: " << rpl << "]" << std::endl;
    }
    std::cout << "USAGE: " << usg.total_tokens << std::endl;
    std::cout << "- Test for SingleChatStream" << std::endl;
    std::cout << "USER: " + msg << std::endl;
    std::cout << "ASSISTANT: " << std::endl;
    llm.SingleChatStream("你是一个聊天助手", msg, [](const std::string &text){
        std::cout << text;
        return 0;
    }, [](const std::string &text){
        std::cerr << "[ERROR: " << text << "]";
        return 0;
    }, &usg);
    std::cout << std::endl;
    std::cout << "USAGE: " << usg.total_tokens << std::endl;
}
{
    auto msg = nlohmann::json::array({
        {{"role", "system"}, {"content", "你是一个聊天助手"}}, 
        {{"role", "user"}, {"content", "1+1=?"}},
        {{"role", "assistant"}, {"content", "2"}},
        {{"role", "user"}, {"content", "上一轮问题的答案再重复一遍"}},
    });
    std::cout << "- Test for ExtraTurnWithHistory" << std::endl;
    std::cout << "HISTORY: " << msg << std::endl;
    std::string rpl;
    llm::LLM::USAGE usg;
    if (llm.ExtraTurnWithHistory(msg, rpl, &usg, 50)) {
        std::cout << "ASSISTANT: " << rpl << std::endl;
    } else {
        std::cerr << "[ERROR: " << rpl << "]" << std::endl;
    }
    std::cout << "USAGE: " << usg.total_tokens << std::endl;
    std::cout << "- Test for ExtraTurnWithHistoryStream" << std::endl;
    std::cout << "HISTORY: " << msg << std::endl;
    std::cout << "ASSISTANT: " << std::endl;
    llm.ExtraTurnWithHistoryStream(msg, [](const std::string &text){
        std::cout << text;
        return 0;
    }, [](const std::string &text){
        std::cerr << "[ERROR: " << text << "]";
        return 0;
    });
    std::cout << std::endl;
    std::cout << "USAGE: " << usg.total_tokens << std::endl;
}
}

